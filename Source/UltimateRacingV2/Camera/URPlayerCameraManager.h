// Ultimate Racing V2 - driving camera system.

#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "Core/URTypes.h"
#include "URPlayerCameraManager.generated.h"

class AUltimateRacingV2Pawn;

/**
 *  Computes the view for Ultimate Racing vehicles:
 *  Chase (lagged, speed-sensitive distance and FOV, collision-aware), Cockpit, Hood, Bumper and a
 *  trackside Cinematic camera. Switching modes blends smoothly between views.
 *  Non-vehicle view targets fall back to the default camera behaviour.
 */
UCLASS()
class AURPlayerCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:

	AURPlayerCameraManager();

	/** Next camera view (persists to settings) */
	void CycleCameraMode();

	void SetCameraMode(EURCameraMode NewMode, bool bBlend = true);
	EURCameraMode GetCameraMode() const { return CameraMode; }

	/** Base FOV adjustment (persists to settings) */
	void AdjustBaseFOV(float Delta);
	float GetBaseFOV() const { return BaseFOV; }

	static FString GetCameraModeName(EURCameraMode Mode);

protected:

	virtual void BeginPlay() override;
	virtual void UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime) override;

	/** Seconds a camera transition takes */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float BlendTime = 0.45f;

	/** Extra FOV at top speed in chase view */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float SpeedFOVBoost = 12.0f;

	/** Chase yaw follow speed */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float ChaseRotationLag = 5.0f;

	/** Chase position follow speed */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float ChaseLocationLag = 14.0f;

private:

	FMinimalViewInfo ComputeVehicleView(AUltimateRacingV2Pawn* Vehicle, EURCameraMode Mode, float DeltaTime);
	FMinimalViewInfo ComputeChaseView(AUltimateRacingV2Pawn* Vehicle, float DeltaTime);
	FMinimalViewInfo ComputeMountedView(AUltimateRacingV2Pawn* Vehicle, EURCameraMode Mode, float DeltaTime);
	FMinimalViewInfo ComputeCinematicView(AUltimateRacingV2Pawn* Vehicle, float DeltaTime);

	void PersistSettings() const;

	EURCameraMode CameraMode = EURCameraMode::Chase;
	float BaseFOV = 90.0f;

	// chase state
	bool bChaseInitialized = false;
	FRotator ChaseRotation = FRotator::ZeroRotator;
	FVector ChaseLocation = FVector::ZeroVector;
	float ChaseDistanceScale = 1.0f;

	// mounted camera smoothing
	FRotator MountedRotation = FRotator::ZeroRotator;
	bool bMountedInitialized = false;

	// cinematic state
	FVector CinematicPoint = FVector::ZeroVector;
	bool bCinematicValid = false;
	int32 CinematicSide = 1;

	// blending
	FMinimalViewInfo BlendFromView;
	float BlendAlpha = 1.0f;
	FMinimalViewInfo LastView;
	bool bHasLastView = false;
	TWeakObjectPtr<AActor> LastTarget;
	int32 LastTeleportCount = 0;
};
