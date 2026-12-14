#include "TactusProcedureRunner.h"
#include "TactusLog.h"

#include "TactusProcedure.h"
#include "TactusSocketComponent.h"
#include "TactusConstrainedActor.h"
#include "TactusStateComponent.h"
#include "TactusSessionRecord.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

ATactusProcedureRunner::ATactusProcedureRunner()
{
    // Event driven. Nothing to do per frame.
    PrimaryActorTick.bCanEverTick = false;

    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATactusProcedureRunner::BeginPlay()
{
    Super::BeginPlay();

    if (bStartOnBeginPlay)
    {
        StartProcedure();
    }
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void ATactusProcedureRunner::StartProcedure()
{
    if (!Procedure)
    {
        UE_LOG(LogTactus, Warning, TEXT("runner %s has no procedure assigned"), *GetName());
        return;
    }

    const int32 Num = Procedure->Steps.Num();
    Status.Init(ETactusStepStatus::Locked, Num);
    LastConditionMet.Init(false, Num);
    ManualDone.Init(false, Num);
    Events.Reset();
    TagCache.Reset();
    LastExportPath.Reset();

    StartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
    bProcedureComplete = false;
    bRunning = true;

    BindToWorld();

    // Steps with no requirements are available from the start.
    for (int32 i = 0; i < Num; ++i)
    {
        if (Procedure->Steps[i].Requires.IsEmpty())
        {
            SetStatus(i, ETactusStepStatus::Available);
        }
    }

    // Record what is already true WITHOUT treating it as an order error. A
    // drawer that starts open is the level's doing, not the trainee's.
    for (int32 i = 0; i < Num; ++i)
    {
        LastConditionMet[i] = IsConditionMet(i);
    }

    UE_LOG(LogTactus, Log, TEXT("procedure '%s' started, %d steps"),
        *Procedure->DisplayName.ToString(), Num);

    Evaluate();
}

bool ATactusProcedureRunner::CompleteStep(FName StepId)
{
    const int32 Index = FindStepIndex(StepId);
    if (Index == INDEX_NONE || !bRunning)
    {
        return false;
    }

    if (Status[Index] == ETactusStepStatus::Locked)
    {
        // Strict: out of order never counts.
        RecordEvent(ETactusProcedureEventType::OrderError, StepId,
            TEXT("Attempted before its required steps were complete"));
        return false;
    }

    ManualDone[Index] = true;
    Evaluate();
    return Status[Index] == ETactusStepStatus::Complete;
}

ETactusStepStatus ATactusProcedureRunner::GetStepStatus(FName StepId) const
{
    const int32 Index = FindStepIndex(StepId);
    return Status.IsValidIndex(Index) ? Status[Index] : ETactusStepStatus::Locked;
}

int32 ATactusProcedureRunner::GetCurrentStepIndex() const
{
    for (int32 i = 0; i < Status.Num(); ++i)
    {
        if (Status[i] != ETactusStepStatus::Complete)
        {
            return i;
        }
    }
    return INDEX_NONE;
}

float ATactusProcedureRunner::GetElapsedTime() const
{
    if (bProcedureComplete)
    {
        return CompletedElapsed;
    }
    return (bRunning && GetWorld()) ? GetWorld()->GetTimeSeconds() - StartTime : 0.f;
}

// ---------------------------------------------------------------------------
// World events
// ---------------------------------------------------------------------------

void ATactusProcedureRunner::BindToWorld()
{
    // Every tag any step or zone rule mentions.
    TSet<FName> WatchedTags;
    for (const FTactusStep& Step : Procedure->Steps)
    {
        WatchedTags.Add(Step.TargetTag);
        WatchedTags.Add(Step.EffectTag);
    }
    for (const FTactusZoneRule& Rule : Procedure->ZoneRules)
    {
        WatchedTags.Add(Rule.ZoneTag);
    }
    WatchedTags.Remove(NAME_None);

    for (const FName Tag : WatchedTags)
    {
        const TArray<AActor*>& Actors = ActorsWithTag(Tag);
        if (Actors.IsEmpty())
        {
            UE_LOG(LogTactus, Warning, TEXT("no actor in the level has tag '%s'"), *Tag.ToString());
        }

        for (AActor* Actor : Actors)
        {
            TArray<UTactusSocketComponent*> Sockets;
            Actor->GetComponents<UTactusSocketComponent>(Sockets);
            for (UTactusSocketComponent* Socket : Sockets)
            {
                Socket->OnSocketFilled.AddUniqueDynamic(this, &ATactusProcedureRunner::HandleSocketFilled);
                Socket->OnSocketEmptied.AddUniqueDynamic(this, &ATactusProcedureRunner::HandleSocketEmptied);
            }

            if (ATactusConstrainedActor* Constrained = Cast<ATactusConstrainedActor>(Actor))
            {
                Constrained->OnValueChanged.AddUniqueDynamic(this, &ATactusProcedureRunner::HandleValueChanged);
            }
        }
    }
}

void ATactusProcedureRunner::HandleSocketFilled(UTactusSocketComponent* Socket, AActor* Actor)
{
    if (!bRunning || !Socket || !IsValid(Actor))
    {
        return;
    }

    AActor* SocketOwner = Socket->GetOwner();

    // Zone rules: where an item is put can change what state it is in.
    UTactusStateComponent* State = Actor->FindComponentByClass<UTactusStateComponent>();
    for (const FTactusZoneRule& Rule : Procedure->ZoneRules)
    {
        if (!SocketOwner || !SocketOwner->ActorHasTag(Rule.ZoneTag))
        {
            continue;
        }
        if (!Rule.IfItemHasState.IsNone()
            && !UTactusStateComponent::ActorHasState(Actor, Rule.IfItemHasState))
        {
            continue;
        }

        if (State)
        {
            State->RemoveState(Rule.RemoveState);
            State->AddState(Rule.AddState);
        }

        if (Rule.bIsViolation)
        {
            RecordEvent(ETactusProcedureEventType::StateViolation, NAME_None,
                FString::Printf(TEXT("%s placed in %s (zone rule '%s')"),
                    *Actor->GetName(), *SocketOwner->GetName(), *Rule.ZoneTag.ToString()));
        }
    }

    // Required state: an item without it put where a step needs it, e.g. a dirty
    // instrument on the clean assembly tray.
    for (const FTactusStep& Step : Procedure->Steps)
    {
        if (Step.Condition == ETactusCondition::SocketFilled
            && !Step.RequiredItemState.IsNone()
            && SocketOwner && SocketOwner->ActorHasTag(Step.TargetTag)
            && !UTactusStateComponent::ActorHasState(Actor, Step.RequiredItemState))
        {
            RecordEvent(ETactusProcedureEventType::StateViolation, Step.Id,
                FString::Printf(TEXT("%s placed in %s without state '%s'"),
                    *Actor->GetName(), *SocketOwner->GetName(), *Step.RequiredItemState.ToString()));
        }
    }

    Evaluate();
}

void ATactusProcedureRunner::HandleSocketEmptied(UTactusSocketComponent* Socket, AActor* Actor)
{
    if (bRunning)
    {
        Evaluate();
    }
}

void ATactusProcedureRunner::HandleValueChanged(float NewValue)
{
    if (bRunning)
    {
        Evaluate();
    }
}

// ---------------------------------------------------------------------------
// Evaluation
// ---------------------------------------------------------------------------

void ATactusProcedureRunner::Evaluate()
{
    // Applying a step's effects can change the world, and a handler could call
    // back in. One pass at a time.
    if (bEvaluating || !Procedure)
    {
        return;
    }
    TGuardValue<bool> Guard(bEvaluating, true);

    const int32 Num = Procedure->Steps.Num();

    // Completing one step can unlock the next, whose condition may already be
    // true. Loop until nothing changes. Bounded, since each pass that changes
    // something completes, unlocks or reopens at least one step.
    bool bChanged = true;
    for (int32 Pass = 0; bChanged && Pass <= Num * 2; ++Pass)
    {
        bChanged = false;

        for (int32 i = 0; i < Num; ++i)
        {
            const FTactusStep& Step = Procedure->Steps[i];
            const bool bMet = IsConditionMet(i);

            switch (Status[i])
            {
            case ETactusStepStatus::Locked:
                // Strict: doing a locked step is an error and does not count.
                // Recorded on the rising edge only, so holding a dial past its
                // threshold logs one error, not one per frame.
                if (bMet && !LastConditionMet[i])
                {
                    RecordEvent(ETactusProcedureEventType::OrderError, Step.Id,
                        TEXT("Done before its required steps were complete"));
                }
                if (AreRequirementsComplete(Step))
                {
                    SetStatus(i, ETactusStepStatus::Available);
                    bChanged = true;
                }
                break;

            case ETactusStepStatus::Available:
                if (!AreRequirementsComplete(Step))
                {
                    // A step it depended on was reopened.
                    SetStatus(i, ETactusStepStatus::Locked);
                    bChanged = true;
                }
                else if (bMet)
                {
                    CompleteStepInternal(i);
                    bChanged = true;
                }
                break;

            case ETactusStepStatus::Complete:
                // Only steps that depend on item state are re-checked. Plain
                // ordering steps stay done, because later steps legitimately
                // undo their conditions (the washer door opens again to unload).
                if (!Step.RequiredItemState.IsNone() && !bMet)
                {
                    SetStatus(i, ETactusStepStatus::Available);
                    RecordEvent(ETactusProcedureEventType::StepInvalidated, Step.Id,
                        TEXT("Its condition is no longer true"));
                    bProcedureComplete = false;
                    bChanged = true;
                }
                break;
            }

            LastConditionMet[i] = bMet;
        }
    }

    if (!bProcedureComplete && GetCurrentStepIndex() == INDEX_NONE && Num > 0)
    {
        CompletedElapsed = GetElapsedTime();
        bProcedureComplete = true;
        // Export before announcing completion, so anything listening for the
        // event (the dashboard) can already show where the file went.
        if (bExportOnComplete)
        {
            UTactusSessionLibrary::ExportToJson(this, LastExportPath);
        }

        RecordEvent(ETactusProcedureEventType::ProcedureCompleted, NAME_None,
            FString::Printf(TEXT("Finished in %.1f s"), GetElapsedTime()));
    }
}

bool ATactusProcedureRunner::IsConditionMet(int32 StepIndex) const
{
    const FTactusStep& Step = Procedure->Steps[StepIndex];

    switch (Step.Condition)
    {
    case ETactusCondition::Manual:
        return ManualDone[StepIndex];

    case ETactusCondition::ValueAtLeast:
    case ETactusCondition::ValueAtMost:
        for (AActor* Actor : ActorsWithTag(Step.TargetTag))
        {
            if (const ATactusConstrainedActor* Constrained = Cast<ATactusConstrainedActor>(Actor))
            {
                const float Value = Constrained->GetValue();
                const bool bMet = Step.Condition == ETactusCondition::ValueAtLeast
                    ? Value >= Step.Threshold - KINDA_SMALL_NUMBER
                    : Value <= Step.Threshold + KINDA_SMALL_NUMBER;
                if (bMet)
                {
                    return true;
                }
            }
        }
        return false;

    case ETactusCondition::SocketFilled:
    {
        TArray<UTactusSocketComponent*> Sockets;
        GatherSockets(Step.TargetTag, Sockets);

        int32 Filled = 0;
        for (const UTactusSocketComponent* Socket : Sockets)
        {
            if (AActor* Occupant = Socket->GetOccupant())
            {
                // One dirty item spoils the whole set.
                if (!Step.RequiredItemState.IsNone()
                    && !UTactusStateComponent::ActorHasState(Occupant, Step.RequiredItemState))
                {
                    return false;
                }
                ++Filled;
            }
        }
        return Filled >= Step.RequiredCount;
    }
    }

    return false;
}

bool ATactusProcedureRunner::AreRequirementsComplete(const FTactusStep& Step) const
{
    for (const FName Required : Step.Requires)
    {
        const int32 Index = FindStepIndex(Required);
        if (Index == INDEX_NONE)
        {
            UE_LOG(LogTactus, Warning, TEXT("step '%s' requires unknown step '%s'"),
                *Step.Id.ToString(), *Required.ToString());
            return false;
        }
        if (Status[Index] != ETactusStepStatus::Complete)
        {
            return false;
        }
    }
    return true;
}

void ATactusProcedureRunner::SetStatus(int32 StepIndex, ETactusStepStatus NewStatus)
{
    if (Status[StepIndex] == NewStatus)
    {
        return;
    }

    Status[StepIndex] = NewStatus;
    OnStepStatusChanged.Broadcast(Procedure->Steps[StepIndex].Id, NewStatus);
}

void ATactusProcedureRunner::CompleteStepInternal(int32 StepIndex)
{
    const FTactusStep& Step = Procedure->Steps[StepIndex];

    SetStatus(StepIndex, ETactusStepStatus::Complete);
    RecordEvent(ETactusProcedureEventType::StepCompleted, Step.Id, Step.Title.ToString());
    ApplyEffects(Step);
}

void ATactusProcedureRunner::ApplyEffects(const FTactusStep& Step)
{
    if (Step.EffectTag.IsNone()
        || (Step.AddStateOnComplete.IsNone() && Step.RemoveStateOnComplete.IsNone()))
    {
        return;
    }

    // The tagged actors themselves, plus whatever sits in their sockets.
    TArray<AActor*> Targets = ActorsWithTag(Step.EffectTag);
    TArray<UTactusSocketComponent*> Sockets;
    GatherSockets(Step.EffectTag, Sockets);
    for (const UTactusSocketComponent* Socket : Sockets)
    {
        if (AActor* Occupant = Socket->GetOccupant())
        {
            Targets.AddUnique(Occupant);
        }
    }

    for (AActor* Target : Targets)
    {
        if (UTactusStateComponent* State = Target ? Target->FindComponentByClass<UTactusStateComponent>() : nullptr)
        {
            State->RemoveState(Step.RemoveStateOnComplete);
            State->AddState(Step.AddStateOnComplete);
        }
    }
}

void ATactusProcedureRunner::RecordEvent(ETactusProcedureEventType Type, FName StepId, const FString& Detail)
{
    FTactusProcedureEvent Event;
    Event.Type = Type;
    Event.StepId = StepId;
    Event.Time = GetElapsedTime();
    Event.Detail = Detail;
    Events.Add(Event);

    UE_LOG(LogTactus, Log, TEXT("[%.1fs] %s%s%s %s"),
        Event.Time,
        *StaticEnum<ETactusProcedureEventType>()->GetNameStringByValue(static_cast<int64>(Type)),
        StepId.IsNone() ? TEXT("") : TEXT(" "),
        StepId.IsNone() ? TEXT("") : *StepId.ToString(),
        *Detail);

    OnEventRecorded.Broadcast(Event);
}

// ---------------------------------------------------------------------------
// Lookups
// ---------------------------------------------------------------------------

int32 ATactusProcedureRunner::FindStepIndex(FName StepId) const
{
    if (!Procedure)
    {
        return INDEX_NONE;
    }
    return Procedure->Steps.IndexOfByPredicate(
        [StepId](const FTactusStep& Step) { return Step.Id == StepId; });
}

const TArray<AActor*>& ATactusProcedureRunner::ActorsWithTag(FName Tag) const
{
    if (const TArray<AActor*>* Found = TagCache.Find(Tag))
    {
        return *Found;
    }

    TArray<AActor*>& Actors = TagCache.Add(Tag);
    if (!Tag.IsNone() && GetWorld())
    {
        UGameplayStatics::GetAllActorsWithTag(GetWorld(), Tag, Actors);
    }
    return Actors;
}

void ATactusProcedureRunner::GatherSockets(FName Tag, TArray<UTactusSocketComponent*>& Out) const
{
    for (AActor* Actor : ActorsWithTag(Tag))
    {
        TArray<UTactusSocketComponent*> Sockets;
        Actor->GetComponents<UTactusSocketComponent>(Sockets);
        Out.Append(Sockets);
    }
}
