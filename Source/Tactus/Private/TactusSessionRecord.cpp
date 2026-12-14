#include "TactusSessionRecord.h"
#include "TactusLog.h"

#include "TactusProcedure.h"
#include "TactusProcedureRunner.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

FTactusSessionSummary UTactusSessionLibrary::BuildSummary(const ATactusProcedureRunner* Runner)
{
    FTactusSessionSummary Summary;
    if (!Runner || !Runner->Procedure)
    {
        return Summary;
    }

    const UTactusProcedure* Procedure = Runner->Procedure;

    Summary.ProcedureName = Procedure->DisplayName;
    Summary.TotalTime = Runner->GetElapsedTime();
    Summary.StartedAtUtc = FDateTime::UtcNow() - FTimespan::FromSeconds(Summary.TotalTime);
    Summary.bCompleted = Runner->IsProcedureComplete();
    Summary.TotalSteps = Procedure->Steps.Num();

    // One result per step, in procedure order.
    TMap<FName, int32> IndexOf;
    for (const FTactusStep& Step : Procedure->Steps)
    {
        FTactusStepResult& Result = Summary.Steps.AddDefaulted_GetRef();
        Result.StepId = Step.Id;
        Result.Title = Step.Title;
        IndexOf.Add(Step.Id, Summary.Steps.Num() - 1);
    }

    // Walk the event list in order. Duration is time since the previous
    // completion of any step, which for a linear procedure is "how long this
    // step took".
    float LastCompletion = 0.f;
    for (const FTactusProcedureEvent& Event : Runner->GetEvents())
    {
        FTactusStepResult* Result = nullptr;
        if (const int32* Index = IndexOf.Find(Event.StepId))
        {
            Result = &Summary.Steps[*Index];
        }

        switch (Event.Type)
        {
        case ETactusProcedureEventType::StepCompleted:
            if (Result)
            {
                Result->bCompleted = true;
                Result->CompletedAt = Event.Time;
                Result->Duration = Event.Time - LastCompletion;
            }
            LastCompletion = Event.Time;
            break;

        case ETactusProcedureEventType::OrderError:
            ++Summary.OrderErrors;
            if (Result) { ++Result->OrderErrors; }
            break;

        case ETactusProcedureEventType::StateViolation:
            ++Summary.StateViolations;
            if (Result) { ++Result->StateViolations; }
            break;

        case ETactusProcedureEventType::StepInvalidated:
            ++Summary.Invalidations;
            if (Result)
            {
                ++Result->Invalidations;
                Result->bCompleted = false;
            }
            break;

        default:
            break;
        }
    }

    for (const FTactusStepResult& Result : Summary.Steps)
    {
        Summary.StepsCompleted += Result.bCompleted ? 1 : 0;
    }

    const float Penalty =
          Summary.OrderErrors     * Procedure->OrderErrorPenalty
        + Summary.StateViolations * Procedure->StateViolationPenalty
        + Summary.Invalidations   * Procedure->InvalidationPenalty;
    Summary.Score = FMath::Max(0.f, Procedure->StartingScore - Penalty);

    return Summary;
}

bool UTactusSessionLibrary::ExportToJson(const ATactusProcedureRunner* Runner, FString& OutPath)
{
    OutPath.Reset();
    if (!Runner || !Runner->Procedure)
    {
        return false;
    }

    const FTactusSessionSummary Summary = BuildSummary(Runner);

    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetStringField(TEXT("procedure"), Summary.ProcedureName.ToString());
    Root->SetStringField(TEXT("startedAtUtc"), Summary.StartedAtUtc.ToIso8601());
    Root->SetNumberField(TEXT("totalTimeSeconds"), Summary.TotalTime);
    Root->SetBoolField(TEXT("completed"), Summary.bCompleted);
    Root->SetNumberField(TEXT("stepsCompleted"), Summary.StepsCompleted);
    Root->SetNumberField(TEXT("totalSteps"), Summary.TotalSteps);
    Root->SetNumberField(TEXT("orderErrors"), Summary.OrderErrors);
    Root->SetNumberField(TEXT("stateViolations"), Summary.StateViolations);
    Root->SetNumberField(TEXT("invalidations"), Summary.Invalidations);
    Root->SetNumberField(TEXT("score"), Summary.Score);

    TArray<TSharedPtr<FJsonValue>> Steps;
    for (const FTactusStepResult& Result : Summary.Steps)
    {
        TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
        Obj->SetStringField(TEXT("id"), Result.StepId.ToString());
        Obj->SetStringField(TEXT("title"), Result.Title.ToString());
        Obj->SetBoolField(TEXT("completed"), Result.bCompleted);
        Obj->SetNumberField(TEXT("completedAtSeconds"), Result.CompletedAt);
        Obj->SetNumberField(TEXT("durationSeconds"), Result.Duration);
        Obj->SetNumberField(TEXT("orderErrors"), Result.OrderErrors);
        Obj->SetNumberField(TEXT("stateViolations"), Result.StateViolations);
        Obj->SetNumberField(TEXT("invalidations"), Result.Invalidations);
        Steps.Add(MakeShared<FJsonValueObject>(Obj));
    }
    Root->SetArrayField(TEXT("steps"), Steps);

    // The raw record as well, so anything the summary does not capture can
    // still be worked out later.
    TArray<TSharedPtr<FJsonValue>> Events;
    for (const FTactusProcedureEvent& Event : Runner->GetEvents())
    {
        TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
        Obj->SetStringField(TEXT("type"),
            StaticEnum<ETactusProcedureEventType>()->GetNameStringByValue(static_cast<int64>(Event.Type)));
        Obj->SetStringField(TEXT("step"), Event.StepId.IsNone() ? FString() : Event.StepId.ToString());
        Obj->SetNumberField(TEXT("timeSeconds"), Event.Time);
        Obj->SetStringField(TEXT("detail"), Event.Detail);
        Events.Add(MakeShared<FJsonValueObject>(Obj));
    }
    Root->SetArrayField(TEXT("events"), Events);

    FString Json;
    const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Json);
    if (!FJsonSerializer::Serialize(Root, Writer))
    {
        return false;
    }

    // Procedure names can contain spaces and punctuation; keep the file name safe.
    FString SafeName = Summary.ProcedureName.ToString();
    if (SafeName.IsEmpty())
    {
        SafeName = Runner->Procedure->GetName();
    }
    SafeName = FPaths::MakeValidFileName(SafeName.Replace(TEXT(" "), TEXT("_")));

    const FString FileName = FString::Printf(TEXT("%s_%s.json"),
        *SafeName, *FDateTime::UtcNow().ToString(TEXT("%Y%m%d_%H%M%S")));
    const FString Path = FPaths::ConvertRelativePathToFull(
        FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("TactusSessions"), FileName));

    if (!FFileHelper::SaveStringToFile(Json, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogTactus, Warning, TEXT("could not write session file %s"), *Path);
        return false;
    }

    OutPath = Path;
    UE_LOG(LogTactus, Log, TEXT("session exported to %s"), *Path);
    return true;
}
