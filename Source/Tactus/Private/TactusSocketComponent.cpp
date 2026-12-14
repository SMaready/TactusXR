#include "TactusSocketComponent.h"
#include "TactusLog.h"

#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Actor.h"

UTactusSocketComponent::UTactusSocketComponent()
{
    // Nothing to do per frame. See the note in the header.
    PrimaryComponentTick.bCanEverTick = false;

    // Invisible in game, visible in the editor so you can see where the slot is
    // while placing things.
#if WITH_EDITORONLY_DATA
    bVisualizeComponent = true;
#endif
}

void UTactusSocketComponent::BeginPlay()
{
    Super::BeginPlay();

    if (AActor* Owner = GetOwner(); Owner && !CatchVolumeTag.IsNone())
    {
        CatchVolume = Owner->FindComponentByTag<UBoxComponent>(CatchVolumeTag);
    }

    // Says at startup which reach rule each socket is using. Without this, a
    // missing or misspelled tag silently falls back to SnapRadius.
    if (CatchVolume)
    {
        UE_LOG(LogTactus, Verbose, TEXT("socket %s.%s using catch volume %s"),
            *GetNameSafe(GetOwner()), *GetName(), *CatchVolume->GetName());
    }
    else
    {
        UE_LOG(LogTactus, Verbose, TEXT("socket %s.%s has no catch volume tagged '%s', using SnapRadius %.0f"),
            *GetNameSafe(GetOwner()), *GetName(), *CatchVolumeTag.ToString(), SnapRadius);
    }
}

bool UTactusSocketComponent::IsInRange(const FVector& WorldLocation) const
{
    if (CatchVolume)
    {
        // Into the box's local space, which undoes its position, rotation and
        // scale, so a rotated or scaled tray still works. Then compare against
        // the unscaled half-size on each axis.
        const FVector Local =
            CatchVolume->GetComponentTransform().InverseTransformPosition(WorldLocation);
        const FVector Extent = CatchVolume->GetUnscaledBoxExtent();
        return FMath::Abs(Local.X) <= Extent.X
            && FMath::Abs(Local.Y) <= Extent.Y
            && FMath::Abs(Local.Z) <= Extent.Z;
    }

    return FVector::DistSquared(WorldLocation, GetComponentLocation())
        <= FMath::Square(SnapRadius);
}

bool UTactusSocketComponent::CanAccept(AActor* Candidate) const
{
    if (IsOccupied() || !IsValid(Candidate))
    {
        return false;
    }

    // An unset tag means this socket takes anything.
    if (AcceptedTag.IsNone())
    {
        return true;
    }

    // Actor tags are built into AActor and editable in the Details panel, so an
    // object needs no Tactus-specific property to be socketable.
    return Candidate->ActorHasTag(AcceptedTag);
}

bool UTactusSocketComponent::TryAccept(AActor* Candidate)
{
    if (!CanAccept(Candidate))
    {
        // Say why. A silent refusal makes "socket is full", "wrong tag" and
        // "the search never reached this socket" look identical, and those are
        // three different problems with three different fixes.
        const TCHAR* Reason =
            !IsValid(Candidate) ? TEXT("invalid actor")
            : IsOccupied()      ? TEXT("already occupied")
                                : TEXT("tag mismatch");

        UE_LOG(LogTactus, Verbose, TEXT("socket %s.%s refused %s (%s; wants '%s')"),
            *GetNameSafe(GetOwner()), *GetName(),
            IsValid(Candidate) ? *Candidate->GetName() : TEXT("<invalid>"),
            Reason,
            *AcceptedTag.ToString());

        return false;
    }

    // A simulating body ignores attachment entirely, so physics has to come off
    // first or the object will sit where it fell and look broken.
    if (UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(Candidate->GetRootComponent()))
    {
        if (Root->IsSimulatingPhysics())
        {
            Root->SetSimulatePhysics(false);
        }
    }

    const FAttachmentTransformRules Rules(
        EAttachmentRule::SnapToTarget,
        bSnapRotation ? EAttachmentRule::SnapToTarget : EAttachmentRule::KeepWorld,
        EAttachmentRule::KeepWorld,
        false);

    Candidate->AttachToComponent(this, Rules);

    CurrentOccupant = Candidate;
    OnSocketFilled.Broadcast(this, CurrentOccupant);

    UE_LOG(LogTactus, Verbose, TEXT("socket %s.%s accepted %s"),
        *GetNameSafe(GetOwner()), *GetName(), *Candidate->GetName());

    return true;
}

void UTactusSocketComponent::ReleaseOccupant()
{
    if (!CurrentOccupant)
    {
        return;
    }

    // Clear before calling out, so anything reacting to the event cannot see
    // stale state. Same rule as Release and EndActivate on the interactor.
    AActor* Leaving = CurrentOccupant;
    CurrentOccupant = nullptr;

    Leaving->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

    OnSocketEmptied.Broadcast(this, Leaving);

    UE_LOG(LogTactus, Verbose, TEXT("socket %s.%s released %s"),
        *GetNameSafe(GetOwner()), *GetName(), *Leaving->GetName());
}
