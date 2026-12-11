// Ultimate Racing V2 - driving camera system.

#include "Camera/URPlayerCameraManager.h"
#include "UltimateRacingV2Pawn.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Core/URSettingsSubsystem.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

AURPlayerCameraManager::AURPlayerCameraManager()
{
	ViewPitchMin = -80.0f;
	ViewPitchMax = 80.0f;
}

void AURPlayerCameraManager::BeginPlay()
{
	Super::BeginPlay();

	if (const UURSettingsSubsystem* Settings = UURSettingsSubsystem::Get(this))
	{
		CameraMode = Settings->GetDriving().CameraMode;
		BaseFOV = Settings->GetDriving().CameraFOV;
	}
	if (CameraMode >= EURCameraMode::MAX)
	{
		CameraMode = EURCameraMode::Chase;
	}
}

FString AURPlayerCameraManager::GetCameraModeName(EURCameraMode Mode)
{
	switch (Mode)
	{
	case EURCameraMode::Chase:     return TEXT("CHASE CAMERA");
	case EURCameraMode::Cockpit:   return TEXT("COCKPIT CAMERA");
	case EURCameraMode::Hood:      return TEXT("HOOD CAMERA");
	case EURCameraMode::Bumper:    return TEXT("BUMPER CAMERA");
	case EURCameraMode::Cinematic: return TEXT("CINEMATIC CAMERA");
	default:                       return TEXT("CAMERA");
	}
}

void AURPlayerCameraManager::CycleCameraMode()
{
	const int32 Next = (static_cast<int32>(CameraMode) + 1) % static_cast<int32>(EURCameraMode::MAX);
	SetCameraMode(static_cast<EURCameraMode>(Next), true);
}

void AURPlayerCameraManager::SetCameraMode(EURCameraMode NewMode, bool bBlend)
{
	if (NewMode == CameraMode || NewMode >= EURCameraMode::MAX)
	{
		return;
	}

	// blend from whatever is currently on screen
	if (bBlend && bHasLastView && NewMode != EURCameraMode::Cinematic && CameraMode != EURCameraMode::Cinematic)
	{
		BlendFromView = LastView;
		BlendAlpha = 0.0f;
	}
	else
	{
		BlendAlpha = 1.0f;
	}

	CameraMode = NewMode;
	bMountedInitialized = false;
	bCinematicValid = false;

	PersistSettings();
}

void AURPlayerCameraManager::AdjustBaseFOV(float Delta)
{
	BaseFOV = FMath::Clamp(BaseFOV + Delta, 60.0f, 120.0f);
	PersistSettings();
}

void AURPlayerCameraManager::PersistSettings() const
{
	if (UURSettingsSubsystem* Settings = UURSettingsSubsystem::Get(this))
	{
		FURDrivingSettings Driving = Settings->GetDriving();
		Driving.CameraMode = CameraMode;
		Driving.CameraFOV = BaseFOV;
		Settings->SetDriving(Driving);
	}
}

void AURPlayerCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(OutVT.Target);
	if (!Vehicle || (CameraStyle != NAME_None && CameraStyle != NAME_Default))
	{
		Super::UpdateViewTarget(OutVT, DeltaTime);
		bHasLastView = false;
		return;
	}

	// a new vehicle (respawn / restart) or a teleport (car reset) snaps the camera instead of gliding across the jump
	if (LastTarget.Get() != Vehicle || LastTeleportCount != Vehicle->GetTeleportCount())
	{
		LastTarget = Vehicle;
		LastTeleportCount = Vehicle->GetTeleportCount();
		bChaseInitialized = false;
		bMountedInitialized = false;
		bCinematicValid = false;
		BlendAlpha = 1.0f;
	}

	FMinimalViewInfo View = ComputeVehicleView(Vehicle, CameraMode, DeltaTime);

	// smooth transition between modes (eased)
	if (BlendAlpha < 1.0f)
	{
		BlendAlpha = FMath::Min(1.0f, BlendAlpha + DeltaTime / FMath::Max(BlendTime, 0.01f));
		const float Ease = FMath::InterpEaseInOut(0.0f, 1.0f, BlendAlpha, 2.0f);
		View.Location = FMath::Lerp(BlendFromView.Location, View.Location, Ease);
		View.Rotation = FQuat::Slerp(BlendFromView.Rotation.Quaternion(), View.Rotation.Quaternion(), Ease).Rotator();
		View.FOV = FMath::Lerp(BlendFromView.FOV, View.FOV, Ease);
	}

	LastView = View;
	bHasLastView = true;

	OutVT.POV = View;
}

FMinimalViewInfo AURPlayerCameraManager::ComputeVehicleView(AUltimateRacingV2Pawn* Vehicle, EURCameraMode Mode, float DeltaTime)
{
	switch (Mode)
	{
	case EURCameraMode::Cockpit:
	case EURCameraMode::Hood:
	case EURCameraMode::Bumper:
		return ComputeMountedView(Vehicle, Mode, DeltaTime);
	case EURCameraMode::Cinematic:
		return ComputeCinematicView(Vehicle, DeltaTime);
	default:
		return ComputeChaseView(Vehicle, DeltaTime);
	}
}

FMinimalViewInfo AURPlayerCameraManager::ComputeChaseView(AUltimateRacingV2Pawn* Vehicle, float DeltaTime)
{
	const FURVehicleSpec& Spec = Vehicle->GetVehicleSpec();
	const float BaseDistance = Vehicle->HasVehicleSpec() ? Spec.ChaseDistance : 650.0f;
	const float Height = Vehicle->HasVehicleSpec() ? Spec.ChaseHeight : 190.0f;

	const FVector VehicleLocation = Vehicle->GetActorLocation();
	const FVector Velocity = Vehicle->GetVelocity();
	const float Speed = Velocity.Size();
	const float SpeedAlpha = FMath::Clamp(Vehicle->GetSpeedKmh() / FMath::Max(Vehicle->GetTopSpeedKmh(), 100.0f), 0.0f, 1.0f);

	// follow the direction of travel when moving forward quickly, otherwise the car's heading
	FRotator DesiredRotation = Vehicle->GetActorRotation();
	const float ForwardSpeed = FVector::DotProduct(Velocity, Vehicle->GetActorForwardVector());
	if (ForwardSpeed > 800.0f)
	{
		const FRotator VelocityRotation = Velocity.GetSafeNormal2D().Rotation();
		// blend between heading and travel direction so drifts show the car's angle
		DesiredRotation.Yaw = VelocityRotation.Yaw + FRotator::NormalizeAxis(DesiredRotation.Yaw - VelocityRotation.Yaw) * 0.35f;
	}
	DesiredRotation.Yaw += Vehicle->GetCameraLookYaw();
	DesiredRotation.Pitch = -9.0f;
	DesiredRotation.Roll = 0.0f;

	if (!bChaseInitialized)
	{
		ChaseRotation = DesiredRotation;
		ChaseDistanceScale = 1.0f;
	}
	else
	{
		ChaseRotation = FMath::RInterpTo(ChaseRotation, DesiredRotation, DeltaTime, ChaseRotationLag);
	}

	// pull back slightly at speed
	ChaseDistanceScale = FMath::FInterpTo(ChaseDistanceScale, 1.0f + SpeedAlpha * 0.18f, DeltaTime, 2.0f);

	const FVector Pivot = VehicleLocation + FVector(0.0f, 0.0f, Height * 0.55f);
	FVector DesiredLocation = Pivot - ChaseRotation.Vector() * BaseDistance * ChaseDistanceScale + FVector(0.0f, 0.0f, Height * 0.45f);

	// keep the camera out of walls and terrain
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(URChaseCamera), false, Vehicle);
	if (GetWorld()->SweepSingleByChannel(Hit, Pivot, DesiredLocation, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(20.0f), Params))
	{
		DesiredLocation = Hit.Location;
	}

	if (!bChaseInitialized)
	{
		ChaseLocation = DesiredLocation;
		bChaseInitialized = true;
	}
	else
	{
		ChaseLocation = FMath::VInterpTo(ChaseLocation, DesiredLocation, DeltaTime, ChaseLocationLag);
	}

	FMinimalViewInfo View;
	View.Location = ChaseLocation;
	View.Rotation = (Pivot + FVector(0.0f, 0.0f, Height * 0.1f) - ChaseLocation).Rotation();
	View.FOV = BaseFOV + SpeedFOVBoost * SpeedAlpha * SpeedAlpha;
	(void)Speed;
	return View;
}

FMinimalViewInfo AURPlayerCameraManager::ComputeMountedView(AUltimateRacingV2Pawn* Vehicle, EURCameraMode Mode, float DeltaTime)
{
	const FBox Bounds = Vehicle->GetLocalVehicleBounds();
	FVector LocalOffset;
	float FOVOffset = 0.0f;
	float RotationSmoothing = 0.0f;

	switch (Mode)
	{
	case EURCameraMode::Cockpit:
		LocalOffset = Vehicle->GetCockpitCameraOffset();
		FOVOffset = -5.0f;
		RotationSmoothing = 14.0f;
		break;
	case EURCameraMode::Hood:
		// just above the roof's leading edge, looking over the bonnet
		LocalOffset = FVector(Bounds.Max.X * 0.12f, 0.0f, Bounds.Max.Z + 12.0f);
		RotationSmoothing = 18.0f;
		break;
	default: // Bumper
		LocalOffset = FVector(Bounds.Max.X + 10.0f, 0.0f, Bounds.Min.Z + 45.0f);
		FOVOffset = 5.0f;
		RotationSmoothing = 0.0f;
		break;
	}

	// the mesh is the root, so actor space == mesh space
	const FTransform VehicleTransform = Vehicle->GetActorTransform();
	FRotator TargetRotation = VehicleTransform.GetRotation().Rotator();
	TargetRotation.Yaw += Vehicle->GetCameraLookYaw();

	if (RotationSmoothing > 0.0f && bMountedInitialized)
	{
		// damp small pitch/roll jitters from the suspension, keep yaw locked to the car
		FRotator Smoothed = FMath::RInterpTo(MountedRotation, TargetRotation, DeltaTime, RotationSmoothing);
		Smoothed.Yaw = TargetRotation.Yaw;
		MountedRotation = Smoothed;
	}
	else
	{
		MountedRotation = TargetRotation;
		bMountedInitialized = true;
	}

	FMinimalViewInfo View;
	View.Location = VehicleTransform.TransformPosition(LocalOffset);
	View.Rotation = MountedRotation;
	const float SpeedAlpha = FMath::Clamp(Vehicle->GetSpeedKmh() / FMath::Max(Vehicle->GetTopSpeedKmh(), 100.0f), 0.0f, 1.0f);
	View.FOV = BaseFOV + FOVOffset + SpeedFOVBoost * 0.5f * SpeedAlpha;
	return View;
}

FMinimalViewInfo AURPlayerCameraManager::ComputeCinematicView(AUltimateRacingV2Pawn* Vehicle, float DeltaTime)
{
	const FVector CarLocation = Vehicle->GetActorLocation();
	const FVector Velocity = Vehicle->GetVelocity();
	const FVector TravelDir = Velocity.Size2D() > 300.0f ? Velocity.GetSafeNormal2D() : Vehicle->GetActorForwardVector().GetSafeNormal2D();

	// pick a new trackside spot ahead of the car once it has driven past / away from the current one
	const FVector ToPoint = CinematicPoint - CarLocation;
	const bool bBehindCar = FVector::DotProduct(ToPoint.GetSafeNormal2D(), TravelDir) < -0.6f;
	if (!bCinematicValid || ToPoint.Size() > 9000.0f || (bBehindCar && ToPoint.Size() > 2500.0f))
	{
		CinematicSide = -CinematicSide;
		const FVector Right = FVector::CrossProduct(FVector::UpVector, TravelDir);
		const float Lead = FMath::Clamp(Velocity.Size() * 2.5f, 2000.0f, 6000.0f);
		FVector Candidate = CarLocation + TravelDir * Lead + Right * (1300.0f * CinematicSide) + FVector(0.0f, 0.0f, 250.0f);

		// rest the camera on the ground if there is any below
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(URCinematicCamera), false, Vehicle);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Candidate + FVector(0, 0, 2000.0f), Candidate - FVector(0, 0, 5000.0f), ECC_Visibility, Params))
		{
			Candidate.Z = Hit.Location.Z + 180.0f;
		}

		CinematicPoint = Candidate;
		bCinematicValid = true;
	}

	FMinimalViewInfo View;
	View.Location = CinematicPoint;
	View.Rotation = (CarLocation + FVector(0, 0, 60.0f) - CinematicPoint).Rotation();

	// zoom to keep the car a similar size on screen
	const float Distance = FVector::Dist(CinematicPoint, CarLocation);
	View.FOV = FMath::Clamp(FMath::RadiansToDegrees(2.0f * FMath::Atan(900.0f / FMath::Max(Distance, 100.0f))), 12.0f, BaseFOV);
	(void)DeltaTime;
	return View;
}
