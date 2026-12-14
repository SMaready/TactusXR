#include "TactusDashboardWidget.h"

#include "TactusProcedure.h"
#include "TactusProcedureRunner.h"
#include "TactusSessionRecord.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"

#define LOCTEXT_NAMESPACE "TactusDashboard"

namespace
{
    void SetTextIfBound(UTextBlock* Block, const FText& Text)
    {
        if (Block)
        {
            Block->SetText(Text);
        }
    }

    FText FormatTime(float Seconds)
    {
        const int32 Total = FMath::Max(0, FMath::FloorToInt(Seconds));
        return FText::FromString(FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60));
    }
}

void UTactusDashboardWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if (!PendingControls.IsEmpty())
    {
        SetTextIfBound(ControlsText, PendingControls);
    }

    // No diagram yet means no empty box on the panel.
    if (ControlsImage && !ControlsImage->GetBrush().GetResourceObject())
    {
        ControlsImage->SetVisibility(ESlateVisibility::Collapsed);
    }

    Refresh();
}

void UTactusDashboardWidget::NativeDestruct()
{
    Unbind();
    Super::NativeDestruct();
}

void UTactusDashboardWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    // The clock is the only thing that changes without an event.
    if (Runner && !Runner->IsProcedureComplete())
    {
        SetTextIfBound(TimeText, FormatTime(Runner->GetElapsedTime()));
    }
}

void UTactusDashboardWidget::SetRunner(ATactusProcedureRunner* InRunner)
{
    Unbind();
    Runner = InRunner;
    ErrorCount = 0;
    LastFeedback = FText::GetEmpty();

    if (Runner)
    {
        Runner->OnEventRecorded.AddUniqueDynamic(this, &UTactusDashboardWidget::HandleEvent);
        Runner->OnStepStatusChanged.AddUniqueDynamic(this, &UTactusDashboardWidget::HandleStepStatusChanged);

        // Catch up on anything that happened before the dashboard existed.
        for (const FTactusProcedureEvent& Event : Runner->GetEvents())
        {
            HandleEvent(Event);
        }
    }

    Refresh();
}

void UTactusDashboardWidget::SetControlsText(const FText& InText)
{
    PendingControls = InText;
    SetTextIfBound(ControlsText, InText);
}

void UTactusDashboardWidget::Unbind()
{
    if (IsValid(Runner))
    {
        Runner->OnEventRecorded.RemoveDynamic(this, &UTactusDashboardWidget::HandleEvent);
        Runner->OnStepStatusChanged.RemoveDynamic(this, &UTactusDashboardWidget::HandleStepStatusChanged);
    }
}

void UTactusDashboardWidget::HandleEvent(const FTactusProcedureEvent& Event)
{
    // Feedback is written for the trainee, not the log: the step's title, not its Id.
    FText StepTitle = FText::FromName(Event.StepId);
    if (Runner && Runner->Procedure)
    {
        for (const FTactusStep& Step : Runner->Procedure->Steps)
        {
            if (Step.Id == Event.StepId)
            {
                StepTitle = Step.Title;
                break;
            }
        }
    }

    switch (Event.Type)
    {
    case ETactusProcedureEventType::OrderError:
        ++ErrorCount;
        LastFeedback = FText::Format(LOCTEXT("OrderError", "Out of order: \"{0}\" is not next."), StepTitle);
        break;

    case ETactusProcedureEventType::StateViolation:
        ++ErrorCount;
        LastFeedback = Event.StepId.IsNone()
            ? LOCTEXT("ZoneViolation", "That item was just contaminated.")
            : FText::Format(LOCTEXT("StateViolation", "Not ready for \"{0}\" yet."), StepTitle);
        break;

    case ETactusProcedureEventType::StepInvalidated:
        ++ErrorCount;
        LastFeedback = FText::Format(LOCTEXT("Invalidated", "\"{0}\" has to be redone."), StepTitle);
        break;

    case ETactusProcedureEventType::StepCompleted:
        LastFeedback = FText::GetEmpty();
        break;

    case ETactusProcedureEventType::ProcedureCompleted:
        LastFeedback = LOCTEXT("Complete", "Procedure complete.");
        break;
    }

    Refresh();
}

void UTactusDashboardWidget::HandleStepStatusChanged(FName StepId, ETactusStepStatus NewStatus)
{
    Refresh();
}

void UTactusDashboardWidget::Refresh()
{
    if (!Runner || !Runner->Procedure)
    {
        SetTextIfBound(StepTitleText, LOCTEXT("NoRunner", "No procedure running"));
        return;
    }

    const UTactusProcedure* Procedure = Runner->Procedure;
    const int32 Total = Procedure->Steps.Num();

    SetTextIfBound(ProcedureNameText, Procedure->DisplayName);
    SetTextIfBound(FeedbackText, LastFeedback);
    SetTextIfBound(ErrorCountText, FText::Format(LOCTEXT("Errors", "Errors: {0}"), ErrorCount));

    if (Runner->IsProcedureComplete())
    {
        const FTactusSessionSummary Summary = UTactusSessionLibrary::BuildSummary(Runner);

        SetTextIfBound(StepNumberText, FText::Format(LOCTEXT("AllDone", "{0} of {0} steps"), Total));
        SetTextIfBound(StepTitleText, LOCTEXT("DoneTitle", "Finished"));
        SetTextIfBound(InstructionText, FText::GetEmpty());
        SetTextIfBound(TimeText, FormatTime(Summary.TotalTime));

        const FString Path = Runner->GetLastExportPath();
        SetTextIfBound(ResultText, FText::Format(
            LOCTEXT("Result", "Score: {0} / {1}\nSaved to: {2}"),
            FText::AsNumber(FMath::RoundToInt(Summary.Score)),
            FText::AsNumber(FMath::RoundToInt(Procedure->StartingScore)),
            Path.IsEmpty() ? LOCTEXT("NotSaved", "(not saved)") : FText::FromString(Path)));
    }
    else
    {
        const int32 Index = Runner->GetCurrentStepIndex();
        if (Procedure->Steps.IsValidIndex(Index))
        {
            const FTactusStep& Step = Procedure->Steps[Index];
            SetTextIfBound(StepNumberText, FText::Format(LOCTEXT("StepN", "Step {0} of {1}"), Index + 1, Total));
            SetTextIfBound(StepTitleText, Step.Title);
            SetTextIfBound(InstructionText, Step.Instruction);
        }
        SetTextIfBound(ResultText, FText::GetEmpty());
    }

    OnDashboardRefreshed();
}

#undef LOCTEXT_NAMESPACE
