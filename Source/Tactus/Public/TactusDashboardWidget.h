#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "TactusProcedureRunner.h"   // event and status types used in UFUNCTION signatures
#include "TactusDashboardWidget.generated.h"

class UTextBlock;
class UImage;

// The logic half of the procedure dashboard. The look is a Widget Blueprint
// made from this class: add Text Blocks with the names below and this class
// fills them in. Every one is optional, so a layout can leave any of them out.
//
// No Blueprint graph is needed. That keeps the layout a pure design task, the
// same split as C++ mechanism / Blueprint configuration elsewhere.
UCLASS(Abstract, Blueprintable)
class TACTUS_API UTactusDashboardWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category = "Tactus|Dashboard")
    void SetRunner(ATactusProcedureRunner* InRunner);

    UFUNCTION(BlueprintCallable, Category = "Tactus|Dashboard")
    void SetControlsText(const FText& InText);

    UFUNCTION(BlueprintPure, Category = "Tactus|Dashboard")
    ATactusProcedureRunner* GetRunner() const { return Runner; }

    // Called after the dashboard refreshes, for any extra Blueprint styling.
    UFUNCTION(BlueprintImplementableEvent, Category = "Tactus|Dashboard")
    void OnDashboardRefreshed();

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

    // Name your Text Blocks exactly like these in the Widget Blueprint.
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ProcedureNameText;   // "Sterile Processing"

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> StepNumberText;      // "Step 2 of 5"

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> StepTitleText;       // "Load the washer"

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> InstructionText;     // the step's Instruction

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> FeedbackText;        // most recent mistake, or "Complete"

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ErrorCountText;      // "Errors: 2"

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> TimeText;            // "01:23"

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ResultText;          // score and export path, at the end

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> ControlsText;        // set from the dashboard actor

    // For the controller diagram later. Hidden until a brush is set on it.
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> ControlsImage;

private:
    UFUNCTION()
    void HandleEvent(const FTactusProcedureEvent& Event);

    UFUNCTION()
    void HandleStepStatusChanged(FName StepId, ETactusStepStatus NewStatus);

    void Refresh();
    void Unbind();

    UPROPERTY(Transient)
    TObjectPtr<ATactusProcedureRunner> Runner = nullptr;

    FText PendingControls;
    FText LastFeedback;
    int32 ErrorCount = 0;
};
