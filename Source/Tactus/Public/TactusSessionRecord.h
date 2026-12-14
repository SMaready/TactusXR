#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TactusSessionRecord.generated.h"

class ATactusProcedureRunner;

// How one step went.
USTRUCT(BlueprintType)
struct TACTUS_API FTactusStepResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    FName StepId;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    FText Title;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    bool bCompleted = false;

    // Seconds since the procedure started, at the step's last completion.
    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    float CompletedAt = 0.f;

    // Seconds between the previous completion (of any step) and this one.
    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    float Duration = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    int32 OrderErrors = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    int32 StateViolations = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    int32 Invalidations = 0;
};

// How a whole run went. Built from the runner's event list and nothing else,
// so it can be rebuilt at any point, not only at the end.
USTRUCT(BlueprintType)
struct TACTUS_API FTactusSessionSummary
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    FText ProcedureName;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    FDateTime StartedAtUtc;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    float TotalTime = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    bool bCompleted = false;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    int32 StepsCompleted = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    int32 TotalSteps = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    int32 OrderErrors = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    int32 StateViolations = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    int32 Invalidations = 0;

    // StartingScore minus penalties, never below zero. Weights come from the procedure.
    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    float Score = 0.f;

    UPROPERTY(BlueprintReadOnly, Category = "Tactus|Session")
    TArray<FTactusStepResult> Steps;
};

UCLASS()
class TACTUS_API UTactusSessionLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, Category = "Tactus|Session")
    static FTactusSessionSummary BuildSummary(const ATactusProcedureRunner* Runner);

    // Writes the summary plus the full event list as JSON to
    // <Project>/Saved/TactusSessions/<Procedure>_<UTC timestamp>.json.
    // Returns false if there is nothing to write or the write failed.
    UFUNCTION(BlueprintCallable, Category = "Tactus|Session")
    static bool ExportToJson(const ATactusProcedureRunner* Runner, FString& OutPath);
};
