#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TactusInteractable.h"
#include "TactusGrabbable.h"
#include "TactusConstrainedActor.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UTactusInteractorComponent;

/** Which single degree of freedom this object is allowed to move in. */
UENUM(BlueprintType)
enum class ETactusConstraintMode : uint8
{
    /** Slides along LocalAxis. Travel limits are centimetres. */
    Linear  UMETA(DisplayName = "Linear"),

    /** Rotates about LocalAxis. Travel limits are degrees. */
    Angular UMETA(DisplayName = "Angular")
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTactusValueChanged, float, NewValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTactusThresholdCrossed, float, Threshold, bool, bRising);

/**
 * An object that can only move in one degree of freedom: a door, valve, dial,
 * drawer, lever or button.
 *
 * The mechanism is kinematic, not physics driven. While the object is held, the
 * hand's world position is projected onto the one allowed axis and the mesh is
 * moved there directly. The engine's physics solver is not involved.
 *
 * That choice is what makes Value exactly reproducible, which the task graph
 * depends on: a threshold event has to mean the same thing on every run. The
 * cost is that the mesh does not collide with anything while it is moving, and
 * has no weight or inertia.
 *
 * Value is always normalised to 0..1 regardless of mode, so a valve that turns
 * 1080 degrees and a drawer that slides 40cm are read the same way by everything
 * downstream.
 *
 * Blueprint presets (BP_Lever, BP_Dial, BP_Drawer, BP_Button) are configurations
 * of this class, not C++ subclasses.
 */
UCLASS(Blueprintable, ClassGroup = (Tactus))
class TACTUS_API ATactusConstrainedActor : public AActor,
                                           public ITactusInteractable,
                                           public ITactusGrabbable
{
    GENERATED_BODY()

public:
    ATactusConstrainedActor();

    virtual void Tick(float DeltaSeconds) override;

    // --- ITactusInteractable ---
    virtual bool CanInteract_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual void OnHoverBegin_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual void OnHoverEnd_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual FText GetInteractableName_Implementation() override;

    // --- ITactusGrabbable ---
    virtual void OnGrabbed_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual void OnReleased_Implementation(UTactusInteractorComponent* Interactor) override;
    virtual UTactusInteractorComponent* GetHoldingInteractor_Implementation() override;

    /** Current position, normalised. 0 is MinTravel, 1 is MaxTravel. */
    UFUNCTION(BlueprintPure, Category = "Tactus|Constraint")
    float GetValue() const { return CurrentValue; }

    /** Move the mechanism directly. Clamped to 0..1. Fires events like a hand would. */
    UFUNCTION(BlueprintCallable, Category = "Tactus|Constraint")
    void SetValue(float NewValue);

    UFUNCTION(BlueprintPure, Category = "Tactus|Constraint")
    bool IsHeld() const { return HoldingInteractor != nullptr; }

    UFUNCTION(BlueprintPure, Category = "Tactus|Interaction")
    int32 GetHoverCount() const { return HoverCount; }

    /** Fires whenever Value changes, held or not. */
    UPROPERTY(BlueprintAssignable, Category = "Tactus|Constraint")
    FTactusValueChanged OnValueChanged;

    /** Fires once per crossing. bRising is true when the value went up through it. */
    UPROPERTY(BlueprintAssignable, Category = "Tactus|Constraint")
    FTactusThresholdCrossed OnThresholdCrossed;

protected:
    virtual void BeginPlay() override;
    virtual void OnConstruction(const FTransform& Transform) override;

    // ---- Components ----

    /**
     * Fixed. This is the hinge for Angular mode and the slide origin for Linear.
     * Place Mesh relative to this in the Blueprint to set where the hinge is.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<USceneComponent> Anchor;

    /**
     * The node that actually moves. Sits at Anchor's origin and never leaves it
     * in Angular mode, so rotating Pivot swings everything under it around the
     * hinge. Mesh is its child, which means the mesh's authored offset and
     * rotation are left alone: you position the mesh once in the Blueprint and
     * the mechanism orbits it correctly without touching that transform.
     */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<USceneComponent> Pivot;

    /** The visible part. Position it relative to Pivot to set where the hinge is. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UStaticMeshComponent> Mesh;

    // ---- Constraint setup ----

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint")
    ETactusConstraintMode Mode = ETactusConstraintMode::Angular;

    /** The one allowed axis, in Anchor's local space. Normalised on use. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint")
    FVector LocalAxis = FVector::UpVector;

    /** Centimetres in Linear mode, degrees in Angular mode. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint")
    float MinTravel = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint")
    float MaxTravel = 90.f;

    /** Where the mechanism sits before anyone touches it, normalised. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float InitialValue = 0.f;

    /**
     * How far the hand may stray from the mechanism before the grab breaks, in
     * centimetres. Zero disables the check.
     *
     * This is a *change* in distance, not an absolute one. The hand-to-mesh gap is
     * recorded at the moment of grab, and the grab breaks once it has grown by more
     * than this much.
     *
     * Measuring the growth rather than the raw distance is what lets one number
     * work on every preset. Grab the tip of a 60cm lever and the hand starts 30cm
     * from the mesh origin; grab a drawer front and it starts at almost zero. An
     * absolute limit would mean something different on each of them and every
     * preset would need its own value. The growth is the same quantity either way:
     * how far the hand has wandered off since it took hold.
     *
     * Without any of this you can grab a lever and keep operating it from across
     * the room.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint", meta = (ClampMin = "0.0"))
    float BreakDistance = 40.f;

    // ---- Spring back ----

    /** A button or a spring-loaded lever returns to RestValue when let go. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint|Spring")
    bool bSpringBackToRest = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint|Spring", meta = (ClampMin = "0.0", ClampMax = "1.0", EditCondition = "bSpringBackToRest"))
    float RestValue = 0.f;

    /** Normalised units per second. 4.0 crosses the full travel in a quarter second. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint|Spring", meta = (ClampMin = "0.01", EditCondition = "bSpringBackToRest"))
    float SpringBackSpeed = 4.f;

    // ---- Detents ----

    /**
     * Normalised positions the mechanism prefers to sit at, for things with
     * discrete settings like a cycle selector. Empty means free movement.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint|Detents")
    TArray<float> Detents;

    /** How close, in normalised units, a detent has to be before it grabs. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint|Detents", meta = (ClampMin = "0.0", ClampMax = "0.5"))
    float DetentSnapRadius = 0.08f;

    // ---- Threshold events ----

    /**
     * Normalised values that fire OnThresholdCrossed when passed in either
     * direction. "The faucet counts as open past 0.8" is a threshold.
     */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Constraint")
    TArray<float> Thresholds;

    // ---- Interaction presentation ----

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    bool bInteractionEnabled = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Interaction")
    TObjectPtr<UMaterialInterface> HighlightMaterial;

    void RefreshHighlight();

    // ---- Mechanism internals ----

    /**
     * The hand's position expressed as travel, in centimetres (Linear) or
     * degrees (Angular). Angular readings wrap at +/-180; Tick unwraps them.
     */
    float ReadRawTravel(const FVector& HandWorldLocation) const;

    /** Nearest detent within DetentSnapRadius, or RawValue unchanged. */
    float ApplyDetents(float RawValue) const;

    /** Writes CurrentValue to Pivot's relative transform. */
    void ApplyValueToPivot();

    /** Clamps, fires threshold events, stores, moves the pivot, broadcasts. */
    void SetValueInternal(float NewValue);

    /** LocalAxis, normalised, with a fallback if it was left at zero. */
    FVector GetSafeAxis() const;

    /** A fixed direction perpendicular to the axis, used as angle zero. */
    FVector GetAngularReference(const FVector& Axis) const;

    /** Fires OnThresholdCrossed for every threshold between the two values. */
    void CheckThresholds(float OldValue, float NewValue);

    /** Travel in cm or degrees for a normalised value. */
    float ValueToTravel(float Value) const;

private:
    /** Normalised, 0..1. The one piece of state that matters. */
    float CurrentValue = 0.f;

    /**
     * Travel in real units (cm or degrees) built up across a grab.
     *
     * The mechanism is never set to the hand's absolute reading. On grab this
     * starts at wherever the mechanism already was, and each frame it moves by
     * how far the hand moved. Two things fall out of that. The object does not
     * jump to meet your hand when you grab it, and an angular mechanism can
     * turn past 360 degrees, because the per-frame change is unwrapped rather
     * than the absolute angle being read. The autoclave handwheel turns three
     * full rotations, which an absolute atan2 reading cannot represent.
     */
    float AccumulatedTravel = 0.f;

    /** Previous frame's raw reading, for the per-frame difference. */
    float LastRawReading = 0.f;

    /** Hand-to-mesh distance at the moment of grab. BreakDistance is measured from this. */
    float GrabStrayBaseline = 0.f;

    int32 HoverCount = 0;

    UPROPERTY(Transient)
    TObjectPtr<UTactusInteractorComponent> HoldingInteractor = nullptr;
};
