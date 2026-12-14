#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "TactusActivatable.generated.h"

class UTactusInteractorComponent;

UINTERFACE(MinimalAPI, BlueprintType)
class UTactusActivatable : public UInterface
{
    GENERATED_BODY()
};

class TACTUS_API ITactusActivatable
{
    GENERATED_BODY()

public:
    /** Trigger pressed on this object. A held flashlight switching on. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
    void OnActivated(UTactusInteractorComponent* Interactor);

    /** Trigger released. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Tactus|Interaction")
    void OnDeactivated(UTactusInteractorComponent* Interactor);
};