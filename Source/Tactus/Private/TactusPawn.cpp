#include "TactusPawn.h"
#include "TactusLog.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "Components/TextRenderComponent.h"
#include "MotionControllerComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "TactusInputConfig.h"
#include "TactusInteractorComponent.h"
#include "XRDeviceVisualizationComponent.h"
#include "GameFramework/PlayerController.h"

ATactusPawn::ATactusPawn()
{
    PrimaryActorTick.bCanEverTick = true;

    // The capsule is the root because UFloatingPawnMovement moves the root, and
    // collision only blocks movement when the moved component is the collision
    // shape itself. A capsule hanging off the side as a child stops nothing.
    CollisionCapsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CollisionCapsule"));
    SetRootComponent(CollisionCapsule);
    CollisionCapsule->InitCapsuleSize(34.f, 88.f);
    CollisionCapsule->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    CollisionCapsule->SetCollisionObjectType(ECC_Pawn);
    CollisionCapsule->SetCollisionResponseToAllChannels(ECR_Block);
    CollisionCapsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

    // Tracking is floor-relative (see BeginPlay), so the origin has to sit at the
    // capsule's feet rather than its centre, or you stand 88cm in the air.
    TrackingOrigin = CreateDefaultSubobject<USceneComponent>(TEXT("TrackingOrigin"));
    TrackingOrigin->SetupAttachment(CollisionCapsule);
    TrackingOrigin->SetRelativeLocation(FVector(0.f, 0.f, -88.f));

    MovementComponent = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("MovementComponent"));
    MovementComponent->UpdatedComponent = CollisionCapsule;
    MovementComponent->Acceleration = 2000.f;
    MovementComponent->Deceleration = 2000.f;

    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(TrackingOrigin);

    LeftController = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("LeftController"));
    LeftController->SetupAttachment(TrackingOrigin);
    LeftController->SetTrackingMotionSource(FName("Left"));

    RightController = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("RightController"));
    RightController->SetupAttachment(TrackingOrigin);
    RightController->SetTrackingMotionSource(FName("Right"));

    LeftInteractor = CreateDefaultSubobject<UTactusInteractorComponent>(TEXT("LeftInteractor"));
    LeftInteractor->SetupAttachment(LeftController);
    LeftInteractor->Hand = ETactusHand::Left;

    RightInteractor = CreateDefaultSubobject<UTactusInteractorComponent>(TEXT("RightInteractor"));
    RightInteractor->SetupAttachment(RightController);
    RightInteractor->Hand = ETactusHand::Right;

    LeftControllerMesh = CreateDefaultSubobject<UXRDeviceVisualizationComponent>(TEXT("LeftControllerMesh"));
    LeftControllerMesh->SetupAttachment(LeftController);
    LeftControllerMesh->MotionSource = FName("Left");

    RightControllerMesh = CreateDefaultSubobject<UXRDeviceVisualizationComponent>(TEXT("RightControllerMesh"));
    RightControllerMesh->SetupAttachment(RightController);
    RightControllerMesh->MotionSource = FName("Right");

    // Wrist-mounted debug text. Screen-space debug output doesn't reliably
    // show up in a headset, so we put it in the world instead.
    DebugText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("DebugText"));
    DebugText->SetupAttachment(LeftController);
    DebugText->SetRelativeLocation(FVector(6.f, 0.f, 4.f));
    DebugText->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
    DebugText->SetWorldSize(1.4f);
    DebugText->SetHorizontalAlignment(EHTA_Center);
    DebugText->SetTextRenderColor(FColor::Green);

    // The HMD drives rotation, not the controller.
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;
}

void ATactusPawn::BeginPlay()
{
    Super::BeginPlay();

    if (MovementComponent)
    {
        MovementComponent->MaxSpeed = MoveSpeed;
    }

    // Floor-relative tracking: (0,0,0) on the pawn == the player's real floor.
    // If "Stage" doesn't compile on your engine version, try EHMDTrackingOrigin::Floor.
    UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::Stage);

	// Enable the controller meshes. They are cosmetic, but they show where your hands are.
	// We activate them here instead of in the constructor because the visualization subsystem isn't ready until after BeginPlay.
    if (LeftControllerMesh) { LeftControllerMesh->SetIsVisualizationActive(true); }
    if (RightControllerMesh) { RightControllerMesh->SetIsVisualizationActive(true); }
}

void ATactusPawn::PossessedBy(AController* NewController)
{
    Super::PossessedBy(NewController);
    ApplyInputMappingContext();
}

void ATactusPawn::ApplyInputMappingContext()
{
    const APlayerController* PC = Cast<APlayerController>(GetController());
    if (!PC)
    {
        return;
    }

    UEnhancedInputLocalPlayerSubsystem* Subsystem =
        ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
    if (!Subsystem)
    {
        return;
    }

    if (InputConfig && InputConfig->MappingContext)
    {
        Subsystem->AddMappingContext(InputConfig->MappingContext, InputConfig->MappingPriority);
    }
    else
    {
        UE_LOG(LogTactus, Error,
            TEXT("ATactusPawn: no InputConfig / MappingContext assigned. Nothing will respond to input."));
    }
}

void ATactusPawn::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    UpdateCapsuleToHead();
    ApplyMovement();
    UpdateSnapTurn();

    if (!DebugText) { return; }

    DebugText->SetVisibility(bShowDebugReadout);
    if (!bShowDebugReadout) { return; }

    const FString HoverLeft = LeftInteractor ? LeftInteractor->GetHoveredName().ToString() : FString();
    const FString HoverRight = RightInteractor ? RightInteractor->GetHoveredName().ToString() : FString();

    const FString HeldLeft = LeftInteractor ? LeftInteractor->GetGrabbedName().ToString() : FString();
    const FString HeldRight = RightInteractor ? RightInteractor->GetGrabbedName().ToString() : FString();

    const FString ShowHoverLeft = HoverLeft.IsEmpty() ? TEXT("None") : HoverLeft;
    const FString ShowHoverRight = HoverRight.IsEmpty() ? TEXT("None") : HoverRight;
    const FString ShowHeldLeft = HeldLeft.IsEmpty() ? TEXT("None") : HeldLeft;
    const FString ShowHeldRight = HeldRight.IsEmpty() ? TEXT("None") : HeldRight;

    DebugText->SetText(FText::FromString(FString::Printf(
        TEXT("Grab  L:%d  R:%d\nAct   L:%d  R:%d\nMove  %.2f, %.2f\nTurn  %.2f\n")
        TEXT("HoverLeft  %s\nHoverRight %s\nHeldLeft   %s\nHeldRight  %s"),
        static_cast<int32>(bGrabLeft), static_cast<int32>(bGrabRight),
        static_cast<int32>(bActivateLeft), static_cast<int32>(bActivateRight),
        MoveAxis.X, MoveAxis.Y,
        TurnAxis.X,
        *ShowHoverLeft,
        *ShowHoverRight,
        *ShowHeldLeft,
        *ShowHeldRight
    )));
}

void ATactusPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    if (!EIC || !InputConfig) { return; }

    if (InputConfig->GrabLeft)
    {
        EIC->BindAction(InputConfig->GrabLeft, ETriggerEvent::Started, this, &ATactusPawn::OnGrabLeftStarted);
        EIC->BindAction(InputConfig->GrabLeft, ETriggerEvent::Completed, this, &ATactusPawn::OnGrabLeftCompleted);
    }
    if (InputConfig->GrabRight)
    {
        EIC->BindAction(InputConfig->GrabRight, ETriggerEvent::Started, this, &ATactusPawn::OnGrabRightStarted);
        EIC->BindAction(InputConfig->GrabRight, ETriggerEvent::Completed, this, &ATactusPawn::OnGrabRightCompleted);
    }
    if (InputConfig->ActivateLeft)
    {
        EIC->BindAction(InputConfig->ActivateLeft, ETriggerEvent::Started, this, &ATactusPawn::OnActivateLeftStarted);
        EIC->BindAction(InputConfig->ActivateLeft, ETriggerEvent::Completed, this, &ATactusPawn::OnActivateLeftCompleted);
    }
    if (InputConfig->ActivateRight)
    {
        EIC->BindAction(InputConfig->ActivateRight, ETriggerEvent::Started, this, &ATactusPawn::OnActivateRightStarted);
        EIC->BindAction(InputConfig->ActivateRight, ETriggerEvent::Completed, this, &ATactusPawn::OnActivateRightCompleted);
    }
    if (InputConfig->Move)
    {
        EIC->BindAction(InputConfig->Move, ETriggerEvent::Triggered, this, &ATactusPawn::OnMove);
        EIC->BindAction(InputConfig->Move, ETriggerEvent::Completed, this, &ATactusPawn::OnMove);
    }
    if (InputConfig->Turn)
    {
        EIC->BindAction(InputConfig->Turn, ETriggerEvent::Triggered, this, &ATactusPawn::OnTurn);
        EIC->BindAction(InputConfig->Turn, ETriggerEvent::Completed, this, &ATactusPawn::OnTurn);
    }
    if (InputConfig->Menu)
    {
        EIC->BindAction(InputConfig->Menu, ETriggerEvent::Started, this, &ATactusPawn::OnMenu);
    }
}

void ATactusPawn::PlayHaptic(bool bRightHand, float Intensity, float Duration)
{
    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        PC->PlayHapticEffect(nullptr, bRightHand ? EControllerHand::Right : EControllerHand::Left,
            Intensity, false);
        // Note: for a real effect asset, swap nullptr for a UHapticFeedbackEffect_Base.
        // Week 3 replaces this with a proper effect library.
    }
}

// --- Movement ---------------------------------------------------------------

void ATactusPawn::UpdateCapsuleToHead()
{
    if (!Camera || !TrackingOrigin)
    {
        return;
    }

    // Your headset moves the camera around inside the tracking space, so the
    // capsule has to chase it. Otherwise collision sits where you started and you
    // can lean your head straight through a wall.
    FVector Offset = Camera->GetComponentLocation() - GetActorLocation();
    Offset.Z = 0.f;

    if (Offset.IsNearlyZero())
    {
        return;
    }

    // Move the whole pawn to the head, then push the tracking origin back by the
    // same amount so the view does not visibly shift.
    AddActorWorldOffset(Offset);
    TrackingOrigin->AddWorldOffset(-Offset);

    // Known limitation, accepted for now: no sweep, so physically walking into
    // geometry is not blocked. Doing that properly means sweeping this move and
    // shifting the tracking origin by however much the capsule was actually
    // allowed to travel. Revisit in Block H with the comfort work.
}

void ATactusPawn::ApplyMovement()
{
    if (MoveAxis.IsNearlyZero() || !Camera)
    {
        return;
    }

    // Yaw only. Using the camera's full rotation would drive you into the floor
    // every time you looked down at the sink.
    const FRotator YawOnly(0.f, Camera->GetComponentRotation().Yaw, 0.f);

    AddMovementInput(YawOnly.RotateVector(FVector::ForwardVector), MoveAxis.Y);
    AddMovementInput(YawOnly.RotateVector(FVector::RightVector),   MoveAxis.X);
}

void ATactusPawn::UpdateSnapTurn()
{
    const float Magnitude = FMath::Abs(TurnAxis.X);

    if (bTurnReady && Magnitude > TurnThreshold)
    {
        SnapTurn(FMath::Sign(TurnAxis.X) * SnapTurnAngle);
        bTurnReady = false;
    }
    // Re-arm lower than it fires. A single threshold means a stick resting right
    // on the line turns you in circles.
    else if (Magnitude < TurnThreshold * 0.5f)
    {
        bTurnReady = true;
    }
}

void ATactusPawn::SnapTurn(float DegreesDelta)
{
    if (!Camera)
    {
        return;
    }

    // Rotate about the head, not the pawn origin. Rotating about the origin while
    // you are standing off-centre swings you sideways through an arc, which feels
    // like the room shoving you.
    const FVector Pivot = Camera->GetComponentLocation();

    AddActorWorldRotation(FRotator(0.f, DegreesDelta, 0.f));
    AddActorWorldOffset(Pivot - Camera->GetComponentLocation());
}

// --- Handlers -------------------------------------------------------------

void ATactusPawn::OnGrabLeftStarted(const FInputActionValue&) 
{ 
    bGrabLeft = true;
    PlayHaptic(false, 0.3f, 0.05f);
    if (LeftInteractor)
    {
        LeftInteractor->Grab();
    }
}

void ATactusPawn::OnGrabLeftCompleted(const FInputActionValue&)
{
    bGrabLeft = false;
    if (LeftInteractor)
    {
        LeftInteractor->Release();
    }
}

void ATactusPawn::OnGrabRightStarted(const FInputActionValue&) 
{ 
    bGrabRight = true; 
    PlayHaptic(true, 0.3f, 0.05f); 
    if (RightInteractor)
    {
        RightInteractor->Grab();
    }
}
void ATactusPawn::OnGrabRightCompleted(const FInputActionValue&) 
{ 
    bGrabRight = false; 
    if (RightInteractor)
    {
        RightInteractor->Release();
    }
}

void ATactusPawn::OnActivateLeftStarted(const FInputActionValue&)
{
    bActivateLeft = true;
    if (LeftInteractor) { LeftInteractor->BeginActivate(); }
}

void ATactusPawn::OnActivateLeftCompleted(const FInputActionValue&)
{
    bActivateLeft = false;
    if (LeftInteractor) { LeftInteractor->EndActivate(); }
}

void ATactusPawn::OnActivateRightStarted(const FInputActionValue&)
{
    bActivateRight = true;
    if (RightInteractor) { RightInteractor->BeginActivate(); }
}

void ATactusPawn::OnActivateRightCompleted(const FInputActionValue&)
{
    bActivateRight = false;
    if (RightInteractor) { RightInteractor->EndActivate(); }
}


// --- Movement -------------------------------------------------------------
void ATactusPawn::OnMove(const FInputActionValue& Value) { MoveAxis = Value.Get<FVector2D>(); }
void ATactusPawn::OnTurn(const FInputActionValue& Value) { TurnAxis = Value.Get<FVector2D>(); }

// --- Menu -----------------------------------------------------------------
void ATactusPawn::OnMenu(const FInputActionValue&) { UE_LOG(LogTactus, Log, TEXT("XR: Menu pressed")); }
