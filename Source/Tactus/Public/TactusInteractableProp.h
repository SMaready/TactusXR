#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TactusInteractable.h"
#include "TactusGrabbable.h"
#include "TactusActivatable.h"
#include "TactusInteractableProp.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;

// Reference implementation of ITactusInteractable.
UCLASS(Blueprintable, Category = "Tactus")
class TACTUS_API ATactusInteractableProp : public AActor, public ITactusInteractable, public ITactusGrabbable, public ITactusActivatable
{
    GENERATED_BODY()

public:
    ATactusInteractableProp();

    virtual bool CanInteract_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual void OnHoverBegin_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual void OnHoverEnd_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual FText GetInteractableName_Implementation() override;
    // --- ITactusGrabbable ---
    virtual void OnGrabbed_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual void OnReleased_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual UTactusInteractorComponent* GetHoldingInteractor_Implementation() override;

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    int32 GetHoverCount() const { return HoverCount; }

    // --- ITactusActivatable ---
    virtual void OnActivated_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual void OnDeactivated_Implementation(UTactusInteractorComponent* Interactor) override;

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    bool IsActivated() const { return bIsActivated; }

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UStaticMeshComponent> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    bool bInteractionEnabled = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    TObjectPtr<UMaterialInterface> HighlightMaterial;

    /**
     * Overlay while the prop is held. Falls back to HighlightMaterial when unset,
     * so leaving this empty keeps the existing behaviour instead of producing a
     * prop that loses its highlight the moment you pick it up.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    TObjectPtr<UMaterialInterface> GrabbedMaterial;

    /**
     * Overlay while activated. Highest priority of the three, because activation
     * is the thing the player just did on purpose. Also falls back to
     * HighlightMaterial when unset.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    TObjectPtr<UMaterialInterface> ActivatedMaterial;

    void RefreshHighlight();

    /** Physics resumes on release. Set false for props that should stay put. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    bool bSimulatePhysics = true;

    virtual void BeginPlay() override;

private:
    // A count, not a bool. Both hands can hover the same object.
    int32 HoverCount = 0;

    // The interactor currently holding this prop, if any.
    UPROPERTY(Transient)
    TObjectPtr<UTactusInteractorComponent> HoldingInteractor = nullptr;

	// Whether the prop is currently activated.
	bool bIsActivated = false;
};