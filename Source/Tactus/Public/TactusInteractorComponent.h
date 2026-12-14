#pragma once

#include "CoreMinimal.h"
#include "Components/SphereComponent.h"
#include "TactusInteractorComponent.generated.h"

class UTactusSocketComponent;

UENUM(BlueprintType)
enum class ETactusHand : uint8
{
    Left  UMETA(DisplayName = "Left"),
    Right UMETA(DisplayName = "Right")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTactusHoverChanged,
    UTactusInteractorComponent*, Interactor, AActor*, NewHovered);

    // One per hand. It IS the overlap volume rather than owning one.
UCLASS(ClassGroup = (Tactus), meta = (BlueprintSpawnableComponent))
class TACTUS_API UTactusInteractorComponent : public USphereComponent
{
    GENERATED_BODY()

public:
    UTactusInteractorComponent();

    virtual void TickComponent(float DeltaTime, ELevelTick TickType,
        FActorComponentTickFunction* ThisTickFunction) override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Interaction")
    ETactusHand Hand = ETactusHand::Left;

    // Reach in centimetres. Roughly a palm.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    float InteractionRadius = 10.f;

    // How far around a released object to look for socket owners, in
    // centimetres. Separate from InteractionRadius so hand reach and socket
    // reach can be tuned independently.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    float SocketSearchRadius = 40.f;

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    AActor* GetHoveredActor() const { return CurrentHovered; }

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    FText GetHoveredName() const;

    UPROPERTY(BlueprintAssignable, Category = "Tactus|Interaction")
    FTactusHoverChanged OnHoverChanged;

    /** Take hold of whatever is currently hovered, if it is grabbable. */
    UFUNCTION(BlueprintCallable, Category = "Tactus|Interaction")
    void Grab();

    /** Let go of whatever is held. */
    UFUNCTION(BlueprintCallable, Category = "Tactus|Interaction")
    void Release();

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    AActor* GetGrabbedActor() const { return CurrentGrabbed; }

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    FText GetGrabbedName() const;

    /** Trigger pressed. Targets what is held, or what is hovered if nothing is held. */
    UFUNCTION(BlueprintCallable, Category = "Tactus|Interaction")
    void BeginActivate();

    /** Trigger released. */
    UFUNCTION(BlueprintCallable, Category = "Tactus|Interaction")
    void EndActivate();

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    AActor* GetActivatedActor() const { return CurrentActivated; }

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    FText GetActivatedName() const;

protected:
    virtual void BeginPlay() override;

    void UpdateHover();

    // Closest wins. Predictable beats clever when there is no cursor.
    AActor* FindBestCandidate() const;

    // A socket near this hand that will take the given actor, nearest first.
    // Null if nothing nearby wants it.
    UTactusSocketComponent* FindSocketFor(AActor* Actor) const;

    /** Authoritative hover state. The interactor owns this. */
    UPROPERTY(Transient)
    TObjectPtr<AActor> CurrentHovered = nullptr;

    /** Authoritative held state. The interactor owns this. */
    UPROPERTY(Transient)
    TObjectPtr<AActor> CurrentGrabbed = nullptr;

	/** Authoritative activated state. The interactor owns this. */
    UPROPERTY(Transient)
	TObjectPtr<AActor> CurrentActivated = nullptr;
};