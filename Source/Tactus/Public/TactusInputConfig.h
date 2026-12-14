#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TactusInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

/**
 * Holds every input binding the toolkit needs, in one swappable asset.
 * Consumers override bindings by making a new config, never by editing code.
 */
UCLASS(BlueprintType)
class TACTUS_API UTactusInputConfig : public UDataAsset
{
    GENERATED_BODY()

public:
    /** The mapping context applied when the pawn is possessed. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input")
    TObjectPtr<UInputMappingContext> MappingContext;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input")
    int32 MappingPriority = 0;

    // --- Semantic actions. Note that NONE of these name a button. ---

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input|Hands")
    TObjectPtr<UInputAction> GrabLeft;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input|Hands")
    TObjectPtr<UInputAction> GrabRight;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input|Hands")
    TObjectPtr<UInputAction> ActivateLeft;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input|Hands")
    TObjectPtr<UInputAction> ActivateRight;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input|Locomotion")
    TObjectPtr<UInputAction> Move;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input|Locomotion")
    TObjectPtr<UInputAction> Turn;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Input|UI")
    TObjectPtr<UInputAction> Menu;
};