// Copyright Epic Games, Inc. All Rights Reserved.


#include "UltimateRacingV2PlayerController.h"
#include "UltimateRacingV2Pawn.h"
#include "UltimateRacingV2UI.h"
#include "EnhancedInputSubsystems.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Blueprint/UserWidget.h"
#include "UltimateRacingV2.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerStart.h"
#include "Widgets/Input/SVirtualJoystick.h"
#include "EnhancedInputComponent.h"
#include "InputMappingContext.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Camera/URPlayerCameraManager.h"
#include "Race/URRaceGameMode.h"
#include "UI/URHUD.h"
#include "UI/SURPauseMenu.h"
#include "Race/URRaceGameState.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"

namespace
{
	/** Sends a finger down / up through Slate's platform message path (the same one Pixel Streaming uses) */
	void URTouch(bool bDown, const FVector2D& Location, int32 Finger)
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		const FPlatformUserId User = IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser();
		const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
		if (bDown)
		{
			const TSharedPtr<SWindow> Window = Slate.GetActiveTopLevelWindow();
			Slate.OnTouchStarted(Window.IsValid() ? Window->GetNativeWindow() : nullptr, Location, 1.0f, Finger, User, Device);
		}
		else
		{
			Slate.OnTouchEnded(Location, Finger, User, Device);
		}
	}
}

AUltimateRacingV2PlayerController::AUltimateRacingV2PlayerController()
{
	// Ultimate Racing driving cameras (chase, cockpit, hood, bumper, cinematic)
	PlayerCameraManagerClass = AURPlayerCameraManager::StaticClass();
}

void AUltimateRacingV2PlayerController::BeginPlay()
{
	Super::BeginPlay();
	
	// ensure we're attached to the vehicle pawn so that World Partition streaming works correctly
	bAttachToPawn = true;

	// the input mode lives on the viewport and survives level travel: coming from the main menu it is
	// still "UI only" with the menu widget focused, which swallows all driving input. Reset it here.
	if (IsLocalPlayerController() && !FParse::Param(FCommandLine::Get(), TEXT("URSkipInputFix")))
	{
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
		FSlateApplication::Get().SetAllUserFocusToGameViewport();

		// test hook: -URInputTest holds W through Slate's real key routing after the countdown and checks the car moves
	}
	if (IsLocalPlayerController() && FParse::Param(FCommandLine::Get(), TEXT("URTouchTest")))
	{
		// test hook: two fingers through Slate's real touch routing (gas + steer right) after the countdown,
		// then a third on nitro; checks the car speeds up, turns and burns nitro
		auto TouchCentre = [this](ETouchButton Button)
		{
			int32 SizeX = 0, SizeY = 0;
			GetViewportSize(SizeX, SizeY);
			const FVector2D Local = GetTouchButtonRect(Button, FVector2D(SizeX, SizeY)).GetCenter();
			const TSharedPtr<SViewport> ViewportWidget = GetWorld()->GetGameViewport() ? GetWorld()->GetGameViewport()->GetGameViewportWidget() : nullptr;
			// Slate works in desktop space: offset by the viewport widget's on-screen position
			FVector2D Origin = FVector2D::ZeroVector;
			if (ViewportWidget.IsValid())
			{
				Origin = ViewportWidget->GetCachedGeometry().GetAbsolutePosition();
			}
			return Origin + Local;
		};
		FTimerHandle PressTimer;
		GetWorldTimerManager().SetTimer(PressTimer, [this, TouchCentre]()
		{
			const AUltimateRacingV2Pawn* Car = GetVehicle();
			StartYaw = Car ? Car->GetActorRotation().Yaw : 0.0f;
			URTouch(true, TouchCentre(ETouchButton::Gas), 0);
			URTouch(true, TouchCentre(ETouchButton::Right), 1);
		}, 7.0f, false);
		FTimerHandle SteerTimer;
		GetWorldTimerManager().SetTimer(SteerTimer, [this, TouchCentre]()
		{
			// a short steer so the car does not end up in the barrier
			const AUltimateRacingV2Pawn* Car = GetVehicle();
			SteerSeen = Car ? Car->GetAppliedInputs().Steering : 0.0f;
			URTouch(false, TouchCentre(ETouchButton::Right), 1);
		}, 7.8f, false);
		FTimerHandle NitroTimer;
		GetWorldTimerManager().SetTimer(NitroTimer, [this, TouchCentre]()
		{
			const AUltimateRacingV2Pawn* Car = GetVehicle();
			StartBoost = Car ? Car->GetBoostAmount() : 0.0f;
			URTouch(true, TouchCentre(ETouchButton::Nitro), 2);
		}, 10.0f, false);
		FTimerHandle CheckTimer;
		GetWorldTimerManager().SetTimer(CheckTimer, [this, TouchCentre]()
		{
			const AUltimateRacingV2Pawn* Car = GetVehicle();
			const float Kmh = Car ? Car->GetSpeedKmh() : 0.0f;
			const float Turned = Car ? FMath::Abs(FRotator::NormalizeAxis(Car->GetActorRotation().Yaw - StartYaw)) : 0.0f;
			const float Boost = Car ? Car->GetBoostAmount() : 0.0f;
			const bool bPass = bTouchMode && Kmh > 40.0f && SteerSeen > 0.5f && Boost < StartBoost - 0.05f;
			UE_LOG(LogUltimateRacingV2, Display, TEXT("URTouchTest: %s - touch mode %s, speed %.1f km/h, steering %.2f, turned %.1f deg, nitro %.2f -> %.2f"),
				bPass ? TEXT("PASS") : TEXT("FAIL"), bTouchMode ? TEXT("on") : TEXT("off"), Kmh, SteerSeen, Turned, StartBoost, Boost);
			if (FParse::Param(FCommandLine::Get(), TEXT("URShots")))
			{
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("URShots/touch.png"), true, false);
			}
			URTouch(false, TouchCentre(ETouchButton::Gas), 0);
			URTouch(false, TouchCentre(ETouchButton::Nitro), 2);
		}, 12.0f, false);
		FTimerHandle ExitTimer;
		GetWorldTimerManager().SetTimer(ExitTimer, []() { FPlatformMisc::RequestExit(false); }, 13.0f, false);
	}
	if (IsLocalPlayerController())
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("URInputTest")))
		{
			FTimerHandle PressTimer;
			GetWorldTimerManager().SetTimer(PressTimer, []()
			{
				FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(EKeys::W, FModifierKeysState(), 0, false, 0, 0));
			}, 7.0f, false);

			FTimerHandle CheckTimer;
			GetWorldTimerManager().SetTimer(CheckTimer, [this]()
			{
				const TSharedPtr<SWidget> Focused = FSlateApplication::Get().GetKeyboardFocusedWidget();
				const AUltimateRacingV2Pawn* Car = Cast<AUltimateRacingV2Pawn>(GetPawn());
				const float Kmh = Car ? Car->GetVehicleMovement()->GetForwardSpeed() * 0.036f : 0.0f;
				FSlateApplication::Get().ProcessKeyUpEvent(FKeyEvent(EKeys::W, FModifierKeysState(), 0, false, 0, 0));
				UGameViewportClient* ViewportClient = GetWorld()->GetGameViewport();
				const bool bIgnoring = !ViewportClient || ViewportClient->IgnoreInput();
				UE_LOG(LogUltimateRacingV2, Display, TEXT("URInputTest: %s - viewport ignores input: %s, keyboard focus: %s, speed %.1f km/h"),
					bIgnoring ? TEXT("FAIL") : TEXT("PASS"), bIgnoring ? TEXT("YES") : TEXT("no"), Focused.IsValid() ? *Focused->GetTypeAsString() : TEXT("none"), Kmh);
				FPlatformMisc::RequestExit(false);
			}, 13.0f, false);
		}
	}
}

void AUltimateRacingV2PlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();
	
	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}

			if (bUseSteeringWheelControls)
			{
				Subsystem->AddMappingContext(SteeringWheelInputMappingContext, 0);
			}
		}

		// Ultimate Racing actions (shifting, assists, cameras, race flow)
		SetupRacingInput();
	}

	// only spawn UI on local player controllers
	if (IsLocalPlayerController())
	{
		// Ultimate Racing draws its own touch buttons in the HUD (with nitro); the template widget only goes with the template UI
		if (bUseLegacyTemplateUI && ShouldUseTouchControls())
		{
			// spawn the mobile controls widget
			MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

			if (MobileControlsWidget)
			{
				// add the controls to the player screen
				MobileControlsWidget->AddToPlayerScreen(0);

			} else {

				UE_LOG(LogUltimateRacingV2, Error, TEXT("Could not spawn mobile controls widget."));

			}
		}
		

		// spawn the template UI widget only when the Ultimate Racing HUD is not used
		if (bUseLegacyTemplateUI)
		{
			VehicleUI = CreateWidget<UUltimateRacingV2UI>(this, VehicleUIClass);

			if (VehicleUI)
			{
				VehicleUI->AddToPlayerScreen(0);

			} else {

				UE_LOG(LogUltimateRacingV2, Error, TEXT("Could not spawn vehicle UI widget."));

			}
		}
	}
}

void AUltimateRacingV2PlayerController::Tick(float Delta)
{
	Super::Tick(Delta);

	// progression: distance driven (local player only)
	if (IsLocalController() && IsValid(VehiclePawn) && !IsPaused())
	{
		if (UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
		{
			Profile->AddDistanceDriven(VehiclePawn->GetVelocity().Size() * Delta / 100000.0f);
		}
	}

	if (IsValid(VehiclePawn) && IsValid(VehicleUI))
	{
		VehicleUI->UpdateSpeed(VehiclePawn->GetChaosVehicleMovement()->GetForwardSpeed());
		VehicleUI->UpdateGear(VehiclePawn->GetChaosVehicleMovement()->GetCurrentGear());
	}

	if (IsLocalController())
	{
		UpdateTouchControls();
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Touch controls: big on-screen buttons, read from the raw touch state every frame so several fingers work at once
// (steer with the left thumb, gas / nitro / brake with the right). They switch on with the first touch.
// ---------------------------------------------------------------------------------------------------------------

FBox2D AUltimateRacingV2PlayerController::GetTouchButtonRect(ETouchButton Button, const FVector2D& ViewportSize)
{
	// laid out on a 16:9 reference and scaled by height, anchored to the left / right screen edges
	const float H = ViewportSize.Y;
	const float W = ViewportSize.X;
	const float Size = H * 0.2f;
	const float Gap = H * 0.025f;
	const float Bottom = H - Gap;
	auto Left = [&](float Column, float Row) { return FBox2D(FVector2D(Gap + Column * (Size + Gap), Bottom - (Row + 1) * Size - Row * Gap), FVector2D(Gap + Column * (Size + Gap) + Size, Bottom - Row * (Size + Gap))); };
	auto Right = [&](float Column, float Row) { return FBox2D(FVector2D(W - Gap - (Column + 1) * Size - Column * Gap, Bottom - (Row + 1) * Size - Row * Gap), FVector2D(W - Gap - Column * (Size + Gap), Bottom - Row * (Size + Gap))); };
	switch (Button)
	{
	case ETouchButton::Left:  return Left(0, 0);
	case ETouchButton::Right: return Left(1, 0);
	case ETouchButton::Drift: return Left(0, 1);
	case ETouchButton::Gas:   { FBox2D Box = Right(0, 0); Box.Min.Y -= Size + Gap; return Box; }	// tall gas pedal
	case ETouchButton::Brake: return Right(1, 0);
	case ETouchButton::Nitro: return Right(1, 1);
	case ETouchButton::Pause: return FBox2D(FVector2D(W * 0.5f - Size * 0.3f, Gap), FVector2D(W * 0.5f + Size * 0.3f, Gap + Size * 0.4f));
	default: return FBox2D(ForceInit);
	}
}

const TCHAR* AUltimateRacingV2PlayerController::GetTouchButtonLabel(ETouchButton Button)
{
	switch (Button)
	{
	case ETouchButton::Left:  return TEXT("<");
	case ETouchButton::Right: return TEXT(">");
	case ETouchButton::Gas:   return TEXT("GAS");
	case ETouchButton::Brake: return TEXT("BRAKE");
	case ETouchButton::Drift: return TEXT("DRIFT");
	case ETouchButton::Nitro: return TEXT("NITRO");
	case ETouchButton::Pause: return TEXT("II");
	default: return TEXT("");
	}
}

void AUltimateRacingV2PlayerController::UpdateTouchControls()
{
	if (!PlayerInput)
	{
		return;
	}
	int32 SizeX = 0, SizeY = 0;
	GetViewportSize(SizeX, SizeY);
	if (SizeX <= 0 || SizeY <= 0)
	{
		return;
	}
	const FVector2D Viewport(SizeX, SizeY);

	uint32 Down = 0;
	bool bAnyTouch = false;
	for (int32 Finger = 0; Finger < EKeys::NUM_TOUCH_KEYS; ++Finger)
	{
		float X = 0.0f, Y = 0.0f;
		bool bPressed = false;
		GetInputTouchState(static_cast<ETouchIndex::Type>(Finger), X, Y, bPressed);
		if (!bPressed)
		{
			continue;
		}
		bAnyTouch = true;
		for (int32 Index = 0; Index < static_cast<int32>(ETouchButton::Count); ++Index)
		{
			// a little slack around each button so thumbs that slide off the edge keep it pressed
			const FBox2D Box = GetTouchButtonRect(static_cast<ETouchButton>(Index), Viewport).ExpandBy(SizeY * 0.012f);
			if (Box.IsInside(FVector2D(X, Y)))
			{
				Down |= 1u << Index;
			}
		}
	}
	if (bAnyTouch && !bTouchMode)
	{
		bTouchMode = true;
		UE_LOG(LogUltimateRacingV2, Log, TEXT("Touch controls on (%dx%d)"), SizeX, SizeY);
	}
	if (!bTouchMode)
	{
		return;
	}

	const uint32 Changed = Down ^ TouchButtonsDown;
	TouchButtonsDown = Down;
	auto Bit = [](ETouchButton Button) { return 1u << static_cast<uint8>(Button); };

	if (Changed & Bit(ETouchButton::Pause) & Down)
	{
		OnTogglePause();
	}
	AUltimateRacingV2Pawn* Vehicle = GetVehicle();
	if (!Vehicle || Changed == 0)
	{
		// only push inputs when a button changes, so a keyboard or controller used at the same time keeps working
		return;
	}
	const bool bLeft = IsTouchButtonDown(ETouchButton::Left);
	const bool bRight = IsTouchButtonDown(ETouchButton::Right);
	if (Changed & (Bit(ETouchButton::Left) | Bit(ETouchButton::Right)))
	{
		Vehicle->DoSteering((bRight ? 1.0f : 0.0f) - (bLeft ? 1.0f : 0.0f));
	}
	if (Changed & Bit(ETouchButton::Gas))
	{
		Vehicle->DoThrottle(IsTouchButtonDown(ETouchButton::Gas) ? 1.0f : 0.0f);
	}
	if (Changed & Bit(ETouchButton::Brake))
	{
		if (IsTouchButtonDown(ETouchButton::Brake)) { Vehicle->DoBrake(1.0f); } else { Vehicle->DoBrakeStop(); }
	}
	if (Changed & Bit(ETouchButton::Drift))
	{
		if (IsTouchButtonDown(ETouchButton::Drift)) { Vehicle->DoHandbrakeStart(); } else { Vehicle->DoHandbrakeStop(); }
	}
	if (Changed & Bit(ETouchButton::Nitro))
	{
		Vehicle->SetPlayerBoost(IsTouchButtonDown(ETouchButton::Nitro));
	}
}

void AUltimateRacingV2PlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// get a pointer to the controlled pawn
	VehiclePawn = Cast<AUltimateRacingV2Pawn>(InPawn);

	// subscribe to the pawn's OnDestroyed delegate
	if (VehiclePawn)
	{
		VehiclePawn->OnDestroyed.AddUniqueDynamic(this, &AUltimateRacingV2PlayerController::OnPawnDestroyed);
	}
}

void AUltimateRacingV2PlayerController::OnPawnDestroyed(AActor* DestroyedPawn)
{
	// find the player start
	TArray<AActor*> ActorList;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), APlayerStart::StaticClass(), ActorList);

	if (ActorList.Num() > 0)
	{
		// spawn a vehicle at the player start
		const FTransform SpawnTransform = ActorList[0]->GetActorTransform();

		if (AUltimateRacingV2Pawn* RespawnedVehicle = GetWorld()->SpawnActor<AUltimateRacingV2Pawn>(VehiclePawnClass, SpawnTransform))
		{
			// possess the vehicle
			Possess(RespawnedVehicle);
		}
	}
}

bool AUltimateRacingV2PlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}

// ---------------------------------------------------------------------------------------------------------------
// Ultimate Racing input
// ---------------------------------------------------------------------------------------------------------------

UInputAction* AUltimateRacingV2PlayerController::MakeRacingAction(FName Name, std::initializer_list<FKey> Keys)
{
	UInputAction* Action = NewObject<UInputAction>(this, Name);
	Action->ValueType = EInputActionValueType::Boolean;
	for (const FKey& Key : Keys)
	{
		RacingMappingContext->MapKey(Action, Key);
	}
	RacingActions.Add(Name, Action);
	return Action;
}

void AUltimateRacingV2PlayerController::SetupRacingInput()
{
	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent);
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	if (!EnhancedInput || !Subsystem)
	{
		return;
	}

	RacingActions.Reset();
	RacingMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_UltimateRacing"));

	using FHandler = void (AUltimateRacingV2PlayerController::*)();
	auto Bind = [this, EnhancedInput](FName Name, std::initializer_list<FKey> Keys, FHandler Handler)
	{
		UInputAction* Action = MakeRacingAction(Name, Keys);
		EnhancedInput->BindAction(Action, ETriggerEvent::Started, this, Handler);
	};

	// keys chosen to avoid the template bindings (verified with Tools/dump_input_mappings.py):
	// WASD/arrows, Space, Tab, Backspace, L, gamepad A/X, LB, triggers, right stick X, View/Menu
	Bind(TEXT("IA_UR_CycleCamera"),     { EKeys::C, EKeys::Gamepad_FaceButton_Top },        &AUltimateRacingV2PlayerController::OnCycleCamera);
	// automatic gears only: no shift / transmission keys
	// nitro boost is held: Started = pressed, Completed = released
	{
		UInputAction* BoostAction = MakeRacingAction(TEXT("IA_UR_Boost"), { EKeys::LeftShift, EKeys::E, EKeys::Gamepad_RightShoulder });
		EnhancedInput->BindAction(BoostAction, ETriggerEvent::Started, this, &AUltimateRacingV2PlayerController::OnBoostPressed);
		EnhancedInput->BindAction(BoostAction, ETriggerEvent::Completed, this, &AUltimateRacingV2PlayerController::OnBoostReleased);
	}
	Bind(TEXT("IA_UR_ABS"),             { EKeys::B },                                       &AUltimateRacingV2PlayerController::OnToggleABS);
	Bind(TEXT("IA_UR_TractionControl"), { EKeys::T },                                       &AUltimateRacingV2PlayerController::OnToggleTractionControl);
	Bind(TEXT("IA_UR_DrivingModel"),    { EKeys::G, EKeys::Gamepad_DPad_Down },             &AUltimateRacingV2PlayerController::OnToggleDrivingModel);
	Bind(TEXT("IA_UR_FOVUp"),           { EKeys::RightBracket, EKeys::Gamepad_DPad_Right }, &AUltimateRacingV2PlayerController::OnFOVUp);
	Bind(TEXT("IA_UR_FOVDown"),         { EKeys::LeftBracket, EKeys::Gamepad_DPad_Left },   &AUltimateRacingV2PlayerController::OnFOVDown);
	// gamepad A is the template brake, so "race again" uses R3 to avoid restarting while braking after the finish
	Bind(TEXT("IA_UR_RestartRace"),     { EKeys::Enter, EKeys::Gamepad_RightThumbstick },   &AUltimateRacingV2PlayerController::OnRestartRace);
	Bind(TEXT("IA_UR_Help"),            { EKeys::F1 },                                      &AUltimateRacingV2PlayerController::OnToggleHelp);
	// the gamepad Menu button opens the pause menu (it overrides the template's reset on that button; reset stays on
	// Backspace and in the pause menu)
	Bind(TEXT("IA_UR_Pause"),           { EKeys::Escape, EKeys::P, EKeys::Gamepad_Special_Right }, &AUltimateRacingV2PlayerController::OnTogglePause);
	if (TObjectPtr<UInputAction>* PauseAction = RacingActions.Find(TEXT("IA_UR_Pause")))
	{
		(*PauseAction)->bTriggerWhenPaused = true;
	}

	// higher priority than the template contexts; these keys do not overlap them
	Subsystem->AddMappingContext(RacingMappingContext, 1);
}

AUltimateRacingV2Pawn* AUltimateRacingV2PlayerController::GetVehicle() const
{
	return Cast<AUltimateRacingV2Pawn>(GetPawn());
}

void AUltimateRacingV2PlayerController::OnCycleCamera()
{
	if (AURPlayerCameraManager* CameraManager = Cast<AURPlayerCameraManager>(PlayerCameraManager))
	{
		CameraManager->CycleCameraMode();
		if (AURHUD* RacingHUD = GetHUD<AURHUD>())
		{
			RacingHUD->ShowNotification(AURPlayerCameraManager::GetCameraModeName(CameraManager->GetCameraMode()), 1.2f);
		}
	}
}

void AUltimateRacingV2PlayerController::OnBoostPressed()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->SetPlayerBoost(true);
	}
}

void AUltimateRacingV2PlayerController::OnBoostReleased()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->SetPlayerBoost(false);
	}
}

void AUltimateRacingV2PlayerController::OnShiftUp()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->ShiftUp();
	}
}

void AUltimateRacingV2PlayerController::OnShiftDown()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->ShiftDown();
	}
}

void AUltimateRacingV2PlayerController::OnToggleTransmission()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->ToggleTransmission();
	}
}

void AUltimateRacingV2PlayerController::OnToggleABS()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->ToggleABS();
	}
}

void AUltimateRacingV2PlayerController::OnToggleTractionControl()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->ToggleTractionControl();
	}
}

void AUltimateRacingV2PlayerController::OnToggleDrivingModel()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->ToggleDrivingModel();
	}
}

void AUltimateRacingV2PlayerController::OnFOVUp()
{
	if (AURPlayerCameraManager* CameraManager = Cast<AURPlayerCameraManager>(PlayerCameraManager))
	{
		CameraManager->AdjustBaseFOV(5.0f);
		if (AURHUD* RacingHUD = GetHUD<AURHUD>())
		{
			RacingHUD->ShowNotification(FString::Printf(TEXT("FIELD OF VIEW %d"), FMath::RoundToInt(CameraManager->GetBaseFOV())), 1.2f);
		}
	}
}

void AUltimateRacingV2PlayerController::OnFOVDown()
{
	if (AURPlayerCameraManager* CameraManager = Cast<AURPlayerCameraManager>(PlayerCameraManager))
	{
		CameraManager->AdjustBaseFOV(-5.0f);
		if (AURHUD* RacingHUD = GetHUD<AURHUD>())
		{
			RacingHUD->ShowNotification(FString::Printf(TEXT("FIELD OF VIEW %d"), FMath::RoundToInt(CameraManager->GetBaseFOV())), 1.2f);
		}
	}
}

void AUltimateRacingV2PlayerController::OnRestartRace()
{
	ServerRequestRestart();
}

void AUltimateRacingV2PlayerController::ServerRequestRestart_Implementation()
{
	if (AURRaceGameMode* RaceMode = GetWorld()->GetAuthGameMode<AURRaceGameMode>())
	{
		RaceMode->RequestRestart();
	}
}

void AUltimateRacingV2PlayerController::OnToggleHelp()
{
	if (AURHUD* RacingHUD = GetHUD<AURHUD>())
	{
		RacingHUD->ToggleHelp();
	}
}

void AUltimateRacingV2PlayerController::OnTogglePause()
{
	SetPauseMenuOpen(!bPauseMenuOpen);
}

void AUltimateRacingV2PlayerController::SetPauseMenuOpen(bool bOpen)
{
	if (!IsLocalController() || !GEngine || !GEngine->GameViewport || bOpen == bPauseMenuOpen)
	{
		return;
	}
	bPauseMenuOpen = bOpen;

	if (bOpen)
	{
		const bool bRaceMode = GetWorld()->GetGameState<AURRaceGameState>() != nullptr;
		// restarting reloads the map for everyone, so only the offline player or the host may do it
		const bool bCanRestart = bRaceMode && (GetNetMode() == NM_Standalone || GetNetMode() == NM_ListenServer);

		SAssignNew(PauseMenu, SURPauseMenu).PlayerController(this).bCanRestart(bCanRestart);
		GEngine->GameViewport->AddViewportWidgetContent(PauseMenu.ToSharedRef(), 20);

		FInputModeGameAndUI InputMode;
		InputMode.SetWidgetToFocus(PauseMenu);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
		SetShowMouseCursor(true);
		PauseMenu->FocusFirst();

		// offline the world stops; online the race keeps running for everyone else
		if (GetNetMode() == NM_Standalone)
		{
			SetPause(true);
		}
	}
	else
	{
		if (PauseMenu.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(PauseMenu.ToSharedRef());
			PauseMenu.Reset();
		}
		SetPause(false);
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
}

void AUltimateRacingV2PlayerController::RequestRaceRestartFromMenu()
{
	SetPauseMenuOpen(false);
	if (AURRaceGameMode* RaceMode = GetWorld()->GetAuthGameMode<AURRaceGameMode>())
	{
		RaceMode->RequestRestart(true);
	}
}

void AUltimateRacingV2PlayerController::ResetVehicleFromMenu()
{
	SetPauseMenuOpen(false);
	ServerResetVehicle();
}

void AUltimateRacingV2PlayerController::ServerResetVehicle_Implementation()
{
	if (AUltimateRacingV2Pawn* Vehicle = GetVehicle())
	{
		Vehicle->DoResetVehicle();
	}
}

void AUltimateRacingV2PlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PauseMenu.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(PauseMenu.ToSharedRef());
	}
	PauseMenu.Reset();
	Super::EndPlay(EndPlayReason);
}

void AUltimateRacingV2PlayerController::ClientReceiveRaceResult_Implementation(const FURRaceResultReport& Report)
{
	UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this);
	if (!Profile)
	{
		return;
	}

	LastRaceReward = Profile->ApplyRaceResult(Report);
	bHasRaceReward = true;

	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race reward: P%d/%d -> %d coins (race %d, podium %d, record %d, milestone %d), balance %d"),
		Report.Position, Report.NumRacers, LastRaceReward.Total(), LastRaceReward.RaceCoins, LastRaceReward.PositionBonus,
		LastRaceReward.RecordBonus, LastRaceReward.MilestoneBonus, Profile->GetCoins());

	// career event / mission: stars and the improvement bonus
	bHasCareerResult = false;
	if (!Report.CareerEvent.IsNone())
	{
		LastCareerResult = Profile->ApplyCareerResult(Report);
		bHasCareerResult = true;
		UE_LOG(LogUltimateRacingV2, Display, TEXT("URCareer: %s stars=%d best_before=%d bonus=%d achieved=%s position=%d time=%.3f lap=%.3f drift=%d trap=%.1f cameras=%.0f timeleft=%.2f finished=%d"),
			*Report.CareerEvent.ToString(), LastCareerResult.Stars, LastCareerResult.PreviousBest, LastCareerResult.Bonus, *LastCareerResult.Achieved,
			Report.Position, Report.RaceTime, Report.BestLap, Report.DriftScore, Report.TrapSpeedKmh, Report.SpeedTrapTotal, Report.TimeLeft, Report.bFinished ? 1 : 0);
	}

	if (AURHUD* RacingHUD = GetHUD<AURHUD>())
	{
		const int32 Total = LastRaceReward.Total() + (bHasCareerResult ? LastCareerResult.Bonus : 0);
		if (Total > 0)
		{
			RacingHUD->ShowNotification(FString::Printf(TEXT("+%d COINS"), Total), 3.0f);
		}
	}
}