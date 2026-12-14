#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TactusDashboardActor.generated.h"

class UWidgetComponent;
class UTactusDashboardWidget;
class ATactusProcedureRunner;

// A procedure dashboard as a panel in the world, like a monitor on a wall.
// Place as many as you like; they all show the same runner.
//
// World space, not attached to the head: head-locked UI is a known comfort
// problem in VR, and a fixed panel is also where a real department would put
// its instructions.
UCLASS(Blueprintable, ClassGroup = (Tactus))
class TACTUS_API ATactusDashboardActor : public AActor
{
    GENERATED_BODY()

public:
    ATactusDashboardActor();

    // Which procedure to show. Leave empty to use the first runner in the level.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Dashboard")
    TObjectPtr<ATactusProcedureRunner> Runner;

    // The Widget Blueprint to display. Must be a child of TactusDashboardWidget.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Dashboard")
    TSubclassOf<UTactusDashboardWidget> WidgetClass;

    // Shown in the widget's ControlsText block.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tactus|Dashboard", meta = (MultiLine = true))
    FText Controls;

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tactus")
    TObjectPtr<UWidgetComponent> Panel;
};
