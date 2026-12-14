#include "TactusDashboardActor.h"
#include "TactusLog.h"

#include "TactusDashboardWidget.h"
#include "TactusProcedureRunner.h"
#include "Components/WidgetComponent.h"
#include "Kismet/GameplayStatics.h"

#define LOCTEXT_NAMESPACE "TactusDashboard"

ATactusDashboardActor::ATactusDashboardActor()
{
    PrimaryActorTick.bCanEverTick = false;

    Panel = CreateDefaultSubobject<UWidgetComponent>(TEXT("Panel"));
    RootComponent = Panel;

    // 1000 x 600 widget pixels at 0.1 scale is a 100 x 60 cm panel, readable
    // from about arm's length to two metres.
    Panel->SetWidgetSpace(EWidgetSpace::World);
    Panel->SetDrawSize(FVector2D(1000.f, 600.f));
    Panel->SetRelativeScale3D(FVector(0.1f));
    Panel->SetTwoSided(true);

    // A panel the hands can reach must never be grabbed, hovered or block a hand.
    Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Panel->SetGenerateOverlapEvents(false);

    Controls = LOCTEXT("DefaultControls",
        "Grip: grab / release\nTrigger: use a held tool\nLeft stick: move\nRight stick: turn");
}

void ATactusDashboardActor::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    // So the panel shows the chosen layout in the editor, not just at play.
    if (WidgetClass)
    {
        Panel->SetWidgetClass(WidgetClass);
    }
}

void ATactusDashboardActor::BeginPlay()
{
    Super::BeginPlay();

    if (!Runner)
    {
        Runner = Cast<ATactusProcedureRunner>(
            UGameplayStatics::GetActorOfClass(this, ATactusProcedureRunner::StaticClass()));
    }

    UTactusDashboardWidget* Widget = Cast<UTactusDashboardWidget>(Panel->GetUserWidgetObject());
    if (!Widget)
    {
        UE_LOG(LogTactus, Warning,
            TEXT("dashboard %s has no widget. Set Widget Class to a child of TactusDashboardWidget."),
            *GetName());
        return;
    }

    Widget->SetControlsText(Controls);
    Widget->SetRunner(Runner);

    if (!Runner)
    {
        UE_LOG(LogTactus, Warning, TEXT("dashboard %s found no procedure runner"), *GetName());
    }
}

#undef LOCTEXT_NAMESPACE
