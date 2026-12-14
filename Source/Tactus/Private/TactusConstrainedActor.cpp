#include "TactusConstrainedActor.h"
#include "TactusLog.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "TactusInteractorComponent.h"

ATactusConstrainedActor::ATactusConstrainedActor()
{
    // Ticks only while held or springing back. With 23 of these in the demo
    // scene on Quest hardware, idle ticking is a cost for nothing.
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    Anchor = CreateDefaultSubobject<USceneComponent>(TEXT("Anchor"));
    RootComponent = Anchor;

    Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
    Pivot->SetupAttachment(Anchor);

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    Mesh->SetupAttachment(Pivot);

    // Blocks the pawn and still reports overlaps to the interactor's sphere.
    // Never simulates: this mechanism is driven by hand position, not forces.
    Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Mesh->SetGenerateOverlapEvents(true);
}

void ATactusConstrainedActor::BeginPlay()
{
    Super::BeginPlay();

    CurrentValue = FMath::Clamp(InitialValue, 0.f, 1.f);
    ApplyValueToPivot();
}

void ATactusConstrainedActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    // So changing InitialValue in the editor shows the door half open rather
    // than only taking effect once you press play.
    CurrentValue = FMath::Clamp(InitialValue, 0.f, 1.f);
    ApplyValueToPivot();
}

// ---------------------------------------------------------------------------
// Axis helpers
// ---------------------------------------------------------------------------

FVector ATactusConstrainedActor::GetSafeAxis() const
{
    const FVector Axis = LocalAxis.GetSafeNormal();
    return Axis.IsNearlyZero() ? FVector::UpVector : Axis;
}

FVector ATactusConstrainedActor::GetAngularReference(const FVector& Axis) const
{
    // Any fixed direction perpendicular to the axis will do. Which one does not
    // matter, because Tick only ever uses the *change* in angle between frames,
    // so a constant offset cancels out. It only has to be the same every frame.
    FVector Reference = FVector::CrossProduct(Axis, FVector::ForwardVector);
    if (Reference.IsNearlyZero())
    {
        Reference = FVector::CrossProduct(Axis, FVector::RightVector);
    }
    return Reference.GetSafeNormal();
}

// ---------------------------------------------------------------------------
// Reading the hand
// ---------------------------------------------------------------------------

float ATactusConstrainedActor::ReadRawTravel(const FVector& HandWorldLocation) const
{
    if (!Anchor)
    {
        return 0.f;
    }

    // Work in the anchor's local space, because LocalAxis is expressed there.
    // This also means the mechanism keeps working if the whole actor is moved
    // or rotated in the level.
    const FVector LocalHand = Anchor->GetComponentTransform().InverseTransformPosition(HandWorldLocation);
    const FVector Axis = GetSafeAxis();

    if (Mode == ETactusConstraintMode::Linear)
    {
        // How far along the axis the hand is. Everything perpendicular to the
        // axis is thrown away, which is exactly what "constrained to one degree
        // of freedom" means.
        return FVector::DotProduct(LocalHand, Axis);
    }

    // Angular. Flatten the hand into the plane the mechanism turns in, then
    // measure its angle from the reference direction.
    const FVector Perpendicular = LocalHand - Axis * FVector::DotProduct(LocalHand, Axis);
    if (Perpendicular.IsNearlyZero())
    {
        // The hand is sitting on the axis itself, so it has no angle. Report
        // the previous reading so the mechanism holds still instead of spinning.
        return LastRawReading;
    }

    const FVector Reference = GetAngularReference(Axis);
    const FVector Cross = FVector::CrossProduct(Reference, Perpendicular);

    // Atan2 of (how far round) over (how far along) gives a signed angle in the
    // plane. The cross product dotted with the axis supplies the sign.
    return FMath::RadiansToDegrees(FMath::Atan2(
        FVector::DotProduct(Cross, Axis),
        FVector::DotProduct(Reference, Perpendicular)));
}

// ---------------------------------------------------------------------------
// Moving the mechanism
// ---------------------------------------------------------------------------

float ATactusConstrainedActor::ValueToTravel(float Value) const
{
    return FMath::Lerp(MinTravel, MaxTravel, Value);
}

float ATactusConstrainedActor::ApplyDetents(float RawValue) const
{
    if (Detents.Num() == 0 || DetentSnapRadius <= 0.f)
    {
        return RawValue;
    }

    float Best = RawValue;
    float BestDistance = DetentSnapRadius;

    for (const float Detent : Detents)
    {
        const float Distance = FMath::Abs(Detent - RawValue);
        if (Distance < BestDistance)
        {
            BestDistance = Distance;
            Best = Detent;
        }
    }

    return Best;
}

void ATactusConstrainedActor::ApplyValueToPivot()
{
    if (!Pivot)
    {
        return;
    }

    const FVector Axis = GetSafeAxis();
    const float Travel = ValueToTravel(CurrentValue);

    if (Mode == ETactusConstraintMode::Linear)
    {
        Pivot->SetRelativeRotation(FQuat::Identity);
        Pivot->SetRelativeLocation(Axis * Travel);
    }
    else
    {
        Pivot->SetRelativeLocation(FVector::ZeroVector);
        Pivot->SetRelativeRotation(FQuat(Axis, FMath::DegreesToRadians(Travel)));
    }
}

void ATactusConstrainedActor::CheckThresholds(float OldValue, float NewValue)
{
    if (Thresholds.Num() == 0 || FMath::IsNearlyEqual(OldValue, NewValue))
    {
        return;
    }

    const bool bRising = NewValue > OldValue;
    const float Low = FMath::Min(OldValue, NewValue);
    const float High = FMath::Max(OldValue, NewValue);

    for (const float Threshold : Thresholds)
    {
        // Half-open interval. A threshold sitting exactly on the old value does
        // not re-fire, so holding a dial still on 0.8 stays quiet.
        if (Threshold > Low && Threshold <= High)
        {
            UE_LOG(LogTactus, Verbose, TEXT("%s crossed %.2f (%s)"),
                *GetName(), Threshold, bRising ? TEXT("rising") : TEXT("falling"));
            OnThresholdCrossed.Broadcast(Threshold, bRising);
        }
    }
}

void ATactusConstrainedActor::SetValueInternal(float NewValue)
{
    NewValue = FMath::Clamp(NewValue, 0.f, 1.f);

    if (FMath::IsNearlyEqual(NewValue, CurrentValue, KINDA_SMALL_NUMBER))
    {
        return;
    }

    const float OldValue = CurrentValue;
    CurrentValue = NewValue;

    ApplyValueToPivot();
    CheckThresholds(OldValue, CurrentValue);
    OnValueChanged.Broadcast(CurrentValue);
}

void ATactusConstrainedActor::SetValue(float NewValue)
{
    SetValueInternal(NewValue);

    // Keep the grab bookkeeping honest if something moves the mechanism while
    // a hand is still on it.
    AccumulatedTravel = ValueToTravel(CurrentValue);
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void ATactusConstrainedActor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (HoldingInteractor)
    {
        if (BreakDistance > 0.f && Mesh)
        {
            // Not squared: the baseline is subtracted off, and that subtraction
            // is only meaningful on real distances.
            const float Stray = FVector::Dist(
                HoldingInteractor->GetComponentLocation(),
                Mesh->GetComponentLocation());

            if (Stray - GrabStrayBaseline > BreakDistance)
            {
                // Ask the interactor to let go rather than clearing our own
                // pointer. It owns grab state, and dropping ours quietly would
                // leave it still believing it holds this actor.
                //
                // Release() calls back into OnReleased_Implementation, which
                // nulls HoldingInteractor and sets the tick state, so nothing
                // below this line is safe to run afterwards.
                HoldingInteractor->Release();
                return;
            }
        }

        const float Raw = ReadRawTravel(HoldingInteractor->GetComponentLocation());
        float Delta = Raw - LastRawReading;

        if (Mode == ETactusConstraintMode::Angular)
        {
            // Unwrap. A reading that jumps from 179 to -179 is two degrees of
            // movement, not 358. Doing this on the per-frame difference rather
            // than the absolute angle is what lets the handwheel turn 1080
            // degrees without the value folding back on itself.
            if (Delta > 180.f)
            {
                Delta -= 360.f;
            }
            else if (Delta < -180.f)
            {
                Delta += 360.f;
            }
        }

        LastRawReading = Raw;

        const float LowTravel = FMath::Min(MinTravel, MaxTravel);
        const float HighTravel = FMath::Max(MinTravel, MaxTravel);
        AccumulatedTravel = FMath::Clamp(AccumulatedTravel + Delta, LowTravel, HighTravel);

        const float Range = MaxTravel - MinTravel;
        const float Unsnapped = FMath::IsNearlyZero(Range)
            ? 0.f
            : (AccumulatedTravel - MinTravel) / Range;

        SetValueInternal(ApplyDetents(FMath::Clamp(Unsnapped, 0.f, 1.f)));
        return;
    }

    if (bSpringBackToRest && !FMath::IsNearlyEqual(CurrentValue, RestValue, KINDA_SMALL_NUMBER))
    {
        SetValueInternal(FMath::FInterpConstantTo(CurrentValue, RestValue, DeltaSeconds, SpringBackSpeed));

        if (FMath::IsNearlyEqual(CurrentValue, RestValue, KINDA_SMALL_NUMBER))
        {
            AccumulatedTravel = ValueToTravel(CurrentValue);
            SetActorTickEnabled(false);
        }
        return;
    }

    // Nothing left to do this frame and nothing will change until someone
    // grabs it again.
    SetActorTickEnabled(false);
}

// ---------------------------------------------------------------------------
// ITactusInteractable
// ---------------------------------------------------------------------------

bool ATactusConstrainedActor::CanInteract_Implementation(UTactusInteractorComponent* Interactor)
{
    return bInteractionEnabled;
}

void ATactusConstrainedActor::OnHoverBegin_Implementation(UTactusInteractorComponent* Interactor)
{
    ++HoverCount;
    RefreshHighlight();
}

void ATactusConstrainedActor::OnHoverEnd_Implementation(UTactusInteractorComponent* Interactor)
{
    HoverCount = FMath::Max(0, HoverCount - 1);
    RefreshHighlight();
}

FText ATactusConstrainedActor::GetInteractableName_Implementation()
{
    return DisplayName;
}

void ATactusConstrainedActor::RefreshHighlight()
{
    if (!Mesh)
    {
        return;
    }

    Mesh->SetOverlayMaterial(HoverCount > 0 ? HighlightMaterial.Get() : nullptr);
}

// ---------------------------------------------------------------------------
// ITactusGrabbable
// ---------------------------------------------------------------------------

void ATactusConstrainedActor::OnGrabbed_Implementation(UTactusInteractorComponent* Interactor)
{
    if (!Interactor)
    {
        return;
    }

    HoldingInteractor = Interactor;

    // Deliberately NOT attached to the hand. This is the difference between a
    // constrained mechanism and a prop: the prop follows the hand anywhere, this
    // only ever moves along its own axis. Attaching it would fight that.
    AccumulatedTravel = ValueToTravel(CurrentValue);
    LastRawReading = ReadRawTravel(Interactor->GetComponentLocation());

    // Baseline for the break-distance check. Recording where the hand started
    // relative to the mesh is what makes BreakDistance mean the same thing on a
    // long lever and on a flat drawer front.
    GrabStrayBaseline = Mesh
        ? FVector::Dist(Interactor->GetComponentLocation(), Mesh->GetComponentLocation())
        : 0.f;

    SetActorTickEnabled(true);
    RefreshHighlight();
}

void ATactusConstrainedActor::OnReleased_Implementation(UTactusInteractorComponent* Interactor)
{
    HoldingInteractor = nullptr;

    UE_LOG(LogTactus, Verbose, TEXT("%s released at %.2f"), *GetName(), CurrentValue);

    // Stay ticking only if there is still something to animate.
    SetActorTickEnabled(bSpringBackToRest);

    RefreshHighlight();
}

UTactusInteractorComponent* ATactusConstrainedActor::GetHoldingInteractor_Implementation()
{
    return HoldingInteractor;
}
