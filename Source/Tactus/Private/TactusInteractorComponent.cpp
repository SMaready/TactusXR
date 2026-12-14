#include "TactusInteractorComponent.h"
#include "TactusLog.h"

#include "TactusInteractable.h"
#include "TactusGrabbable.h"
#include "TactusActivatable.h"
#include "TactusSocketComponent.h"
#include "TactusConstrainedActor.h"
#include "GameFramework/Actor.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"

// TactusInteractorComponent

UTactusInteractorComponent::UTactusInteractorComponent()
{
    PrimaryComponentTick.bCanEverTick = true;

    SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    SetCollisionObjectType(ECC_WorldDynamic);
    SetCollisionResponseToAllChannels(ECR_Overlap);
    SetGenerateOverlapEvents(true);

    SetHiddenInGame(true);
#if WITH_EDITORONLY_DATA
    bVisualizeComponent = true;
#endif
}

void UTactusInteractorComponent::BeginPlay()
{
    Super::BeginPlay();
    SetSphereRadius(InteractionRadius);
}

void UTactusInteractorComponent::TickComponent(float DeltaTime, ELevelTick TickType,
    FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    UpdateHover();
}


// --------------------------------------------------------------------------------------------------------------

// Hover

FText UTactusInteractorComponent::GetHoveredName() const
{
    if (!CurrentHovered)
    {
        return FText::GetEmpty();
    }
    return ITactusInteractable::Execute_GetInteractableName(CurrentHovered);
}

AActor* UTactusInteractorComponent::FindBestCandidate() const
{
    TArray<AActor*> Overlapping;
    GetOverlappingActors(Overlapping);

    AActor* Best = nullptr;
    float BestDistSq = TNumericLimits<float>::Max();
    const FVector Origin = GetComponentLocation();

    for (AActor* Candidate : Overlapping)
    {
        if (!IsValid(Candidate) || !Candidate->Implements<UTactusInteractable>())
        {
            continue;
        }

        UTactusInteractorComponent* Self = const_cast<UTactusInteractorComponent*>(this);
        if (!ITactusInteractable::Execute_CanInteract(Candidate, Self))
        {
            continue;
        }

        const float DistSq = FVector::DistSquared(Origin, Candidate->GetActorLocation());
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            Best = Candidate;
        }
    }

    return Best;
}

UTactusSocketComponent* UTactusInteractorComponent::FindSocketFor(AActor* Actor) const
{
    if (!IsValid(Actor))
    {
        return nullptr;
    }

    // Sockets are scene components with no collision of their own, so an overlap
    // query cannot find them directly. The actors that own them do have collision,
    // so look for actors around the RELEASED OBJECT and ask them what sockets they
    // have. Searching around the object rather than the hand is what lets hand
    // reach and socket reach be tuned separately. When sockets need to go
    // somewhere with no collision nearby, such as the player's own body, this
    // becomes a socket registry instead.
    UWorld* World = GetWorld();
    if (!World)
    {
        return nullptr;
    }

    const FVector Origin = Actor->GetActorLocation();

    TArray<FOverlapResult> Hits;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(TactusSocketSearch), false, Actor);
    Params.AddIgnoredActor(GetOwner());   // never the pawn doing the holding
    World->OverlapMultiByObjectType(Hits, Origin, FQuat::Identity,
        FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects),
        FCollisionShape::MakeSphere(SocketSearchRadius), Params);

    TSet<AActor*> Owners;
    for (const FOverlapResult& Hit : Hits)
    {
        if (AActor* Owner = Hit.GetActor())
        {
            Owners.Add(Owner);
        }
    }

    // One line per release, plus one per socket that was considered and
    // skipped. Without this, "no socket in range" is completely silent and
    // looks identical to "the release never happened".
    UE_LOG(LogTactus, Verbose, TEXT("released %s, %d actor(s) within %.0f cm"),
        *Actor->GetName(), Owners.Num(), SocketSearchRadius);

    UTactusSocketComponent* Best = nullptr;
    float BestDistSq = TNumericLimits<float>::Max();

    for (AActor* Candidate : Owners)
    {
        if (!IsValid(Candidate) || Candidate == Actor)
        {
            continue;   // an object cannot socket into itself
        }

        TArray<UTactusSocketComponent*> Sockets;
        Candidate->GetComponents<UTactusSocketComponent>(Sockets);

        for (UTactusSocketComponent* Socket : Sockets)
        {
            if (!Socket->CanAccept(Actor))
            {
                UE_LOG(LogTactus, Verbose, TEXT("  %s.%s skipped (%s)"),
                    *Candidate->GetName(), *Socket->GetName(),
                    Socket->IsOccupied() ? TEXT("occupied") : TEXT("tag mismatch"));
                continue;
            }

            // Each socket decides its own reach: inside its owner's catch
            // volume if it has one, otherwise within its own SnapRadius.
            if (!Socket->IsInRange(Origin))
            {
                UE_LOG(LogTactus, Verbose, TEXT("  %s.%s skipped (out of range)"),
                    *Candidate->GetName(), *Socket->GetName());
                continue;
            }

            // Among the sockets in range, the nearest free one wins. Occupied
            // and wrong-tag sockets were already filtered out by CanAccept.
            const float DistSq =
                FVector::DistSquared(Origin, Socket->GetComponentLocation());

            if (DistSq < BestDistSq)
            {
                BestDistSq = DistSq;
                Best = Socket;
            }
        }
    }

    if (!Best)
    {
        UE_LOG(LogTactus, Verbose, TEXT("  no socket took %s"), *Actor->GetName());
    }

    return Best;
}

void UTactusInteractorComponent::UpdateHover()
{
    AActor* NewHovered = FindBestCandidate();

    if (NewHovered == CurrentHovered)
    {
        return;
    }

    // Old one first, so a two-hand handover never dips to zero hovers.
    if (IsValid(CurrentHovered) && CurrentHovered->Implements<UTactusInteractable>())
    {
        ITactusInteractable::Execute_OnHoverEnd(CurrentHovered, this);
    }

    CurrentHovered = NewHovered;

    if (IsValid(CurrentHovered))
    {
        ITactusInteractable::Execute_OnHoverBegin(CurrentHovered, this);
    }

    OnHoverChanged.Broadcast(this, CurrentHovered);
}


// --------------------------------------------------------------------------------------------------------------

// Grab

FText UTactusInteractorComponent::GetGrabbedName() const
{
    if (!CurrentGrabbed)
    {
        return FText::GetEmpty();
    }
    return ITactusInteractable::Execute_GetInteractableName(CurrentGrabbed);
}

void UTactusInteractorComponent::Grab()
{
    if (CurrentGrabbed)
    {
        return;  // already holding something
    }

    AActor* Target = CurrentHovered;
    if (!IsValid(Target) || !Target->Implements<UTactusGrabbable>())
    {
        return;
    }

    // The handoff case. If another interactor already holds this, make it let
    // go first. This is why the interactable keeps a back-pointer: the
    // alternative is searching every interactor in the scene.
    UTactusInteractorComponent* Holder =
        ITactusGrabbable::Execute_GetHoldingInteractor(Target);
    if (Holder && Holder != this)
    {
        Holder->Release();
    }

    // If it is sitting in a socket, take it out of the socket first. The
    // attachment itself is the source of truth here, so there is no second
    // pointer that could fall out of sync with reality.
    if (USceneComponent* TargetRoot = Target->GetRootComponent())
    {
        if (UTactusSocketComponent* Socket =
                Cast<UTactusSocketComponent>(TargetRoot->GetAttachParent()))
        {
            Socket->ReleaseOccupant();
        }
    }

    CurrentGrabbed = Target;
    ITactusGrabbable::Execute_OnGrabbed(CurrentGrabbed, this);
}

void UTactusInteractorComponent::Release()
{
    if (!IsValid(CurrentGrabbed))
    {
        CurrentGrabbed = nullptr;
        return;
    }

    AActor* Released = CurrentGrabbed;
    CurrentGrabbed = nullptr;   // clear first, so a re-entrant call is safe
    ITactusGrabbable::Execute_OnReleased(Released, this);

    // Let go over something that wants this and it goes in rather than falling.
    // After OnReleased, not before: OnReleased is where the object detaches from
    // the hand, and doing it the other way round would undo the socket attach.
    // A constrained actor (drawer, dial, door) is fixed to its hinge or rail
    // and can never go in a socket, so do not search for one.
    if (Released->IsA<ATactusConstrainedActor>())
    {
        return;
    }

    if (UTactusSocketComponent* Socket = FindSocketFor(Released))
    {
        Socket->TryAccept(Released);
    }
}

// --------------------------------------------------------------------------------------------------------------

// Activate

FText UTactusInteractorComponent::GetActivatedName() const
{
    if (!CurrentActivated)
    {
        return FText::GetEmpty();
    }
    return ITactusInteractable::Execute_GetInteractableName(CurrentActivated);
}

void UTactusInteractorComponent::BeginActivate()
{
    if (CurrentActivated)
    {
        return;
    }

    // Held takes priority over hovered. Holding a flashlight and pressing the
    // trigger should switch that flashlight on, not whatever else is in reach.
    // With nothing held, activate what is hovered, so a wall button can be
    // pressed without picking it up.
    AActor* Target = IsValid(CurrentGrabbed) ? CurrentGrabbed.Get() : CurrentHovered.Get();

    if (!IsValid(Target) || !Target->Implements<UTactusActivatable>())
    {
        return;
    }

    CurrentActivated = Target;
    ITactusActivatable::Execute_OnActivated(CurrentActivated, this);
}

void UTactusInteractorComponent::EndActivate()
{
    if (!IsValid(CurrentActivated))
    {
        CurrentActivated = nullptr;
        return;
    }

    AActor* Target = CurrentActivated;
    CurrentActivated = nullptr;
    ITactusActivatable::Execute_OnDeactivated(Target, this);
}