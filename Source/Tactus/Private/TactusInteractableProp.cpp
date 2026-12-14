#include "TactusInteractableProp.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "TactusInteractorComponent.h"

ATactusInteractableProp::ATactusInteractableProp()
{
    PrimaryActorTick.bCanEverTick = false;

    Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
    SetRootComponent(Mesh);

    // Must generate overlaps or the interactor will never find it.
    Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Mesh->SetCollisionObjectType(ECC_PhysicsBody);
    Mesh->SetCollisionResponseToAllChannels(ECR_Block);
    Mesh->SetGenerateOverlapEvents(true);

    DisplayName = FText::FromString(TEXT("Prop"));
}

bool ATactusInteractableProp::CanInteract_Implementation(UTactusInteractorComponent* Interactor)
{
    return bInteractionEnabled;
}

void ATactusInteractableProp::OnHoverBegin_Implementation(UTactusInteractorComponent* Interactor)
{
    ++HoverCount;
    RefreshHighlight();
}

void ATactusInteractableProp::OnHoverEnd_Implementation(UTactusInteractorComponent* Interactor)
{
    HoverCount = FMath::Max(0, HoverCount - 1);
    RefreshHighlight();
}

FText ATactusInteractableProp::GetInteractableName_Implementation()
{
    return DisplayName;
}

void ATactusInteractableProp::RefreshHighlight()
{
    if (!Mesh)
    {
        return;
    }

    const bool bHovered = HoverCount > 0;
    const bool bHeld = HoldingInteractor != nullptr;
    const bool bAnyState = bHovered || bHeld || bIsActivated;

    // One overlay wins, most specific state first. Each falls back to
    // HighlightMaterial when the more specific one is unset, so a prop that only
    // has a hover material still shows something while held or activated rather
    // than going blank at the moment the player acts on it.
    UMaterialInterface* Overlay = nullptr;
    if (bIsActivated)
    {
        Overlay = (ActivatedMaterial != nullptr) ? ActivatedMaterial.Get() : HighlightMaterial.Get();
    }
    else if (bHeld)
    {
        Overlay = (GrabbedMaterial != nullptr) ? GrabbedMaterial.Get() : HighlightMaterial.Get();
    }
    else if (bHovered)
    {
        Overlay = HighlightMaterial.Get();
    }

    // Overlay material draws the mesh a second time on top. Visible immediately,
    // unlike custom depth which needs a post-process to show anything.
    Mesh->SetOverlayMaterial(Overlay);

    // Marks the mesh for an outline post-process. Nothing visible until that
    // material exists; the wrist readout is the signal for now.
    Mesh->SetRenderCustomDepth(bAnyState);
    Mesh->SetCustomDepthStencilValue(bAnyState ? 1 : 0);

    // Deliberately does not touch the transform. An earlier version scaled the
    // mesh to 1.2 while activated, and its else branch set the scale to exactly
    // 1.0, which silently discarded whatever scale had been authored in the level
    // the first time anything hovered the prop. Feedback belongs in the material,
    // not in state the designer also owns.
}

void ATactusInteractableProp::BeginPlay()
{
    Super::BeginPlay();
    if (Mesh)
    {
        Mesh->SetSimulatePhysics(bSimulatePhysics);
    }
}

void ATactusInteractableProp::OnGrabbed_Implementation(UTactusInteractorComponent* Interactor)
{
    if (!Mesh || !Interactor)
    {
        return;
    }

    HoldingInteractor = Interactor;

    // Attachment rather than a physics constraint. Simple and stable. Known
    // limitation: a held object passes through walls. Week 4 revisits this.
    Mesh->SetSimulatePhysics(false);
    AttachToComponent(Interactor, FAttachmentTransformRules::KeepWorldTransform);

    RefreshHighlight();
}

void ATactusInteractableProp::OnReleased_Implementation(UTactusInteractorComponent* Interactor)
{
    HoldingInteractor = nullptr;

    DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

    if (Mesh && bSimulatePhysics)
    {
        Mesh->SetSimulatePhysics(true);
    }

    RefreshHighlight();
}

UTactusInteractorComponent* ATactusInteractableProp::GetHoldingInteractor_Implementation()
{
    return HoldingInteractor;
}

void ATactusInteractableProp::OnActivated_Implementation(UTactusInteractorComponent* Interactor)
{
    bIsActivated = true;
    RefreshHighlight();
}

void ATactusInteractableProp::OnDeactivated_Implementation(UTactusInteractorComponent* Interactor)
{
    bIsActivated = false;
    RefreshHighlight();
}