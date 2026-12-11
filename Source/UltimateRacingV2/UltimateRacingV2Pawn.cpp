// Copyright Epic Games, Inc. All Rights Reserved.
// Extended for Ultimate Racing V2: data-driven tuning, driving model, transmission, assists, telemetry.

#include "UltimateRacingV2Pawn.h"
#include "UltimateRacingV2WheelFront.h"
#include "UltimateRacingV2WheelRear.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "ChaosVehicleWheel.h"
#include "UltimateRacingV2.h"
#include "TimerManager.h"
#include "Core/URSettingsSubsystem.h"
#include "Vehicles/URVehicleCatalog.h"
#include "Camera/URPlayerCameraManager.h"
#include "Race/URRaceTrack.h"
#include "Core/URUpgrades.h"
#include "Net/UnrealNetwork.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/MeshComponent.h"
#include "Vehicles/URCarAudioComponent.h"
#include "Misc/App.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Core/URStunts.h"

#define LOCTEXT_NAMESPACE "VehiclePawn"

AUltimateRacingV2Pawn::AUltimateRacingV2Pawn()
{
	// construct the front camera boom
	FrontSpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Front Spring Arm"));
	FrontSpringArm->SetupAttachment(GetMesh());
	FrontSpringArm->TargetArmLength = 0.0f;
	FrontSpringArm->bDoCollisionTest = false;
	FrontSpringArm->bEnableCameraRotationLag = true;
	FrontSpringArm->CameraRotationLagSpeed = 15.0f;
	FrontSpringArm->SetRelativeLocation(FVector(30.0f, 0.0f, 120.0f));

	FrontCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("Front Camera"));
	FrontCamera->SetupAttachment(FrontSpringArm);
	FrontCamera->bAutoActivate = false;

	// construct the back camera boom
	BackSpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Back Spring Arm"));
	BackSpringArm->SetupAttachment(GetMesh());
	BackSpringArm->TargetArmLength = 650.0f;
	BackSpringArm->SocketOffset.Z = 150.0f;
	BackSpringArm->bDoCollisionTest = false;
	BackSpringArm->bInheritPitch = false;
	BackSpringArm->bInheritRoll = false;
	BackSpringArm->bEnableCameraRotationLag = true;
	BackSpringArm->CameraRotationLagSpeed = 2.0f;
	BackSpringArm->CameraLagMaxDistance = 50.0f;

	BackCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("Back Camera"));
	BackCamera->SetupAttachment(BackSpringArm);

	// Configure the car mesh
	GetMesh()->SetSimulatePhysics(true);
	GetMesh()->SetCollisionProfileName(FName("Vehicle"));

	// get the Chaos Wheeled movement component
	ChaosVehicleMovement = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());

}

void AUltimateRacingV2Pawn::SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		// steering
		EnhancedInputComponent->BindAction(SteeringAction, ETriggerEvent::Triggered, this, &AUltimateRacingV2Pawn::Steering);
		EnhancedInputComponent->BindAction(SteeringAction, ETriggerEvent::Completed, this, &AUltimateRacingV2Pawn::Steering);

		// throttle
		EnhancedInputComponent->BindAction(ThrottleAction, ETriggerEvent::Triggered, this, &AUltimateRacingV2Pawn::Throttle);
		EnhancedInputComponent->BindAction(ThrottleAction, ETriggerEvent::Completed, this, &AUltimateRacingV2Pawn::Throttle);

		// break
		EnhancedInputComponent->BindAction(BrakeAction, ETriggerEvent::Triggered, this, &AUltimateRacingV2Pawn::Brake);
		EnhancedInputComponent->BindAction(BrakeAction, ETriggerEvent::Started, this, &AUltimateRacingV2Pawn::StartBrake);
		EnhancedInputComponent->BindAction(BrakeAction, ETriggerEvent::Completed, this, &AUltimateRacingV2Pawn::StopBrake);

		// handbrake
		EnhancedInputComponent->BindAction(HandbrakeAction, ETriggerEvent::Started, this, &AUltimateRacingV2Pawn::StartHandbrake);
		EnhancedInputComponent->BindAction(HandbrakeAction, ETriggerEvent::Completed, this, &AUltimateRacingV2Pawn::StopHandbrake);

		// look around
		EnhancedInputComponent->BindAction(LookAroundAction, ETriggerEvent::Triggered, this, &AUltimateRacingV2Pawn::LookAround);

		// toggle camera
		EnhancedInputComponent->BindAction(ToggleCameraAction, ETriggerEvent::Triggered, this, &AUltimateRacingV2Pawn::ToggleCamera);

		// reset the vehicle
		EnhancedInputComponent->BindAction(ResetVehicleAction, ETriggerEvent::Triggered, this, &AUltimateRacingV2Pawn::ResetVehicle);
	}
	else
	{
		UE_LOG(LogUltimateRacingV2, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AUltimateRacingV2Pawn::BeginPlay()
{
	Super::BeginPlay();

	// set up the flipped check timer
	GetWorld()->GetTimerManager().SetTimer(FlipCheckTimer, this, &AUltimateRacingV2Pawn::FlippedCheck, FlipCheckTime, true);

	// cache local bounds for camera placement
	if (GetMesh())
	{
		const FBox MeshBox = GetMesh()->CalcBounds(FTransform::Identity).GetBox();
		if (MeshBox.IsValid && MeshBox.GetSize().X > 50.0f)
		{
			LocalBounds = MeshBox;
		}
	}

	// apply the catalog tuning + upgrades + paint for this car
	ApplyVehicleSetup();

	// pick up the player's driving settings, unless an AI already took control
	if (!bExternalControl)
	{
		if (UURSettingsSubsystem* Settings = UURSettingsSubsystem::Get(this))
		{
			DrivingSettings = Settings->GetDriving();
			SettingsChangedHandle = Settings->OnDrivingSettingsChanged.AddUObject(this, &AUltimateRacingV2Pawn::HandleDrivingSettingsChanged);
		}
	}

	ApplyDrivingSettings(DrivingSettings);

	// procedural car sound (everyone hears every car; dedicated servers and -nosound runs skip it)
	if (GetNetMode() != NM_DedicatedServer && FApp::CanEverRenderAudio())
	{
		CarAudio = NewObject<UURCarAudioComponent>(this, TEXT("CarAudio"), RF_Transient);
		CarAudio->SetupAttachment(GetRootComponent());
		CarAudio->RegisterComponent();
		CarAudio->Start();
	}
}

void AUltimateRacingV2Pawn::UpdateCarAudio(float Delta)
{
	if (!CarAudio)
	{
		return;
	}

	FURCarSoundParams Params;
	Params.Rpm = GetEngineRPM();
	Params.MaxRpm = bHasSpec ? ActiveSpec.MaxRPM : GetMaxEngineRPM();
	Params.IdleRpm = bHasSpec ? ActiveSpec.IdleRPM : 900.0f;
	Params.Throttle = FMath::Clamp(AppliedInputs.Throttle, 0.0f, 1.0f);
	Params.SpeedKmh = GetSpeedKmh();
	Params.Cylinders = SoundCylinders;
	Params.bTurbo = bHasSpec && ActiveSpec.bTurbo;

	// tyre noise: sliding sideways, or the handbrake locking the rears at speed
	const float SideSlip = FMath::Clamp((FMath::Abs(SlipAngleDeg) - 7.0f) / 22.0f, 0.0f, 1.0f);
	const float Lockup = (bAppliedHandbrake || AppliedInputs.Brake > 0.9f) && Params.SpeedKmh > 40.0f ? 0.45f : 0.0f;
	Params.Slip = FMath::Max(SideSlip, Lockup) * FMath::Clamp(Params.SpeedKmh / 35.0f, 0.0f, 1.0f);

	if (const UURSettingsSubsystem* Settings = UURSettingsSubsystem::Get(this))
	{
		Params.EngineGain = Settings->GetAudio().EngineVolume;
		Params.EffectsGain = Settings->GetAudio().EffectsVolume;
	}
	CarAudio->SetParams(Params);
}

void AUltimateRacingV2Pawn::UpdateForceFeedback(float Delta)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	// impacts show up as a sudden change of velocity well beyond braking (~10 m/s^2)
	const FVector Velocity = GetVelocity();
	if (Delta > KINDA_SMALL_NUMBER)
	{
		const float Accel = (Velocity - PreviousVelocity).Size() / Delta;
		if (Accel > 3000.0f)
		{
			ImpactRumble = FMath::Max(ImpactRumble, FMath::Clamp(Accel / 12000.0f, 0.3f, 1.0f));
		}
	}
	PreviousVelocity = Velocity;
	ImpactRumble = FMath::Max(0.0f, ImpactRumble - Delta * 3.0f);

	float Intensity = 0.0f;
	if (DrivingSettings.bVibration && !bInputLocked)
	{
		const float SpeedKmh = GetSpeedKmh();
		const float Slip = FMath::Clamp((FMath::Abs(SlipAngleDeg) - 7.0f) / 25.0f, 0.0f, 1.0f) * FMath::Clamp(SpeedKmh / 40.0f, 0.0f, 1.0f);
		const bool bLimiter = bHasSpec && GetEngineRPM() > ActiveSpec.MaxRPM * 0.985f;
		Intensity = FMath::Max3(Slip * 0.45f, ImpactRumble, bLimiter ? 0.15f : 0.0f);
	}

	if (Intensity <= 0.01f)
	{
		StopForceFeedback();
		return;
	}
	const EDynamicForceFeedbackAction::Type Action = RumbleHandle == 0 ? EDynamicForceFeedbackAction::Start : EDynamicForceFeedbackAction::Update;
	RumbleHandle = PC->PlayDynamicForceFeedback(Intensity, -1.0f, true, true, true, true, Action, RumbleHandle);
}

void AUltimateRacingV2Pawn::StopForceFeedback()
{
	if (RumbleHandle != 0)
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->PlayDynamicForceFeedback(0.0f, 0.0f, true, true, true, true, EDynamicForceFeedbackAction::Stop, RumbleHandle);
		}
		RumbleHandle = 0;
	}
}

void AUltimateRacingV2Pawn::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	// clear the flipped check timer
	GetWorld()->GetTimerManager().ClearTimer(FlipCheckTimer);
	StopForceFeedback();

	if (SettingsChangedHandle.IsValid())
	{
		if (UURSettingsSubsystem* Settings = UURSettingsSubsystem::Get(this))
		{
			Settings->OnDrivingSettingsChanged.Remove(SettingsChangedHandle);
		}
		SettingsChangedHandle.Reset();
	}

	Super::EndPlay(EndPlayReason);
}

void AUltimateRacingV2Pawn::Tick(float Delta)
{
	Super::Tick(Delta);

	// angular damping in midair: AI cars stay steady; players keep their rotation so flips and rolls are possible
	// (air control + auto-levelling in UpdateAirAndTricks keep it manageable)
	bool bMovingOnGround = ChaosVehicleMovement->IsMovingOnGround();
	GetMesh()->SetAngularDamping(bMovingOnGround ? 0.0f : (bExternalControl ? 3.0f : 0.35f));

	// realign the camera yaw to face front
	float CameraYaw = BackSpringArm->GetRelativeRotation().Yaw;
	CameraYaw = FMath::FInterpTo(CameraYaw, 0.0f, Delta, 1.0f);

	BackSpringArm->SetRelativeRotation(FRotator(0.0f, CameraYaw, 0.0f));

	CameraLookYaw = FMath::FInterpTo(CameraLookYaw, 0.0f, Delta, 1.0f);

	// slip angle (used by the HUD, camera and assists)
	const FVector LocalVelocity = GetActorTransform().InverseTransformVectorNoScale(GetVelocity());
	SlipAngleDeg = (LocalVelocity.Size2D() > 300.0f && LocalVelocity.X > 0.0f) ? FMath::RadiansToDegrees(FMath::Atan2(LocalVelocity.Y, LocalVelocity.X)) : 0.0f;

	DriftAssistCooldown = FMath::Max(0.0f, DriftAssistCooldown - Delta);

	UpdateVehicleInputs(Delta);
	UpdateAirAndTricks(Delta);
	UpdateBoostEffects();
	UpdateCarAudio(Delta);
	UpdateForceFeedback(Delta);
}

// ------------------------------------------------------------------------------------------------
// nitro boost
// ------------------------------------------------------------------------------------------------

namespace URBoost
{
	static constexpr float DrainPerSecond = 0.30f;		// a full bar lasts ~3.3 s
	static constexpr float PassiveFill = 0.03f;			// per second, always
	static constexpr float DriftFill = 0.22f;			// per second at a full drift
	static constexpr float AirFill = 0.10f;				// per second in the air
	static constexpr float Accel = 650.0f;				// cm/s^2 extra push (~0.66 g)
	static constexpr float OverTopSpeed = 1.18f;		// boost can exceed the rated top speed by 18 %
	static constexpr float MinToStart = 0.08f;
}

void AUltimateRacingV2Pawn::SetPlayerBoost(bool bWantBoost)
{
	bPlayerBoost = bWantBoost;
	if (!HasAuthority() && IsLocallyControlled())
	{
		ServerSetBoost(bWantBoost);
	}
}

void AUltimateRacingV2Pawn::ServerSetBoost_Implementation(bool bWantBoost)
{
	bPlayerBoost = bWantBoost;
}

void AUltimateRacingV2Pawn::UpdateBoost(float Delta, float ThrottleInput, bool bWantBoost)
{
	using namespace URBoost;

	const float SpeedKmh = GetSpeedKmh();

	// fill: always a little, drifting and flying a lot
	float Fill = PassiveFill;
	const float DriftAmount = FMath::Clamp((FMath::Abs(SlipAngleDeg) - 10.0f) / 25.0f, 0.0f, 1.0f) * FMath::Clamp((SpeedKmh - 30.0f) / 40.0f, 0.0f, 1.0f);
	Fill += DriftAmount * DriftFill;
	if (bAirborne)
	{
		Fill += AirFill;
	}

	const bool bCanStart = bBoosting ? BoostAmount > 0.0f : BoostAmount >= MinToStart;
	bBoosting = bWantBoost && bCanStart && ThrottleInput > 0.2f && !bInputLocked;

	if (bBoosting)
	{
		BoostAmount = FMath::Max(0.0f, BoostAmount - DrainPerSecond * Delta);
		USkeletalMeshComponent* Body = GetMesh();
		const float TopSpeed = (bHasSpec ? ActiveSpec.TopSpeedKmh : 250.0f) * OverTopSpeed;
		if (Body && Body->IsSimulatingPhysics() && SpeedKmh < TopSpeed)
		{
			// push along the ground (on the ground) or straight ahead (in the air)
			FVector Direction = GetActorForwardVector();
			if (!bAirborne)
			{
				Direction = FVector::VectorPlaneProject(Direction, FVector::UpVector).GetSafeNormal();
			}
			Body->AddForce(Direction * Accel * FMath::Clamp(ThrottleInput, 0.0f, 1.0f), NAME_None, true);
		}
	}
	else
	{
		BoostAmount = FMath::Min(1.0f, BoostAmount + Fill * Delta);
	}
}

void AUltimateRacingV2Pawn::CreateBoostEffects()
{
	if (BoostFlameLeft || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Cone || !Base)
	{
		return;
	}
	UMaterialInstanceDynamic* Flame = UMaterialInstanceDynamic::Create(Base, this);
	// over-bright colour: the basic material has no emissive input, so the flame relies on the light + bloom on the body
	Flame->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.45f, 0.05f));

	const FVector Rear(LocalBounds.Min.X + 5.0f, 0.0f, LocalBounds.Min.Z + LocalBounds.GetSize().Z * 0.28f);
	const float Side = LocalBounds.GetSize().Y * 0.28f;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, Index == 0 ? TEXT("BoostFlameL") : TEXT("BoostFlameR"), RF_Transient);
		Part->SetupAttachment(GetMesh());
		Part->SetStaticMesh(Cone);
		Part->SetMaterial(0, Flame);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCastShadow(false);
		// cone points up (+Z): pitch it to point backwards
		Part->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
		Part->SetRelativeLocation(Rear + FVector(0.0f, Index == 0 ? -Side : Side, 0.0f));
		Part->SetRelativeScale3D(FVector(0.16f, 0.16f, 0.5f));
		Part->SetVisibility(false);
		Part->RegisterComponent();
		(Index == 0 ? BoostFlameLeft : BoostFlameRight) = Part;
	}

	BoostLight = NewObject<UPointLightComponent>(this, TEXT("BoostLight"), RF_Transient);
	BoostLight->SetupAttachment(GetMesh());
	BoostLight->SetRelativeLocation(Rear - FVector(60.0f, 0.0f, 0.0f));
	BoostLight->SetLightColor(FLinearColor(1.0f, 0.5f, 0.12f));
	BoostLight->SetAttenuationRadius(900.0f);
	BoostLight->SetCastShadows(false);
	BoostLight->SetIntensity(0.0f);
	BoostLight->RegisterComponent();
}

void AUltimateRacingV2Pawn::UpdateBoostEffects()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (bBoosting && !BoostFlameLeft)
	{
		CreateBoostEffects();
	}
	if (!BoostFlameLeft)
	{
		return;
	}
	const float Time = GetWorld()->GetTimeSeconds();
	for (UStaticMeshComponent* Part : { BoostFlameLeft.Get(), BoostFlameRight.Get() })
	{
		if (!Part)
		{
			continue;
		}
		if (Part->IsVisible() != bBoosting)
		{
			Part->SetVisibility(bBoosting);
		}
		if (bBoosting)
		{
			const float Flicker = 0.75f + 0.25f * FMath::Sin(Time * 60.0f + (Part == BoostFlameLeft ? 0.0f : 1.7f));
			Part->SetRelativeScale3D(FVector(0.16f, 0.16f, 0.55f * Flicker));
		}
	}
	if (BoostLight)
	{
		BoostLight->SetIntensity(bBoosting ? 9000.0f * (0.85f + 0.15f * FMath::Sin(Time * 47.0f)) : 0.0f);
	}
}

// ------------------------------------------------------------------------------------------------
// air time, air control and tricks
// ------------------------------------------------------------------------------------------------

void AUltimateRacingV2Pawn::UpdateAirAndTricks(float Delta)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->IsSimulatingPhysics() || Delta <= 0.0f)
	{
		return;
	}

	int32 Contacts = 0;
	const int32 NumWheels = ChaosVehicleMovement->Wheels.Num();
	for (int32 Index = 0; Index < NumWheels; ++Index)
	{
		Contacts += ChaosVehicleMovement->GetWheelState(Index).bInContact ? 1 : 0;
	}

	const FQuat Rotation = GetActorQuat();
	if (!bAirborne)
	{
		// a car lying still on its side has no wheel contact either: that is not a jump
		// (and a car dropped straight down after a reset/teleport isn't one either: it needs to be going somewhere)
		NoContactTime = (Contacts == 0 && GetVelocity().SizeSquared2D() > FMath::Square(300.0f)) ? NoContactTime + Delta : 0.0f;
		if (NoContactTime > 0.12f)
		{
			bAirborne = true;
			AirTime = NoContactTime;
			TakeoffLocation = GetActorLocation();
			AirPeakZ = TakeoffLocation.Z;
			AirRotation = FVector::ZeroVector;
			PreviousAirRotation = Rotation;
			ContactTime = 0.0f;
			AirControlIdle = 0.0f;
		}
		return;
	}

	AirTime += Delta;
	AirPeakZ = FMath::Max(AirPeakZ, GetActorLocation().Z);

	// rotation since the last frame, in the car's own axes (X roll, Y pitch, Z yaw)
	const FQuat Step = PreviousAirRotation.Inverse() * Rotation;
	PreviousAirRotation = Rotation;
	FVector Axis;
	float Angle;
	Step.ToAxisAndAngle(Axis, Angle);
	if (Angle > PI)
	{
		Angle -= 2.0f * PI;
	}
	AirRotation += Axis * FMath::RadiansToDegrees(Angle);

	if (!bExternalControl)
	{
		ApplyAirControl(Delta);
	}

	// landed: two wheels down for a moment (or stopped flying, e.g. lying on the roof)
	ContactTime = Contacts >= 2 ? ContactTime + Delta : 0.0f;
	const bool bStuck = AirTime > 1.0f && GetVelocity().Size() < 150.0f;
	if (ContactTime < 0.08f && !bStuck)
	{
		return;
	}

	bAirborne = false;
	NoContactTime = 0.0f;

	FURTrickResult Result;
	Result.AirTime = AirTime;
	Result.DistanceCm = FVector::Dist2D(TakeoffLocation, GetActorLocation());
	Result.HeightCm = FMath::Max(0.0f, AirPeakZ - TakeoffLocation.Z);
	Result.RollDegrees = FMath::Abs(AirRotation.X);
	Result.FlipDegrees = FMath::Abs(AirRotation.Y);
	Result.SpinDegrees = FMath::Abs(AirRotation.Z);
	const float Upright = FVector::DotProduct(GetActorUpVector(), FVector::UpVector);
	Result.bCrashed = Upright < 0.45f || Contacts < 2;
	Result.bCleanLanding = !Result.bCrashed && Upright > 0.9f;
	FURStunts::Evaluate(Result);

	if (Result.AirTime >= FURStunts::MinAirTime)
	{
		AddBoost(FURStunts::BoostReward(Result));
		if (Result.Flips + Result.Rolls + Result.Spins > 0 && !Result.bCrashed)
		{
			++TotalTricks;
		}
		UE_LOG(LogUltimateRacingV2, Log, TEXT("%s: landed after %.2f s, %.0f m, height %.1f m, rot roll %.0f pitch %.0f yaw %.0f -> %s, %d pts"),
			*GetName(), Result.AirTime, Result.DistanceCm / 100.0f, Result.HeightCm / 100.0f,
			Result.RollDegrees, Result.FlipDegrees, Result.SpinDegrees, *FURStunts::Describe(Result), Result.Score);
		OnTrickLanded.Broadcast(Result);
	}
}

void AUltimateRacingV2Pawn::ApplyAirControl(float Delta)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (bInputLocked)
	{
		return;
	}

	// player input: throttle/brake pitch, steering yaws (or rolls while the handbrake is held)
	const float PitchInput = FMath::Clamp(PlayerThrottle - PlayerBrake, -1.0f, 1.0f);
	const float SteerInput = FMath::Clamp(PlayerSteering, -1.0f, 1.0f);
	const bool bRollMode = bPlayerHandbrake;
	const bool bAnyInput = FMath::Abs(PitchInput) > 0.1f || FMath::Abs(SteerInput) > 0.1f;
	AirControlIdle = bAnyInput ? 0.0f : AirControlIdle + Delta;

	// angular acceleration (deg/s^2) expressed as a local rotator; converted through a quaternion so the axis
	// matches the physics engine's convention whatever the handedness
	static constexpr float PitchAccel = 420.0f;
	static constexpr float YawAccel = 380.0f;
	static constexpr float RollAccel = 520.0f;
	// scaled down 1000x so the quaternion stays in the small-angle (linear) range, scaled back up afterwards
	static constexpr float Scale = 0.001f;
	const FRotator LocalAccel(
		-PitchInput * PitchAccel * Scale,					// throttle: nose down (front flip), brake: nose up (back flip)
		(bRollMode ? 0.0f : SteerInput * YawAccel) * Scale,
		(bRollMode ? SteerInput * RollAccel : 0.0f) * Scale);

	if (bAnyInput)
	{
		FVector Axis;
		float AngleRad;
		FQuat(LocalAccel).ToAxisAndAngle(Axis, AngleRad);
		const FVector WorldAxis = GetActorQuat().RotateVector(Axis);
		Body->AddTorqueInRadians(WorldAxis * (AngleRad / Scale), NAME_None, true);
		return;
	}

	// no input for a moment: level the car out for the landing (arcade only; simulation keeps real physics)
	if (DrivingSettings.DrivingModel == EURDrivingModel::Arcade && AirControlIdle > 0.25f)
	{
		const FQuat Fix = FQuat::FindBetweenNormals(GetActorUpVector(), FVector::UpVector);
		FVector Axis;
		float AngleRad;
		Fix.ToAxisAndAngle(Axis, AngleRad);
		if (AngleRad > FMath::DegreesToRadians(2.0f) && AngleRad < FMath::DegreesToRadians(100.0f))
		{
			const FVector Spin = Body->GetPhysicsAngularVelocityInRadians();
			const FVector SpinTowards = Axis * FVector::DotProduct(Spin, Axis);
			// spring towards level, damped along the correction axis
			Body->AddTorqueInRadians(Axis * AngleRad * 9.0f - SpinTowards * 3.5f, NAME_None, true);
		}
	}
}

void AUltimateRacingV2Pawn::Steering(const FInputActionValue& Value)
{
	// route the input
	DoSteering(Value.Get<float>());
}

void AUltimateRacingV2Pawn::Throttle(const FInputActionValue& Value)
{
	// route the input
	DoThrottle(Value.Get<float>());
}

void AUltimateRacingV2Pawn::Brake(const FInputActionValue& Value)
{
	// route the input
	DoBrake(Value.Get<float>());
}

void AUltimateRacingV2Pawn::StartBrake(const FInputActionValue& Value)
{
	// route the input
	DoBrakeStart();
}

void AUltimateRacingV2Pawn::StopBrake(const FInputActionValue& Value)
{
	// route the input
	DoBrakeStop();
}

void AUltimateRacingV2Pawn::StartHandbrake(const FInputActionValue& Value)
{
	// route the input
	DoHandbrakeStart();
}

void AUltimateRacingV2Pawn::StopHandbrake(const FInputActionValue& Value)
{
	// route the input
	DoHandbrakeStop();
}

void AUltimateRacingV2Pawn::LookAround(const FInputActionValue& Value)
{
	// route the input
	DoLookAround(Value.Get<float>());
}

void AUltimateRacingV2Pawn::ToggleCamera(const FInputActionValue& Value)
{
	// route the input
	DoToggleCamera();
}

void AUltimateRacingV2Pawn::ResetVehicle(const FInputActionValue& Value)
{
	// route the input
	DoResetVehicle();
}

// The template pushed inputs straight into Chaos. Ultimate Racing stores the raw values and runs them through
// the driving model in UpdateVehicleInputs() every frame, so throttle and brake can be combined and assists applied.

void AUltimateRacingV2Pawn::DoSteering(float SteeringValue)
{
	PlayerSteering = FMath::Clamp(SteeringValue, -1.0f, 1.0f);
}

void AUltimateRacingV2Pawn::DoThrottle(float ThrottleValue)
{
	PlayerThrottle = FMath::Clamp(ThrottleValue, 0.0f, 1.0f);
}

void AUltimateRacingV2Pawn::DoBrake(float BrakeValue)
{
	PlayerBrake = FMath::Clamp(BrakeValue, 0.0f, 1.0f);
}

void AUltimateRacingV2Pawn::DoBrakeStart()
{
	// brake lights are driven from the applied brake input in UpdateVehicleInputs
}

void AUltimateRacingV2Pawn::DoBrakeStop()
{
	// reset brake input to zero
	PlayerBrake = 0.0f;
}

void AUltimateRacingV2Pawn::DoHandbrakeStart()
{
	bPlayerHandbrake = true;
}

void AUltimateRacingV2Pawn::DoHandbrakeStop()
{
	bPlayerHandbrake = false;
}

void AUltimateRacingV2Pawn::DoLookAround(float YawDelta)
{
	// rotate the spring arm
	BackSpringArm->AddLocalRotation(FRotator(0.0f, YawDelta, 0.0f));

	CameraLookYaw = FMath::Clamp(CameraLookYaw + YawDelta, -170.0f, 170.0f);
}

void AUltimateRacingV2Pawn::DoToggleCamera()
{
	// Ultimate Racing camera manager: cycle chase / cockpit / hood / bumper / cinematic
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AURPlayerCameraManager* CameraManager = Cast<AURPlayerCameraManager>(PC->PlayerCameraManager))
		{
			CameraManager->CycleCameraMode();
			return;
		}
	}

	// template fallback: toggle the active camera flag
	bFrontCameraActive = !bFrontCameraActive;

	FrontCamera->SetActive(bFrontCameraActive);
	BackCamera->SetActive(!bFrontCameraActive);
}

void AUltimateRacingV2Pawn::DoResetVehicle()
{
	// prefer resetting onto the racing surface when a track is nearby
	if (const AURRaceTrack* Track = AURRaceTrack::FindTrack(this))
	{
		FTransform TrackTransform;
		if (Track->GetResetTransform(GetActorLocation(), TrackTransform))
		{
			TeleportVehicle(TrackTransform);
			return;
		}
	}

	// reset to a location slightly above our current one
	FVector ResetLocation = GetActorLocation() + FVector(0.0f, 0.0f, 50.0f);

	// reset to our yaw. Ignore pitch and roll
	FRotator ResetRotation = GetActorRotation();
	ResetRotation.Pitch = 0.0f;
	ResetRotation.Roll = 0.0f;

	TeleportVehicle(FTransform(ResetRotation, ResetLocation, FVector::OneVector));
}

void AUltimateRacingV2Pawn::FlippedCheck()
{
	// check the difference in angle between the mesh's up vector and world up
	const float UpDot = FVector::DotProduct(FVector::UpVector, GetMesh()->GetUpVector());

	// Ultimate Racing: also lying on its side (or beached with the wheels off the ground) and not moving
	int32 Contacts = 0;
	for (int32 Index = 0; Index < ChaosVehicleMovement->Wheels.Num(); ++Index)
	{
		Contacts += ChaosVehicleMovement->GetWheelState(Index).bInContact ? 1 : 0;
	}
	const bool bBeached = UpDot < 0.5f && Contacts < 2 && GetVelocity().Size() < 300.0f;

	if (UpDot < FlipCheckMinDot || bBeached)
	{
		// is this the second time we've checked that the vehicle is still flipped?
		if (bPreviousFlipCheck)
		{
			// reset the vehicle to upright
			DoResetVehicle();
		}

		// set the flipped check flag so the next check resets the car
		bPreviousFlipCheck = true;

	} else {

		// we're upright. reset the flipped check flag
		bPreviousFlipCheck = false;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Ultimate Racing V2
// ---------------------------------------------------------------------------------------------------------------

void AUltimateRacingV2Pawn::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AUltimateRacingV2Pawn, VehicleId);
	DOREPLIFETIME(AUltimateRacingV2Pawn, Customization);
}

void AUltimateRacingV2Pawn::OnRep_VehicleSetup()
{
	// initial replication arrives before BeginPlay, which applies everything itself
	if (HasActorBegunPlay())
	{
		ApplyVehicleSetup();
	}
}

void AUltimateRacingV2Pawn::SetCustomization(const FURVehicleCustomization& NewCustomization)
{
	Customization = NewCustomization;
	FURUpgrades::Sanitize(Customization);
	if (HasActorBegunPlay())
	{
		ApplyVehicleSetup();
	}
}

void AUltimateRacingV2Pawn::ApplyVehicleSetup()
{
	if (const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpec(VehicleId))
	{
		ApplyVehicleSpec(FURUpgrades::ApplyToSpec(*Spec, Customization));
		// driving settings adjust downforce/grip on top of the spec, so re-apply them after a spec change
		if (HasActorBegunPlay())
		{
			ApplyDrivingSettings(DrivingSettings);
		}
	}
	else if (!VehicleId.IsNone())
	{
		UE_LOG(LogUltimateRacingV2, Warning, TEXT("%s: vehicle id '%s' not found in the catalog, keeping Blueprint tuning"), *GetName(), *VehicleId.ToString());
	}
	ApplyVisualCustomization();
}

void AUltimateRacingV2Pawn::ApplyVisualCustomization()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpec(VehicleId);
	const FLinearColor Paint = FURUpgrades::ResolvePaint(Spec, Customization);
	const bool bPaint = !Paint.Equals(FLinearColor::Black, 0.0001f);
	const TConstArrayView<FURPaintOption> Rims = FURUpgrades::GetRimPalette();
	const bool bRims = Customization.RimStyle > 0 && Customization.RimStyle < Rims.Num();
	ApplySpoiler();

	static const FName PaintParam(TEXT("Paint Tint"));
	static const FName MetallicParam(TEXT("MetalPaintMetallic"));
	static const FName RimParam(TEXT("BaseColor1"));
	const float Metallic = Customization.PaintFinish == 1 ? 1.0f : (Customization.PaintFinish == 2 ? 0.0f : 0.35f);

	// Slots already overridden are dynamic instances; when the customization goes back to factory (e.g. leaving the paint
	// shop without buying) they are reset to the captured template values instead of keeping the last preview.
	TArray<UMeshComponent*> Meshes;
	GetComponents<UMeshComponent>(Meshes);
	for (UMeshComponent* MeshComp : Meshes)
	{
		for (int32 Index = 0; Index < MeshComp->GetNumMaterials(); ++Index)
		{
			UMaterialInterface* Material = MeshComp->GetMaterial(Index);
			if (!Material)
			{
				continue;
			}
			FLinearColor Unused;
			const bool bIsBody = Material->GetVectorParameterValue(FHashedMaterialParameterInfo(PaintParam), Unused);
			const bool bIsRim = Material->GetVectorParameterValue(FHashedMaterialParameterInfo(RimParam), Unused);
			const bool bOverride = (bIsBody && bPaint) || (bIsRim && bRims);
			UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Material);
			if (!bOverride)
			{
				// back to factory: put the template material back if this slot was overridden earlier
				if (MID)
				{
					for (const FOriginalMaterial& Original : OriginalMaterials)
					{
						if (Original.Component.Get() == MeshComp && Original.Slot == Index && Original.Material.IsValid())
						{
							MeshComp->SetMaterial(Index, Original.Material.Get());
							break;
						}
					}
				}
				continue;
			}
			if (!MID)
			{
				OriginalMaterials.Add({ MeshComp, Index, Material });
				MID = MeshComp->CreateDynamicMaterialInstance(Index, Material);
			}
			if (!MID)
			{
				continue;
			}
			if (bIsBody && bPaint)
			{
				MID->SetVectorParameterValue(PaintParam, Paint);
				MID->SetScalarParameterValue(MetallicParam, Metallic);
			}
			if (bIsRim && bRims)
			{
				MID->SetVectorParameterValue(RimParam, Rims[Customization.RimStyle].Color);
			}
		}
	}
}

int32 AUltimateRacingV2Pawn::GetSpoilerPartCount() const
{
	return SpoilerParts ? SpoilerParts->GetInstanceCount() : 0;
}

void AUltimateRacingV2Pawn::ApplySpoiler()
{
	const int32 Style = FMath::Clamp(Customization.SpoilerStyle, 0, FURUpgrades::NumSpoilers - 1);
	if (Style == BuiltSpoilerStyle)
	{
		return;
	}
	BuiltSpoilerStyle = Style;
	if (SpoilerParts)
	{
		SpoilerParts->DestroyComponent();
		SpoilerParts = nullptr;
	}
	if (Style == 0)
	{
		return;
	}

	// Find the body geometry to fit the parts to. The Offroad body is its own static mesh component;
	// the SportsCar body is skinned, and its skeletal mesh reports placeholder bounds, so the matching
	// static mesh of the same body supplies the real dimensions (mesh space: X forward, Z up).
	USceneComponent* AttachTo = nullptr;
	FBox Box(ForceInit);
	TArray<UStaticMeshComponent*> Statics;
	GetComponents<UStaticMeshComponent>(Statics);
	for (UStaticMeshComponent* Comp : Statics)
	{
		if (Comp && Comp->GetStaticMesh() && Comp->GetStaticMesh()->GetName().Contains(TEXT("Body")))
		{
			AttachTo = Comp;
			Box = Comp->GetStaticMesh()->GetBoundingBox();
			break;
		}
	}
	if (!AttachTo)
	{
		USkeletalMeshComponent* Body = GetMesh();
		const USkeletalMesh* BodyAsset = Body ? Body->GetSkeletalMeshAsset() : nullptr;
		if (BodyAsset && BodyAsset->GetName().Contains(TEXT("SportsCar")))
		{
			if (const UStaticMesh* Reference = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SportsCar/SM_SportsCar.SM_SportsCar")))
			{
				AttachTo = Body;
				Box = Reference->GetBoundingBox();
			}
		}
		else if (BodyAsset && BodyAsset->GetImportedBounds().GetBox().GetSize().X > 100.0f)
		{
			AttachTo = Body;
			Box = BodyAsset->GetImportedBounds().GetBox();
		}
	}
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!AttachTo || !Box.IsValid || !Cube || !BaseMaterial)
	{
		UE_LOG(LogUltimateRacingV2, Warning, TEXT("%s: no body geometry to fit aero parts to"), *GetName());
		return;
	}

	SpoilerParts = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
	SpoilerParts->SetStaticMesh(Cube);
	SpoilerParts->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpoilerParts->SetGenerateOverlapEvents(false);
	SpoilerParts->SetCanEverAffectNavigation(false);
	SpoilerParts->SetupAttachment(AttachTo);
	SpoilerParts->RegisterComponent();
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, SpoilerParts);
	MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.012f, 0.012f, 0.014f)); // carbon
	SpoilerParts->SetMaterial(0, MID);

	const FVector Size = Box.GetSize();
	const FVector Mid = Box.GetCenter();
	// the engine cube is 100 cm on each side, centred on its origin
	auto AddBox = [this](const FVector& Centre, const FVector& Dimensions, float PitchDeg)
	{
		SpoilerParts->AddInstance(FTransform(FRotator(PitchDeg, 0.0f, 0.0f), Centre, Dimensions / 100.0f));
	};

	// 1+: front splitter, a thin blade under the nose that sticks out a little
	AddBox(FVector(Box.Max.X - 16.0f, Mid.Y, Box.Min.Z + 2.0f), FVector(36.0f, Size.Y * 0.86f, 2.5f), 0.0f);
	if (Style >= 2)
	{
		// side skirts between the wheel arches
		for (const float Side : { -1.0f, 1.0f })
		{
			AddBox(FVector(Mid.X - Size.X * 0.03f, Mid.Y + Side * (Size.Y * 0.5f - 3.0f), Box.Min.Z + 5.0f), FVector(Size.X * 0.36f, 6.0f, 9.0f), 0.0f);
		}
	}
	if (Style >= 3)
	{
		// rear diffuser: an angled floor panel with four strakes
		AddBox(FVector(Box.Min.X + 22.0f, Mid.Y, Box.Min.Z + 6.0f), FVector(44.0f, Size.Y * 0.7f, 2.0f), -12.0f);
		for (int32 Fin = 0; Fin < 4; ++Fin)
		{
			const float Y = Mid.Y + (Fin - 1.5f) * Size.Y * 0.18f;
			AddBox(FVector(Box.Min.X + 20.0f, Y, Box.Min.Z + 10.0f), FVector(38.0f, 2.0f, 12.0f), -12.0f);
		}
	}
}

void AUltimateRacingV2Pawn::ApplyVehicleSpec(const FURVehicleSpec& Spec)
{
	if (!Spec.IsValid())
	{
		UE_LOG(LogUltimateRacingV2, Warning, TEXT("%s: refusing to apply invalid vehicle spec '%s'"), *GetName(), *Spec.Id.ToString());
		return;
	}

	ActiveSpec = Spec;
	bHasSpec = true;
	VehicleId = Spec.Id;
	SoundCylinders = FUREngineSynth::GuessCylinders(Spec.DisplayName + TEXT(" ") + Spec.Id.ToString(), static_cast<uint8>(Spec.VehicleClass), Spec.MaxRPM);

	UChaosWheeledVehicleMovementComponent* Movement = ChaosVehicleMovement;

	// chassis & aero
	Movement->Mass = Spec.MassKg;
	Movement->DragCoefficient = Spec.DragCoefficient;
	Movement->DownforceCoefficient = Spec.DownforceCoefficient;
	if (Spec.bOverrideCenterOfMass)
	{
		Movement->bEnableCenterOfMassOverride = true;
		Movement->CenterOfMassOverride = Spec.CenterOfMassOffset;
	}

	// engine (the torque curve shape from the Blueprint is kept and scaled by MaxTorque)
	// Chaos samples the curve at absolute rpm up to MaxRPM. The template curve was authored for its own redline,
	// so a car revving higher ran out of torque before the upshift point (ChangeUpRPM) and stayed in 1st gear.
	// Stretch the curve so its last key sits on this car's redline.
	// The Blueprint may point at a shared curve asset (ExternalCurve): copy its keys into this car's own curve data
	// and never edit the asset, otherwise every car would end up with the last spawned car's redline.
	FRuntimeFloatCurve& RuntimeCurve = Movement->EngineSetup.TorqueCurve;
	if (TemplateTorqueKeys.Num() == 0)
	{
		if (const FRichCurve* Source = RuntimeCurve.GetRichCurveConst())
		{
			TemplateTorqueKeys = Source->GetConstRefOfKeys();
		}
	}
	RuntimeCurve.ExternalCurve = nullptr;
	if (FRichCurve* TorqueCurve = RuntimeCurve.GetRichCurve())
	{
		const float TemplateRedline = TemplateTorqueKeys.Num() > 1 ? TemplateTorqueKeys.Last().Time : 0.0f;
		if (TemplateRedline > 1000.0f)
		{
			const float Stretch = Spec.MaxRPM / TemplateRedline;
			TArray<FRichCurveKey> Keys = TemplateTorqueKeys;
			for (FRichCurveKey& Key : Keys)
			{
				Key.Time *= Stretch;
				Key.ArriveTangent /= Stretch;
				Key.LeaveTangent /= Stretch;
			}
			TorqueCurve->SetKeys(Keys);
			UE_LOG(LogUltimateRacingV2, Verbose, TEXT("%s: torque curve stretched %.0f -> %.0f rpm"), *GetName(), TemplateRedline, Spec.MaxRPM);
		}
	}
	Movement->EngineSetup.MaxTorque = Spec.MaxTorqueNm;
	Movement->EngineSetup.MaxRPM = Spec.MaxRPM;
	Movement->EngineSetup.EngineIdleRPM = Spec.IdleRPM;
	Movement->EngineSetup.EngineBrakeEffect = Spec.EngineBrakeEffect;
	Movement->EngineSetup.EngineRevUpMOI = Spec.EngineRevUpMOI;
	Movement->EngineSetup.EngineRevDownRate = Spec.EngineRevDownRate;

	// transmission
	Movement->TransmissionSetup.ForwardGearRatios = Spec.GearRatios;
	Movement->TransmissionSetup.ReverseGearRatios = { Spec.ReverseRatio };
	Movement->TransmissionSetup.FinalRatio = Spec.FinalDrive;
	Movement->TransmissionSetup.GearChangeTime = Spec.ShiftTime;
	Movement->TransmissionSetup.ChangeUpRPM = Spec.MaxRPM * 0.92f;
	Movement->TransmissionSetup.ChangeDownRPM = FMath::Max(Spec.IdleRPM * 1.6f, Spec.MaxRPM * 0.42f);

	// drivetrain
	switch (Spec.Drivetrain)
	{
	case EURDrivetrain::FWD: Movement->DifferentialSetup.DifferentialType = EVehicleDifferential::FrontWheelDrive; break;
	case EURDrivetrain::AWD: Movement->DifferentialSetup.DifferentialType = EVehicleDifferential::AllWheelDrive; break;
	default:                 Movement->DifferentialSetup.DifferentialType = EVehicleDifferential::RearWheelDrive; break;
	}
	Movement->DifferentialSetup.FrontRearSplit = Spec.FrontRearSplit;

	// rebuild the simulation so engine, gearbox, differential and mass take effect
	// The off-road body is a separate collision mesh ("Chassis") welded to the simulated skeletal mesh. Rebuilding the
	// vehicle while that weld is live left the off-road cars with a broken simulation (thousands of km/h, flung off the
	// map, measured). Take attached collision off for the rebuild and put it back afterwards; the sports body has none.
	{
		TArray<UStaticMeshComponent*> Attached;
		GetComponents<UStaticMeshComponent>(Attached);
		TArray<TPair<UStaticMeshComponent*, ECollisionEnabled::Type>> Restore;
		for (UStaticMeshComponent* Component : Attached)
		{
			if (Component && Component != SpoilerParts && Component->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
			{
				Restore.Emplace(Component, Component->GetCollisionEnabled());
				Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
		}
		Movement->RecreatePhysicsState();
		for (const TPair<UStaticMeshComponent*, ECollisionEnabled::Type>& Entry : Restore)
		{
			Entry.Key->SetCollisionEnabled(Entry.Value);
		}
	}

	// per-wheel settings live on the physics thread and must be applied after the rebuild
	for (int32 WheelIndex = 0; WheelIndex < Movement->Wheels.Num(); ++WheelIndex)
	{
		const UChaosVehicleWheel* Wheel = Movement->Wheels[WheelIndex];
		if (!Wheel)
		{
			continue;
		}

		const bool bFront = Wheel->AxleType == EAxleType::Front;
		Movement->SetWheelMaxBrakeTorque(WheelIndex, Spec.BrakeTorque * (bFront ? 1.0f : 0.75f));
		Movement->SetWheelHandbrakeTorque(WheelIndex, Spec.HandbrakeTorque);

		if (Wheel->bAffectedBySteering)
		{
			Movement->SetWheelMaxSteerAngle(WheelIndex, Spec.MaxSteerAngle);
		}

		if (Spec.bOverrideSuspension)
		{
			Movement->SetSuspensionParams(Spec.SpringRate, Spec.SuspensionDamping, Spec.SpringPreload, Spec.SuspensionMaxRaise, Spec.SuspensionMaxDrop, WheelIndex);
		}
	}

	bGripReducedForDrift = false;

	UE_LOG(LogUltimateRacingV2, Log, TEXT("%s: applied vehicle spec '%s' (%s), %.0f Nm, %d gears, %.0f kg, %s"),
		*GetName(), *Spec.Id.ToString(), *Spec.DisplayName, Spec.MaxTorqueNm, Spec.GearRatios.Num(), Spec.MassKg,
		*StaticEnum<EURDrivetrain>()->GetNameStringByValue(static_cast<int64>(Spec.Drivetrain)));
}

void AUltimateRacingV2Pawn::ApplyDrivingSettings(const FURDrivingSettings& Settings)
{
	DrivingSettings = Settings;
	// the game is automatic-only; older saves may still say manual
	DrivingSettings.bAutomaticTransmission = true;

	UChaosWheeledVehicleMovementComponent* Movement = ChaosVehicleMovement;
	Movement->SetUseAutomaticGears(true);

	for (int32 WheelIndex = 0; WheelIndex < Movement->Wheels.Num(); ++WheelIndex)
	{
		Movement->SetABSEnabled(WheelIndex, Settings.bABS);
		Movement->SetTractionControlEnabled(WheelIndex, Settings.bTractionControl);
	}

	const float BaseDownforce = bHasSpec ? ActiveSpec.DownforceCoefficient : Movement->DownforceCoefficient;
	Movement->SetDownforceCoefficient(BaseDownforce + (Settings.DrivingModel == EURDrivingModel::Arcade ? ArcadeExtraDownforce : 0.0f));

	ApplyWheelGrip(bGripReducedForDrift);
}

void AUltimateRacingV2Pawn::ApplyWheelGrip(bool bHandbrakeDrift)
{
	UChaosWheeledVehicleMovementComponent* Movement = ChaosVehicleMovement;
	const float ModelScale = DrivingSettings.DrivingModel == EURDrivingModel::Arcade ? ArcadeGripMultiplier : 1.0f;
	const float DriftScale = bHasSpec ? ActiveSpec.HandbrakeRearGripScale : 0.55f;

	for (int32 WheelIndex = 0; WheelIndex < Movement->Wheels.Num(); ++WheelIndex)
	{
		const UChaosVehicleWheel* Wheel = Movement->Wheels[WheelIndex];
		if (!Wheel)
		{
			continue;
		}

		const bool bRear = Wheel->AxleType == EAxleType::Rear;
		const float BaseGrip = bHasSpec ? (bRear ? ActiveSpec.RearGrip : ActiveSpec.FrontGrip) : Wheel->FrictionForceMultiplier;
		const float Grip = BaseGrip * ModelScale * ((bRear && bHandbrakeDrift) ? DriftScale : 1.0f);

		Movement->SetWheelFrictionMultiplier(WheelIndex, Grip);
	}

	bGripReducedForDrift = bHandbrakeDrift;
}

void AUltimateRacingV2Pawn::UpdateVehicleInputs(float Delta)
{
	// gather inputs from the active source
	FURDriverInputs Source;
	if (bExternalControl)
	{
		Source = ExternalInputs;
	}
	else
	{
		Source.Throttle = PlayerThrottle;
		Source.Brake = PlayerBrake;
		Source.Steering = PlayerSteering * DrivingSettings.SteeringSensitivity;
		Source.bHandbrake = bPlayerHandbrake;
		Source.bBoost = bPlayerBoost;
	}

	// steering smoothing: ramps digital (keyboard) steering, returns to centre faster
	const float TargetSteer = FMath::Clamp(Source.Steering, -1.0f, 1.0f);
	const bool bReturning = FMath::Abs(TargetSteer) < FMath::Abs(SmoothedSteering) || (TargetSteer * SmoothedSteering) < 0.0f;
	// AI drivers already produce smooth analogue steering; only a light rate limit is applied to them
	const float SteerRate = bExternalControl ? 12.0f : (bReturning ? SteeringFallRate : SteeringRiseRate);
	SmoothedSteering = FMath::FInterpConstantTo(SmoothedSteering, TargetSteer, Delta, SteerRate);

	// speed-sensitive steering
	const float ForwardSpeed = ChaosVehicleMovement->GetForwardSpeed();
	const float SpeedKmh = FMath::Abs(ForwardSpeed) * 0.036f;
	float HighSpeedFactor = bHasSpec ? ActiveSpec.HighSpeedSteerFactor : 0.4f;
	if (DrivingSettings.DrivingModel == EURDrivingModel::Simulation)
	{
		HighSpeedFactor = FMath::Lerp(HighSpeedFactor, 1.0f, 0.35f);
	}
	const float SpeedAlpha = FMath::Clamp(SpeedKmh / 200.0f, 0.0f, 1.0f);
	float Steer = SmoothedSteering * FMath::Lerp(1.0f, HighSpeedFactor, FMath::Pow(SpeedAlpha, 1.2f));

	// allow full counter-steer while sliding so drifts can be caught
	if (FMath::Abs(SlipAngleDeg) > 8.0f && (SmoothedSteering * SlipAngleDeg) > 0.0f)
	{
		Steer = SmoothedSteering;
	}

	float AppliedThrottle = Source.Throttle;
	float AppliedBrake = Source.Brake;
	bool bHandbrake = Source.bHandbrake;

	// speed governor: progressively cut power above the car's rated top speed
	if (bHasSpec && ForwardSpeed > 0.0f)
	{
		// boosting may exceed the rated top speed a little
		const float Over = SpeedKmh - ActiveSpec.TopSpeedKmh * (bBoosting ? 1.18f : 1.0f);
		if (Over > 0.0f)
		{
			AppliedThrottle *= FMath::Clamp(1.0f - Over / 4.0f, 0.0f, 1.0f);
		}
	}

	if (bInputLocked)
	{
		AppliedThrottle = 0.0f;
		AppliedBrake = 0.0f;
		bHandbrake = true;
	}

	ChaosVehicleMovement->SetThrottleInput(AppliedThrottle);
	ChaosVehicleMovement->SetBrakeInput(AppliedBrake);
	ChaosVehicleMovement->SetSteeringInput(Steer);
	ChaosVehicleMovement->SetHandbrakeInput(bHandbrake);

	AppliedInputs.Throttle = AppliedThrottle;
	AppliedInputs.Brake = AppliedBrake;
	AppliedInputs.Steering = Steer;
	AppliedInputs.bHandbrake = bHandbrake;

	// handbrake drift: drop rear grip while the handbrake is held (only while actually moving)
	const bool bWantDriftGrip = bHandbrake && !bInputLocked && SpeedKmh > 15.0f;
	if (bWantDriftGrip != bGripReducedForDrift)
	{
		ApplyWheelGrip(bWantDriftGrip);
		if (!bWantDriftGrip)
		{
			DriftAssistCooldown = 0.8f;
		}
	}
	bAppliedHandbrake = bHandbrake;

	// brake lights
	const bool bLights = (AppliedBrake > 0.05f) || (bHandbrake && !bInputLocked);
	if (bLights != bBrakeLightsOn)
	{
		bBrakeLightsOn = bLights;
		BrakeLights(bLights);
	}

	ApplyArcadeAssists(Delta, Steer, bHandbrake);
	UpdateBoost(Delta, Source.Throttle, Source.bBoost);
}

void AUltimateRacingV2Pawn::ApplyArcadeAssists(float Delta, float SteeringInput, bool bHandbrake)
{
	if (DrivingSettings.DrivingModel != EURDrivingModel::Arcade || bInputLocked)
	{
		return;
	}

	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Body->IsSimulatingPhysics() || !ChaosVehicleMovement->IsMovingOnGround())
	{
		return;
	}

	const FVector Velocity = Body->GetPhysicsLinearVelocity();
	const float Speed = Velocity.Size();
	if (Speed < 300.0f)
	{
		return;
	}

	const FVector Forward = GetActorForwardVector();
	const FVector Right = GetActorRightVector();
	const FVector Up = GetActorUpVector();

	const bool bDrifting = bHandbrake || DriftAssistCooldown > 0.0f;

	// lateral grip assist: bleed off sideways velocity
	if (!bDrifting)
	{
		const float Lateral = FVector::DotProduct(Velocity, Right);
		const float Removal = FMath::Clamp(ArcadeLateralGrip * Delta, 0.0f, 0.5f);
		Body->AddImpulse(-Right * Lateral * Removal, NAME_None, true);
	}
	else if (AppliedInputs.Throttle > 0.4f)
	{
		// arcade drift: on the throttle a slide keeps its speed instead of scrubbing it off, so drifts can be held
		const float SlideAmount = FMath::Clamp((FMath::Abs(SlipAngleDeg) - 12.0f) / 25.0f, 0.0f, 1.0f);
		if (SlideAmount > 0.0f)
		{
			const FVector Along = FVector::VectorPlaneProject(Velocity, Up).GetSafeNormal();
			Body->AddForce(Along * 420.0f * SlideAmount * AppliedInputs.Throttle, NAME_None, true);
		}
	}

	// yaw stability: never let the car rotate much faster than the steering asks for
	const FVector AngularVelocity = Body->GetPhysicsAngularVelocityInRadians();
	const float YawRate = FVector::DotProduct(AngularVelocity, Up);
	const float SteerAngle = FMath::DegreesToRadians((bHasSpec ? ActiveSpec.MaxSteerAngle : 40.0f) * SteeringInput);
	const float Wheelbase = FMath::Max(LocalBounds.GetSize().X * 0.6f, 200.0f);
	const float DesiredYawRate = FMath::Abs(FVector::DotProduct(Velocity, Forward) / Wheelbase * FMath::Tan(SteerAngle));
	const float Allowance = bDrifting ? 1.2f : 0.15f;
	const float Excess = FMath::Abs(YawRate) - (DesiredYawRate + Allowance);

	if (Excess > 0.0f)
	{
		const float Correction = FMath::Sign(YawRate) * Excess * FMath::Clamp(ArcadeYawStability * Delta, 0.0f, 1.0f);
		Body->SetPhysicsAngularVelocityInRadians(AngularVelocity - Up * Correction);
	}
}

void AUltimateRacingV2Pawn::SetExternalControl(bool bEnabled)
{
	bExternalControl = bEnabled;

	if (bEnabled)
	{
		// AI drivers use a fixed, stable configuration independent of the player's preferences
		if (SettingsChangedHandle.IsValid())
		{
			if (UURSettingsSubsystem* Settings = UURSettingsSubsystem::Get(this))
			{
				Settings->OnDrivingSettingsChanged.Remove(SettingsChangedHandle);
			}
			SettingsChangedHandle.Reset();
		}

		FURDrivingSettings AISettings;
		AISettings.DrivingModel = EURDrivingModel::Arcade;
		AISettings.bAutomaticTransmission = true;
		AISettings.bABS = true;
		AISettings.bTractionControl = true;
		ApplyDrivingSettings(AISettings);
	}
	else
	{
		ExternalInputs = FURDriverInputs();
		if (UURSettingsSubsystem* Settings = UURSettingsSubsystem::Get(this))
		{
			if (!SettingsChangedHandle.IsValid())
			{
				SettingsChangedHandle = Settings->OnDrivingSettingsChanged.AddUObject(this, &AUltimateRacingV2Pawn::HandleDrivingSettingsChanged);
			}
			ApplyDrivingSettings(Settings->GetDriving());
		}
	}
}

void AUltimateRacingV2Pawn::SetInputLocked(bool bLocked)
{
	bInputLocked = bLocked;
}

void AUltimateRacingV2Pawn::TeleportVehicle(const FTransform& NewTransform)
{
	SetActorTransform(NewTransform, false, nullptr, ETeleportType::TeleportPhysics);

	GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);

	SmoothedSteering = 0.0f;
	CameraLookYaw = 0.0f;
	++TeleportCount;
	// a reset mid-jump is not a landing
	bAirborne = false;
	NoContactTime = 0.0f;
}

// The game uses automatic gears only. These stay as no-ops so nothing (old bindings, Blueprints) can switch to manual.
void AUltimateRacingV2Pawn::ShiftUp()
{
}

void AUltimateRacingV2Pawn::ShiftDown()
{
}

void AUltimateRacingV2Pawn::ToggleTransmission()
{
}

void AUltimateRacingV2Pawn::ToggleABS()
{
	DrivingSettings.bABS = !DrivingSettings.bABS;
	CommitDrivingSettings(DrivingSettings.bABS ? TEXT("ABS ON") : TEXT("ABS OFF"));
}

void AUltimateRacingV2Pawn::ToggleTractionControl()
{
	DrivingSettings.bTractionControl = !DrivingSettings.bTractionControl;
	CommitDrivingSettings(DrivingSettings.bTractionControl ? TEXT("TRACTION CONTROL ON") : TEXT("TRACTION CONTROL OFF"));
}

void AUltimateRacingV2Pawn::ToggleDrivingModel()
{
	DrivingSettings.DrivingModel = DrivingSettings.DrivingModel == EURDrivingModel::Arcade ? EURDrivingModel::Simulation : EURDrivingModel::Arcade;
	CommitDrivingSettings(DrivingSettings.DrivingModel == EURDrivingModel::Arcade ? TEXT("ARCADE HANDLING") : TEXT("SIMULATION HANDLING"));
}

void AUltimateRacingV2Pawn::CommitDrivingSettings(const FString& Notification)
{
	if (UURSettingsSubsystem* Settings = UURSettingsSubsystem::Get(this); Settings && !bExternalControl)
	{
		// broadcasts back into HandleDrivingSettingsChanged and saves to disk
		Settings->SetDriving(DrivingSettings);
	}
	else
	{
		ApplyDrivingSettings(DrivingSettings);
	}

	OnNotification.Broadcast(Notification);
}

void AUltimateRacingV2Pawn::HandleDrivingSettingsChanged(const FURDrivingSettings& NewSettings)
{
	if (!bExternalControl)
	{
		ApplyDrivingSettings(NewSettings);
	}
}

float AUltimateRacingV2Pawn::GetSpeedKmh() const
{
	return FMath::Abs(ChaosVehicleMovement->GetForwardSpeed()) * 0.036f;
}

float AUltimateRacingV2Pawn::GetEngineRPM() const
{
	return ChaosVehicleMovement->GetEngineRotationSpeed();
}

float AUltimateRacingV2Pawn::GetMaxEngineRPM() const
{
	return FMath::Max(ChaosVehicleMovement->GetEngineMaxRotationSpeed(), 1000.0f);
}

int32 AUltimateRacingV2Pawn::GetCurrentGear() const
{
	return ChaosVehicleMovement->GetCurrentGear();
}

int32 AUltimateRacingV2Pawn::GetNumForwardGears() const
{
	return FMath::Max(ChaosVehicleMovement->TransmissionSetup.ForwardGearRatios.Num(), 1);
}

FString AUltimateRacingV2Pawn::GetDriverDisplayName() const
{
	if (!DriverName.IsEmpty())
	{
		return DriverName;
	}
	if (const APlayerState* PS = GetPlayerState())
	{
		return PS->GetPlayerName();
	}
	return TEXT("Driver");
}

FVector AUltimateRacingV2Pawn::GetCockpitCameraOffset() const
{
	if (bHasSpec && !ActiveSpec.CockpitOffset.IsNearlyZero())
	{
		return ActiveSpec.CockpitOffset;
	}

	// the template's front camera mount is the driver's eye point
	return FrontSpringArm->GetRelativeLocation();
}

#undef LOCTEXT_NAMESPACE
