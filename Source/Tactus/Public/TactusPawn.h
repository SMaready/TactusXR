#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "TactusPawn.generated.h"

class UCameraComponent;
class UCapsuleComponent;
class UFloatingPawnMovement;
class UMotionControllerComponent;
class USceneComponent;
class UTextRenderComponent;
class UTactusInputConfig;
class UTactusInteractorComponent;
class UXRDeviceVisualizationComponent;
struct FInputActionValue;

UCLASS(Blueprintable, Category = "Tactus")
class TACTUS_API ATactusPawn : public APawn
{
    GENERATED_BODY()

public:
    ATactusPawn();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void PossessedBy(AController* NewController) override;
    virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

    // Simple haptic pulse. Weeks 3-6 will lean on this constantly.
    UFUNCTION(BlueprintCallable, Category = "Tactus|Haptics")
    void PlayHaptic(bool bRightHand, float Intensity = 0.5f, float Duration = 0.1f);

protected:
    // The root, and the thing the movement component actually moves. Collision
    // only blocks you if the moved component IS the collision shape.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UCapsuleComponent> CollisionCapsule;

    // Sits at the capsule's feet. Everything the headset tracks hangs off this.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<USceneComponent> TrackingOrigin;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UCameraComponent> Camera;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UMotionControllerComponent> LeftController;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UMotionControllerComponent> RightController;

    /** Renders the physical controller model. Cosmetic, but it shows where your hand is. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UXRDeviceVisualizationComponent> LeftControllerMesh;

    /** Renders the physical controller model. Cosmetic, but it shows where your hand is. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UXRDeviceVisualizationComponent> RightControllerMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus|Interaction")
    TObjectPtr<UTactusInteractorComponent> LeftInteractor;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus|Interaction")
    TObjectPtr<UTactusInteractorComponent> RightInteractor;

    // Wrist-mounted debug readout. Turn off for demos.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus|Debug")
    TObjectPtr<UTextRenderComponent> DebugText;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus|Movement")
    TObjectPtr<UFloatingPawnMovement> MovementComponent;

    // Walking pace. Running in VR is unpleasant for most people.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Movement")
    float MoveSpeed = 220.f;

    // Degrees per flick of the turn stick.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Movement")
    float SnapTurnAngle = 45.f;

    // How far the stick travels before a turn fires. It re-arms at half this.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Movement")
    float TurnThreshold = 0.7f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Debug")
    bool bShowDebugReadout = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tactus|Input")
    TObjectPtr<UTactusInputConfig> InputConfig;

    // --- Current input state. Week 3 replaces these with real interaction events. ---
    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Input")
    bool bGrabLeft = false;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Input")
    bool bGrabRight = false;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Input")
    bool bActivateLeft = false;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Input")
    bool bActivateRight = false;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Input")
    FVector2D MoveAxis = FVector2D::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Input")
    FVector2D TurnAxis = FVector2D::ZeroVector;

private:
    // Called from PossessedBy, which is when a controller actually exists. BeginPlay only worked becaue the pawn is auto possessed.
    void ApplyInputMappingContext();

    // Drags the capsule under wherever your head actually is, then slides the
    // tracking origin back so the view does not jump.
    void UpdateCapsuleToHead();

    void ApplyMovement();
    void UpdateSnapTurn();
    void SnapTurn(float DegreesDelta);

    // False while the turn stick is still held past the threshold.
    bool bTurnReady = true;

    void OnGrabLeftStarted(const FInputActionValue& Value);
    void OnGrabLeftCompleted(const FInputActionValue& Value);
    void OnGrabRightStarted(const FInputActionValue& Value);
    void OnGrabRightCompleted(const FInputActionValue& Value);

    void OnActivateLeftStarted(const FInputActionValue& Value);
    void OnActivateLeftCompleted(const FInputActionValue& Value);
    void OnActivateRightStarted(const FInputActionValue& Value);
    void OnActivateRightCompleted(const FInputActionValue& Value);

    void OnMove(const FInputActionValue& Value);
    void OnTurn(const FInputActionValue& Value);
    void OnMenu(const FInputActionValue& Value);
};
