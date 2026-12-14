#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TactusStateComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTactusStateChanged, FName, State, bool, bAdded);

// What an item currently is: Dirty, Clean, Inspected. Add it to anything the
// procedure needs to track, such as an instrument.
//
// Kept separate from actor tags on purpose. Actor tags say what an object IS
// and sockets match on them. State says what has HAPPENED to it, and changes at
// runtime. Mixing the two in one array is how a cube ended up matching the
// wrong socket on Nov 5.
UCLASS(ClassGroup = (Tactus), meta = (BlueprintSpawnableComponent))
class TACTUS_API UTactusStateComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UTactusStateComponent();

    // States the item starts with, e.g. "Dirty" for an instrument coming in.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|State")
    TArray<FName> InitialStates;

    UFUNCTION(BlueprintPure, Category = "Tactus|State")
    bool HasState(FName State) const { return States.Contains(State); }

    UFUNCTION(BlueprintCallable, Category = "Tactus|State")
    void AddState(FName State);

    UFUNCTION(BlueprintCallable, Category = "Tactus|State")
    void RemoveState(FName State);

    UFUNCTION(BlueprintPure, Category = "Tactus|State")
    TArray<FName> GetStates() const { return States.Array(); }

    UPROPERTY(BlueprintAssignable, Category = "Tactus|State")
    FTactusStateChanged OnStateChanged;

    // Convenience for code holding an AActor*. False if it has no state component.
    static bool ActorHasState(const AActor* Actor, FName State);

protected:
    virtual void BeginPlay() override;

    TSet<FName> States;
};
