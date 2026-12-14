#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "TactusSocketComponent.generated.h"

class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTactusSocketChanged,
    UTactusSocketComponent*, Socket, AActor*, Actor);

// A place a specific thing goes. Attach it to a tray, a rack, a shelf, a
// workbench, or the player's own body. A socket is a position rather than a kind
// of object, which is why this is a component and not a class.
//
// Sockets do not tick. The interactor looks for a socket when it lets go, so the
// cost is one query per release instead of one per socket per frame.
UCLASS(ClassGroup = (Tactus), meta = (BlueprintSpawnableComponent))
class TACTUS_API UTactusSocketComponent : public USceneComponent
{
    GENERATED_BODY()

public:
    UTactusSocketComponent();

    // What fits here, matched against the candidate's actor tags. NAME_None
    // accepts anything, which is what a staging table or a parts bin wants.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Socket")
    FName AcceptedTag = NAME_None;

    // How close a released object has to be, in centimetres.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Socket")
    float SnapRadius = 15.f;

    // Snap orientation as well as position. True for a tray slot where the
    // instrument has to lie a particular way, false for a bin.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Socket")
    bool bSnapRotation = true;

    // Name of a Box Collision component on the owner that marks the catch area,
    // such as a tray's whole surface. If the owner has one, releasing anywhere
    // inside it counts as in range and SnapRadius is ignored. Every socket on the
    // owner shares the same box. NAME_None turns the lookup off.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tactus|Socket")
    FName CatchVolumeTag = TEXT("TactusCatch");

    // In range: inside the owner's catch volume if it has one, otherwise within
    // SnapRadius of this socket.
    UFUNCTION(BlueprintPure, Category = "Tactus|Socket")
    bool IsInRange(const FVector& WorldLocation) const;

    /** Could this actor go in here right now? */
    UFUNCTION(BlueprintPure, Category = "Tactus|Socket")
    bool CanAccept(AActor* Candidate) const;

    /** Put the actor in. False if it does not fit or the socket is already full. */
    UFUNCTION(BlueprintCallable, Category = "Tactus|Socket")
    bool TryAccept(AActor* Candidate);

    /** Let go of whatever is in here. */
    UFUNCTION(BlueprintCallable, Category = "Tactus|Socket")
    void ReleaseOccupant();

    UFUNCTION(BlueprintPure, Category = "Tactus|Socket")
    bool IsOccupied() const { return CurrentOccupant != nullptr; }

    UFUNCTION(BlueprintPure, Category = "Tactus|Socket")
    AActor* GetOccupant() const { return CurrentOccupant; }

    UPROPERTY(BlueprintAssignable, Category = "Tactus|Socket")
    FTactusSocketChanged OnSocketFilled;

    UPROPERTY(BlueprintAssignable, Category = "Tactus|Socket")
    FTactusSocketChanged OnSocketEmptied;

protected:
    virtual void BeginPlay() override;

    // Found once at BeginPlay. Null means this socket uses SnapRadius.
    UPROPERTY(Transient)
    TObjectPtr<UBoxComponent> CatchVolume = nullptr;

    // Authoritative. The socket owns what is in it, the same way the interactor
    // owns what it is holding.
    UPROPERTY(Transient)
    TObjectPtr<AActor> CurrentOccupant = nullptr;
};
