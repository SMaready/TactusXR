#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TactusProcedure.generated.h"

// What has to be true in the world for a step to count as done.
UENUM(BlueprintType)
enum class ETactusCondition : uint8
{
    // Enough sockets on the target actor(s) are holding something.
    SocketFilled    UMETA(DisplayName = "Socket Filled"),

    // A constrained actor (dial, drawer, door, button) has reached Threshold.
    ValueAtLeast    UMETA(DisplayName = "Value At Least"),

    // A constrained actor has come back down to Threshold, e.g. a door closed.
    ValueAtMost     UMETA(DisplayName = "Value At Most"),

    // Nothing in the world decides it. Blueprint calls CompleteStep(Id).
    // The escape hatch for anything the toolkit has no event for.
    Manual          UMETA(DisplayName = "Manual")
};

// One step of a procedure. Everything here is data: a new procedure needs no
// new C++, the same rule as constrained actor presets.
//
// Steps find their objects by actor tag, because a Data Asset cannot point at
// actors placed in a level. Same pattern as a socket's AcceptedTag.
USTRUCT(BlueprintType)
struct TACTUS_API FTactusStep
{
    GENERATED_BODY()

    // Unique within the procedure. Used by Requires and by CompleteStep.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Step")
    FName Id;

    // Short heading for the dashboard, e.g. "Load the washer".
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Step")
    FText Title;

    // One line telling the trainee what to do.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Step", meta = (MultiLine = true))
    FText Instruction;

    // Ids of steps that must be complete before this one can count.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Step")
    TArray<FName> Requires;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Condition")
    ETactusCondition Condition = ETactusCondition::SocketFilled;

    // Actor tag of the object(s) the condition looks at: the tray, the washer
    // door, the dial. Ignored for Manual.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Condition",
        meta = (EditCondition = "Condition != ETactusCondition::Manual"))
    FName TargetTag;

    // For Value conditions, 0..1. Same normalised value the constrained actor reports.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Condition",
        meta = (ClampMin = "0.0", ClampMax = "1.0",
                EditCondition = "Condition == ETactusCondition::ValueAtLeast || Condition == ETactusCondition::ValueAtMost"))
    float Threshold = 1.f;

    // For SocketFilled: how many sockets on the target must be holding something.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Condition",
        meta = (ClampMin = "1", EditCondition = "Condition == ETactusCondition::SocketFilled"))
    int32 RequiredCount = 1;

    // For SocketFilled: every item in the target's sockets must have this state,
    // e.g. "Clean". A step with a required state is re-checked after it
    // completes, so a later state change can reopen it.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Condition",
        meta = (EditCondition = "Condition == ETactusCondition::SocketFilled"))
    FName RequiredItemState;

    // Who the state changes below apply to when this step completes: actors with
    // this tag, plus whatever is sitting in their sockets. For a wash cycle, the
    // washer rack, so the instruments in it become clean.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Effect")
    FName EffectTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Effect")
    FName AddStateOnComplete;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Effect")
    FName RemoveStateOnComplete;
};

// "Putting an item in a socket on an actor with ZoneTag changes its state."
//
// This is how a procedure expresses things like contamination without the
// toolkit knowing what contamination is. The sterile processing demo uses one
// rule: an item that is Clean, placed in the sink, loses Clean, gains Dirty, and
// it counts as a violation. A cooking sim could use the same struct for raw meat
// touching a cutting board.
USTRUCT(BlueprintType)
struct TACTUS_API FTactusZoneRule
{
    GENERATED_BODY()

    // Actor tag of the zone, e.g. "Sink". Applies to items placed in any of its sockets.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Zone")
    FName ZoneTag;

    // Only applies if the item has this state. None means always.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Zone")
    FName IfItemHasState;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Zone")
    FName AddState;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Zone")
    FName RemoveState;

    // Record a StateViolation event when this rule fires. False for rules that
    // are just part of the procedure, true for mistakes.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Zone")
    bool bIsViolation = false;
};

// A procedure as data. One asset per procedure: right-click in the Content
// Browser, Miscellaneous, Data Asset, TactusProcedure.
UCLASS(BlueprintType)
class TACTUS_API UTactusProcedure : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Procedure")
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Procedure")
    TArray<FTactusStep> Steps;

    // State changes caused by where items are put, checked on every socket fill.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Procedure")
    TArray<FTactusZoneRule> ZoneRules;

    // Scoring. The score starts here and loses the penalty for each event,
    // never going below zero. Per procedure, so a procedure where order matters
    // more than cleanliness can say so.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Scoring", meta = (ClampMin = "0.0"))
    float StartingScore = 100.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Scoring", meta = (ClampMin = "0.0"))
    float OrderErrorPenalty = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Scoring", meta = (ClampMin = "0.0"))
    float StateViolationPenalty = 15.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Scoring", meta = (ClampMin = "0.0"))
    float InvalidationPenalty = 10.f;
};
