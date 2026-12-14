# Tactus XR Interaction Architecture

Week 3 deliverable. This document describes the interaction contract: the set of
interfaces that any object must implement to take part in the Tactus interaction
system, and the component that drives them.

Diagrams are written in Mermaid so they live in version control as text. They
diff cleanly in Perforce and render directly on GitHub, which matters because
this project is intended to be open sourced.

---

## 1. The contract

```mermaid
classDiagram
    direction LR

    class ITactusInteractable {
        <<interface>>
        +CanInteract(Interactor) bool
        +OnHoverBegin(Interactor) void
        +OnHoverEnd(Interactor) void
        +GetInteractableName() FText
    }

    class ITactusGrabbable {
        <<interface>>
        +OnGrabbed(Interactor) void
        +OnReleased(Interactor) void
        +GetHoldingInteractor() UTactusInteractorComponent
    }

    class ITactusActivatable {
        <<interface>>
        +OnActivated(Interactor) void
        +OnDeactivated(Interactor) void
    }

    class ATactusInteractableProp {
        -HoverCount : int32
        -HoldingInteractor : UTactusInteractorComponent
        -bIsActivated : bool
        +GetHoverCount() int32
        +RefreshHighlight() void
    }

    class USphereComponent {
        <<engine>>
    }

    class UTactusInteractorComponent {
        +InteractionRadius : float
        +Hand : ETactusHand
        -CurrentHovered : AActor
        -CurrentGrabbed : AActor
        -CurrentActivated : AActor
        +UpdateHover() void
        +Grab() void
        +Release() void
        +BeginActivate() void
        +EndActivate() void
    }

    class ATactusPawn {
        +LeftInteractor : UTactusInteractorComponent
        +RightInteractor : UTactusInteractorComponent
    }

    ITactusInteractable <|.. ATactusInteractableProp : required
    ITactusGrabbable <|.. ATactusInteractableProp : optional
    ITactusActivatable <|.. ATactusInteractableProp : optional

    USphereComponent <|-- UTactusInteractorComponent
    ATactusPawn *-- UTactusInteractorComponent : one per hand

    UTactusInteractorComponent ..> ITactusInteractable : every tick
    UTactusInteractorComponent ..> ITactusGrabbable : on grip
    UTactusInteractorComponent ..> ITactusActivatable : on trigger
```

### Required versus optional

`ITactusInteractable` is the only required interface. If an actor does not
implement it, the interactor will not even see it. Everything the system needs
in order to consider an object a valid target lives here: can it be interacted
with right now, what should happen when a hand enters and leaves, and what is it
called.

`ITactusGrabbable` and `ITactusActivatable` are capabilities. An object opts in
to the ones it needs. A door handle is grabbable but not activatable. A wall
switch is activatable but not grabbable. A flashlight is both. A sign that only
shows a label when you reach toward it is neither, and implements just the base
contract.

### Why the capabilities are flat

The obvious design is to make `ITactusGrabbable` inherit from
`ITactusInteractable`, since anything grabbable is by definition interactable.
That was rejected for two reasons.

The first is the diamond. An object that is both grabbable and activatable, like
a flashlight, would inherit `ITactusInteractable` twice through two different
paths. C++ can be made to handle that, but Unreal's reflection system is not
built for it and the result is fragile.

The second is that inheritance would make the interactor's checks less honest.
With flat interfaces, `Implements<UTactusGrabbable>()` answers exactly one
question: can this object be picked up. That is the question the grab code
actually needs answered, and the check reads the same way the design does.

The cost of the flat design is that an implementing class writes a slightly
longer class declaration. That is a fair trade for a system meant to be read and
extended by people who did not write it.

---

## 2. Runtime flow

```mermaid
sequenceDiagram
    autonumber
    participant Pawn as ATactusPawn
    participant Hand as UTactusInteractorComponent
    participant Obj as Interactable Actor

    rect rgb(240, 244, 250)
    Note over Hand: Every tick
    Hand->>Hand: FindBestCandidate()
    Hand->>Obj: CanInteract(this)
    Obj-->>Hand: true
    alt target changed
        Hand->>Obj: OnHoverEnd(this) on the old target
        Hand->>Obj: OnHoverBegin(this) on the new target
        Hand-->>Pawn: OnHoverChanged broadcast
    end
    end

    rect rgb(245, 245, 235)
    Note over Pawn: Grip pressed
    Pawn->>Hand: Grab()
    Hand->>Obj: GetHoldingInteractor()
    Obj-->>Hand: the other hand, or null
    opt held by the other hand
        Hand->>Hand: OtherHand.Release()
    end
    Hand->>Obj: OnGrabbed(this)
    end

    rect rgb(245, 240, 245)
    Note over Pawn: Trigger pressed
    Pawn->>Hand: BeginActivate()
    Note right of Hand: Target is the held object<br/>if there is one, otherwise<br/>the hovered object
    Hand->>Obj: OnActivated(this)
    end
```

### Ordering rules that are not obvious

**Hover end fires before hover begin.** When the hovered target changes, the old
object is told first. If it were the other way around, an object hovered by both
hands would briefly see its hover count drop to zero during a handover, and the
highlight would flicker.

**Hover is a count, not a boolean.** Both hands can hover the same object. The
reference implementation keeps an `int32 HoverCount` rather than a `bool`, so
that one hand leaving does not clear a highlight the other hand is still
maintaining.

**Grab asks the object who is holding it.** Rather than having each interactor
search for other interactors, the object carries a back pointer to whichever
hand currently holds it. A grab by the second hand causes the first hand to
release cleanly, in one step, with no search. Two hand handoff worked on the
first test because of this.

**Activate prefers the held object.** If you are holding a flashlight and your
hand drifts near a door, the trigger should operate the flashlight, not the
door. The target is `CurrentGrabbed` when valid, otherwise `CurrentHovered`.

**Every release clears its pointer before it calls out.** `Release()` and
`EndActivate()` both null their state member before invoking the interface
function, so that anything that reacts by calling back into the interactor sees
a consistent state rather than a stale one.

---

## 3. Who owns which state

| State | Owner | Why it lives there |
|---|---|---|
| Which object this hand is hovering | Interactor | Per hand, and derived from that hand's position |
| Which object this hand holds | Interactor | Per hand |
| Which object this hand is activating | Interactor | Per hand |
| How many hands are hovering this object | Object | Per object, and both hands contribute |
| Which hand is holding this object | Object | Needed to resolve a two hand handoff |
| Whether this object is activated | Object | Per object |

The rule the table encodes: the interactor knows about hands, the object knows
about itself. Neither one reaches into the other's state directly. All crossing
happens through the interface functions.

---

## 4. Adding a new interactable

1. Implement `ITactusInteractable` on the actor. Four functions, and
   `CanInteract` can simply return true.
2. Add `ITactusGrabbable` only if it should be pickupable. Store the interactor
   passed to `OnGrabbed` and return it from `GetHoldingInteractor`.
3. Add `ITactusActivatable` only if the trigger should do something to it.
4. Make sure the collision on the mesh has `SetGenerateOverlapEvents(true)`.
   Without it, the interactor's overlap query will never find the object, and
   nothing will report an error.

Step 4 is the one that costs people an hour. It is a candidate for a validation
check in a later week.
