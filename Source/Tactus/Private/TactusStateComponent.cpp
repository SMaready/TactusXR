#include "TactusStateComponent.h"
#include "TactusLog.h"

#include "GameFramework/Actor.h"

UTactusStateComponent::UTactusStateComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UTactusStateComponent::BeginPlay()
{
    Super::BeginPlay();
    States.Append(InitialStates);
}

void UTactusStateComponent::AddState(FName State)
{
    if (State.IsNone() || States.Contains(State))
    {
        return;
    }

    States.Add(State);
    OnStateChanged.Broadcast(State, true);

    UE_LOG(LogTactus, Verbose, TEXT("%s gained state '%s'"),
        *GetNameSafe(GetOwner()), *State.ToString());
}

void UTactusStateComponent::RemoveState(FName State)
{
    if (States.Remove(State) == 0)
    {
        return;
    }

    OnStateChanged.Broadcast(State, false);

    UE_LOG(LogTactus, Verbose, TEXT("%s lost state '%s'"),
        *GetNameSafe(GetOwner()), *State.ToString());
}

bool UTactusStateComponent::ActorHasState(const AActor* Actor, FName State)
{
    if (!IsValid(Actor))
    {
        return false;
    }

    const UTactusStateComponent* Comp = Actor->FindComponentByClass<UTactusStateComponent>();
    return Comp && Comp->HasState(State);
}
