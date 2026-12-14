#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "TactusGrabbable.generated.h"

class UTactusInteractorComponent;

UINTERFACE(MinimalAPI, BlueprintType)
class UTactusGrabbable : public UInterface
{
	GENERATED_BODY()
};

/**
 * 
 */
class TACTUS_API ITactusGrabbable
{
	GENERATED_BODY()

	// Add interface functions to this class. This is the class that will be inherited to implement this interface.
public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
	void OnGrabbed(UTactusInteractorComponent* Interactor);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
	void OnReleased(UTactusInteractorComponent* Interactor);

	// Back pointer for the handoff case. Written only by the interactor.
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
	UTactusInteractorComponent* GetHoldingInteractor();
};
