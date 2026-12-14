#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TactusProcedureRunner.generated.h"

class UTactusProcedure;
class UTactusSocketComponent;
class ATactusConstrainedActor;
struct FTactusStep;

UENUM(BlueprintType)
enum class ETactusStepStatus : uint8
{
    Locked      UMETA(DisplayName = "Locked"),      // a required step is not done yet
    Available   UMETA(DisplayName = "Available"),   // can be done now
    Complete    UMETA(DisplayName = "Complete")
};

UENUM(BlueprintType)
enum class ETactusProcedureEventType : uint8
{
    StepCompleted       UMETA(DisplayName = "Step Completed"),
    OrderError          UMETA(DisplayName = "Order Error"),
    // An item was put somewhere it should not be: a zone rule marked as a
    // violation fired, or an item lacking a step's required state was placed
    // where that step needs it. The demo calls this contamination.
    StateViolation      UMETA(DisplayName = "State Violation"),
    StepInvalidated     UMETA(DisplayName = "Step Invalidated"),
    ProcedureCompleted  UMETA(DisplayName = "Procedure Completed")
};

// One entry in the session record. Scoring and export read this list and
// nothing else, so anything worth scoring has to be recorded here.
USTRUCT(BlueprintType)
struct TACTUS_API FTactusProcedureEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Procedure")
    ETactusProcedureEventType Type = ETactusProcedureEventType::StepCompleted;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Procedure")
    FName StepId;

    // Seconds since the procedure started.
    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Procedure")
    float Time = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Procedure")
    FString Detail;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTactusStepStatusChanged,
    FName, StepId, ETactusStepStatus, NewStatus);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTactusProcedureEventRecorded,
    const FTactusProcedureEvent&, Event);

// Runs one procedure in the level. Place it, point it at a UTactusProcedure
// asset, and it listens to the sockets and constrained actors the steps name.
//
// It re-checks the whole procedure against the CURRENT state of the world on
// every event, rather than reacting to the specific event. That way an item put
// in a socket before its step unlocked still counts once it does, instead of the
// step waiting forever for an event that already happened.
UCLASS(Blueprintable, ClassGroup = (Tactus))
class TACTUS_API ATactusProcedureRunner : public AActor
{
    GENERATED_BODY()

public:
    ATactusProcedureRunner();

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Procedure")
    TObjectPtr<UTactusProcedure> Procedure;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Procedure")
    bool bStartOnBeginPlay = true;

    // Write the session record to Saved/TactusSessions when the procedure finishes.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Procedure")
    bool bExportOnComplete = true;

    // Reset everything and start from the first step.
    UFUNCTION(BlueprintCallable, Category = "Tactus|Procedure")
    void StartProcedure();

    // For Manual steps. Strict: a step that is still locked records an order
    // error and does not complete. Returns true if the step completed.
    UFUNCTION(BlueprintCallable, Category = "Tactus|Procedure")
    bool CompleteStep(FName StepId);

    UFUNCTION(BlueprintPure, Category = "Tactus|Procedure")
    ETactusStepStatus GetStepStatus(FName StepId) const;

    // Index of the first step that is not complete, or INDEX_NONE when done.
    // What the dashboard shows as "current step".
    UFUNCTION(BlueprintPure, Category = "Tactus|Procedure")
    int32 GetCurrentStepIndex() const;

    UFUNCTION(BlueprintPure, Category = "Tactus|Procedure")
    bool IsProcedureComplete() const { return bProcedureComplete; }

    UFUNCTION(BlueprintPure, Category = "Tactus|Procedure")
    bool IsRunning() const { return bRunning; }

    // Full path of the last session file written, or empty.
    UFUNCTION(BlueprintPure, Category = "Tactus|Procedure")
    FString GetLastExportPath() const { return LastExportPath; }

    UFUNCTION(BlueprintPure, Category = "Tactus|Procedure")
    float GetElapsedTime() const;

    UFUNCTION(BlueprintPure, Category = "Tactus|Procedure")
    const TArray<FTactusProcedureEvent>& GetEvents() const { return Events; }

    UPROPERTY(BlueprintAssignable, Category = "Tactus|Procedure")
    FTactusStepStatusChanged OnStepStatusChanged;

    UPROPERTY(BlueprintAssignable, Category = "Tactus|Procedure")
    FTactusProcedureEventRecorded OnEventRecorded;

protected:
    virtual void BeginPlay() override;

    UFUNCTION()
    void HandleSocketFilled(UTactusSocketComponent* Socket, AActor* Actor);

    UFUNCTION()
    void HandleSocketEmptied(UTactusSocketComponent* Socket, AActor* Actor);

    UFUNCTION()
    void HandleValueChanged(float NewValue);

private:
    void BindToWorld();
    void Evaluate();
    bool IsConditionMet(int32 StepIndex) const;
    bool AreRequirementsComplete(const FTactusStep& Step) const;
    void SetStatus(int32 StepIndex, ETactusStepStatus NewStatus);
    void CompleteStepInternal(int32 StepIndex);
    void ApplyEffects(const FTactusStep& Step);
    void RecordEvent(ETactusProcedureEventType Type, FName StepId, const FString& Detail);

    int32 FindStepIndex(FName StepId) const;
    const TArray<AActor*>& ActorsWithTag(FName Tag) const;
    void GatherSockets(FName Tag, TArray<UTactusSocketComponent*>& Out) const;

    // Parallel to Procedure->Steps.
    TArray<ETactusStepStatus> Status;
    TArray<bool> LastConditionMet;   // so an order error is recorded once per attempt, not every frame
    TArray<bool> ManualDone;

    TArray<FTactusProcedureEvent> Events;

    // Tag lookups resolved once at start. Not UPROPERTY: rebuilt every start,
    // and the actors are owned by the level.
    mutable TMap<FName, TArray<AActor*>> TagCache;

    FString LastExportPath;

    float StartTime = 0.f;
    float CompletedElapsed = 0.f;   // the clock stops when the procedure finishes
    bool bRunning = false;
    bool bProcedureComplete = false;
    bool bEvaluating = false;
};
