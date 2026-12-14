#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "TactusInteractable.generated.h"

class UTactusInteractorComponent;

UINTERFACE(MinimalAPI, BlueprintType)

class UTactusInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * 
 */
class TACTUS_API ITactusInteractable
{
	GENERATED_BODY()

	// Add interface functions to this class. This is the class that will be inherited to implement this interface.
public:
	// Called to determine if the interactor can interact with this interactable. This is called before the interaction is started.
	// Called every frame during candidate selection
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
	bool CanInteract(UTactusInteractorComponent* Interactor);

	// Hover is per interactor (hand).
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
	void OnHoverBegin(UTactusInteractorComponent* Interactor);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
	void OnHoverEnd(UTactusInteractorComponent* Interactor);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
	FText GetInteractableName();
};
