// Copyright Epic Games, Inc. All Rights Reserved.
// Extended for Ultimate Racing V2: data-driven tuning, driving model, transmission, assists, telemetry.

#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "Core/URTypes.h"
#include "Curves/RichCurve.h"
#include "UltimateRacingV2Pawn.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UChaosWheeledVehicleMovementComponent;
struct FInputActionValue;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnURVehicleNotification, const FString&);
struct FURTrickResult;
DECLARE_MULTICAST_DELEGATE_OneParam(FOnURTrickLanded, const FURTrickResult&);

/**
 *  Vehicle Pawn class
 *  Handles common functionality for all vehicle types,
 *  including input handling and camera management.
 *
 *  Specific vehicle configurations are handled in subclasses.
 *
 *  Ultimate Racing V2 additions:
 *  - Applies an FURVehicleSpec from the vehicle catalog (engine, gearing, mass, grip, brakes, drivetrain...)
 *  - Input pipeline: raw player / AI inputs -> smoothing, speed-sensitive steering, assists -> Chaos
 *  - Automatic & manual transmission, ABS, traction control, Arcade & Simulation driving models
 *  - Handbrake drift (rear grip drop), speed governor, race input lock, track reset
 */
UCLASS(abstract)
class AUltimateRacingV2Pawn : public AWheeledVehiclePawn
{
	GENERATED_BODY()

	/** Spring Arm for the front camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category ="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* FrontSpringArm;

	/** Front Camera component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category ="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FrontCamera;

	/** Spring Arm for the back camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category ="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* BackSpringArm;

	/** Back Camera component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category ="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* BackCamera;

	/** Cast pointer to the Chaos Vehicle movement component */
	TObjectPtr<UChaosWheeledVehicleMovementComponent> ChaosVehicleMovement;

protected:

	/** Steering Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* SteeringAction;

	/** Throttle Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* ThrottleAction;

	/** Brake Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* BrakeAction;

	/** Handbrake Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* HandbrakeAction;

	/** Look Around Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAroundAction;

	/** Toggle Camera Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* ToggleCameraAction;

	/** Reset Vehicle Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* ResetVehicleAction;

	/** Keeps track of which camera is active */
	bool bFrontCameraActive = false;

	/** Keeps track of whether the car is flipped. If this is true for two flip checks, resets the vehicle automatically */
	bool bPreviousFlipCheck = false;

	/** Time between automatic flip checks */
	UPROPERTY(EditAnywhere, Category="Flip Check", meta = (Units = "s"))
	float FlipCheckTime = 3.0f;

	/** Minimum dot product value for the vehicle's up direction that we still consider upright */
	UPROPERTY(EditAnywhere, Category="Flip Check")
	float FlipCheckMinDot = -0.2f;

	/** Flip check timer */
	FTimerHandle FlipCheckTimer;

	// ---------------- Ultimate Racing V2 ----------------

	/** Catalog id of the car this pawn represents. Set before BeginPlay (e.g. deferred spawn). None = keep Blueprint tuning. Replicated so every machine applies the same spec */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_VehicleSetup, Category = "Ultimate Racing", meta = (ExposeOnSpawn = "true"))
	FName VehicleId;

	/** Upgrades + paint of this car (from the owner's profile). Replicated */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, ReplicatedUsing = OnRep_VehicleSetup, Category = "Ultimate Racing")
	FURVehicleCustomization Customization;

	UFUNCTION()
	void OnRep_VehicleSetup();

	/** Applies catalog spec + upgrades (physics) and paint/rims (visual) */
	void ApplyVehicleSetup();
	void ApplyVisualCustomization();
	/** Builds (or removes) the cosmetic carbon aero parts for Customization.SpoilerStyle */
	void ApplySpoiler();

	UPROPERTY(Transient)
	TObjectPtr<class UInstancedStaticMeshComponent> SpoilerParts;
	int32 BuiltSpoilerStyle = 0;

	/** Template materials replaced by paint/rim instances, so the factory look can be put back */
	struct FOriginalMaterial
	{
		TWeakObjectPtr<UMeshComponent> Component;
		int32 Slot = 0;
		TWeakObjectPtr<UMaterialInterface> Material;
	};
	TArray<FOriginalMaterial> OriginalMaterials;

	/** Display name used by the HUD and results */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ultimate Racing")
	FString DriverName;

	/** Keyboard steering ramp speed (input units per second) */
	UPROPERTY(EditAnywhere, Category = "Ultimate Racing|Input")
	float SteeringRiseRate = 4.5f;

	/** Keyboard steering return-to-centre speed */
	UPROPERTY(EditAnywhere, Category = "Ultimate Racing|Input")
	float SteeringFallRate = 6.0f;

	/** Arcade: fraction of sideways velocity removed per second while gripping */
	UPROPERTY(EditAnywhere, Category = "Ultimate Racing|Arcade")
	float ArcadeLateralGrip = 1.8f;

	/** Arcade: yaw-rate damping strength when the car rotates faster than the steering asks */
	UPROPERTY(EditAnywhere, Category = "Ultimate Racing|Arcade")
	float ArcadeYawStability = 2.5f;

	/** Arcade: grip multiplier on top of the car's tyres */
	UPROPERTY(EditAnywhere, Category = "Ultimate Racing|Arcade")
	float ArcadeGripMultiplier = 1.2f;

	/** Arcade: additional aero downforce coefficient */
	UPROPERTY(EditAnywhere, Category = "Ultimate Racing|Arcade")
	float ArcadeExtraDownforce = 0.25f;

public:
	AUltimateRacingV2Pawn();

	// Begin Pawn interface

	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

	// End Pawn interface

	// Begin Actor interface

	/** Initialization */
	virtual void BeginPlay() override;

	/** Cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** Update */
	virtual void Tick(float Delta) override;

	// End Actor interface

protected:

	/** Handles steering input */
	void Steering(const FInputActionValue& Value);

	/** Handles throttle input */
	void Throttle(const FInputActionValue& Value);

	/** Handles brake input */
	void Brake(const FInputActionValue& Value);

	/** Handles brake start/stop inputs */
	void StartBrake(const FInputActionValue& Value);
	void StopBrake(const FInputActionValue& Value);

	/** Handles handbrake start/stop inputs */
	void StartHandbrake(const FInputActionValue& Value);
	void StopHandbrake(const FInputActionValue& Value);

	/** Handles look around input */
	void LookAround(const FInputActionValue& Value);

	/** Handles toggle camera input */
	void ToggleCamera(const FInputActionValue& Value);

	/** Handles reset vehicle input */
	void ResetVehicle(const FInputActionValue& Value);

public:

	/** Handle steering input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoSteering(float SteeringValue);

	/** Handle throttle input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoThrottle(float ThrottleValue);

	/** Handle brake input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoBrake(float BrakeValue);

	/** Handle brake start input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoBrakeStart();

	/** Handle brake stop input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoBrakeStop();

	/** Handle handbrake start input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoHandbrakeStart();

	/** Handle handbrake stop input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoHandbrakeStop();

	/** Handle look input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoLookAround(float YawDelta);

	/** Handle toggle camera input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoToggleCamera();

	/** Handle reset vehicle input by input actions or mobile interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoResetVehicle();

protected:

	/** Called when the brake lights are turned on or off */
	UFUNCTION(BlueprintImplementableEvent, Category="Vehicle")
	void BrakeLights(bool bBraking);

	/** Checks if the car is flipped upside down and automatically resets it */
	UFUNCTION()
	void FlippedCheck();

public:
	/** Returns the front spring arm subobject */
	FORCEINLINE USpringArmComponent* GetFrontSpringArm() const { return FrontSpringArm; }
	/** Returns the front camera subobject */
	FORCEINLINE UCameraComponent* GetFollowCamera() const { return FrontCamera; }
	/** Returns the back spring arm subobject */
	FORCEINLINE USpringArmComponent* GetBackSpringArm() const { return BackSpringArm; }
	/** Returns the back camera subobject */
	FORCEINLINE UCameraComponent* GetBackCamera() const { return BackCamera; }
	/** Returns the cast Chaos Vehicle Movement subobject */
	FORCEINLINE const TObjectPtr<UChaosWheeledVehicleMovementComponent>& GetChaosVehicleMovement() const { return ChaosVehicleMovement; }

	// ---------------- Ultimate Racing V2 API ----------------

	/** Applies a catalog spec to the Chaos simulation (recreates the vehicle physics state) */
	void ApplyVehicleSpec(const FURVehicleSpec& Spec);

	/** Applies driving model / transmission / ABS / TC options */
	void ApplyDrivingSettings(const FURDrivingSettings& Settings);

	/** AI / autopilot control. While enabled, player inputs are ignored */
	void SetExternalControl(bool bEnabled);
	void SetExternalInputs(const FURDriverInputs& Inputs) { ExternalInputs = Inputs; }
	bool IsExternallyControlled() const { return bExternalControl; }

	/** Locks the car in place (race countdown / results) */
	UFUNCTION(BlueprintCallable, Category = "Ultimate Racing")
	void SetInputLocked(bool bLocked);
	bool IsInputLocked() const { return bInputLocked; }

	/** Teleports the car, clearing all motion */
	void TeleportVehicle(const FTransform& NewTransform);

	/** Manual gear changes (ignored in automatic) */
	UFUNCTION(BlueprintCallable, Category = "Ultimate Racing")
	void ShiftUp();
	UFUNCTION(BlueprintCallable, Category = "Ultimate Racing")
	void ShiftDown();

	/** Player option toggles; they update and persist the shared settings */
	void ToggleTransmission();
	void ToggleABS();
	void ToggleTractionControl();
	void ToggleDrivingModel();

	/** Broadcast for short HUD notifications ("ABS OFF", "MANUAL") */
	FOnURVehicleNotification OnNotification;

	// ---- arcade fun: nitro boost, air control, tricks ----

	/** Player holds / releases the boost button (sent to the server when this is a client) */
	void SetPlayerBoost(bool bWantBoost);
	float GetBoostAmount() const { return BoostAmount; }
	bool IsBoosting() const { return bBoosting; }
	void AddBoost(float Amount) { BoostAmount = FMath::Clamp(BoostAmount + Amount, 0.0f, 1.0f); }

	bool IsAirborne() const { return bAirborne; }
	float GetAirTime() const { return bAirborne ? AirTime : 0.0f; }
	/** Live trick counters while in the air (degrees, abs) */
	FVector GetAirRotationDegrees() const { return AirRotation; }

	/** Fired on landing after a jump of at least FURStunts::MinAirTime */
	FOnURTrickLanded OnTrickLanded;
	int32 GetTotalTricks() const { return TotalTricks; }

	// Telemetry
	UFUNCTION(BlueprintPure, Category = "Ultimate Racing")
	float GetSpeedKmh() const;
	UFUNCTION(BlueprintPure, Category = "Ultimate Racing")
	float GetEngineRPM() const;
	UFUNCTION(BlueprintPure, Category = "Ultimate Racing")
	float GetMaxEngineRPM() const;
	UFUNCTION(BlueprintPure, Category = "Ultimate Racing")
	int32 GetCurrentGear() const;
	int32 GetNumForwardGears() const;
	float GetTopSpeedKmh() const { return bHasSpec ? ActiveSpec.TopSpeedKmh : 250.0f; }
	bool IsHandbrakeEngaged() const { return bAppliedHandbrake; }
	bool IsBraking() const { return bBrakeLightsOn; }
	float GetSlipAngleDeg() const { return SlipAngleDeg; }
	bool HasVehicleSpec() const { return bHasSpec; }
	const FURVehicleSpec& GetVehicleSpec() const { return ActiveSpec; }
	FName GetVehicleId() const { return VehicleId; }
	void SetVehicleId(FName NewId) { VehicleId = NewId; }
	/** Sets upgrades/paint; before BeginPlay (deferred spawn) or at any time (re-applies) */
	void SetCustomization(const FURVehicleCustomization& NewCustomization);
	const FURVehicleCustomization& GetCustomization() const { return Customization; }
	/** Number of cosmetic spoiler pieces currently on the car (0 = no spoiler) */
	int32 GetSpoilerPartCount() const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	const FURDrivingSettings& GetDrivingSettings() const { return DrivingSettings; }
	FString GetDriverDisplayName() const;
	void SetDriverName(const FString& NewName) { DriverName = NewName; }
	const FURDriverInputs& GetAppliedInputs() const { return AppliedInputs; }

	/** Camera support */
	float GetCameraLookYaw() const { return CameraLookYaw; }

	/** Increments on every teleport / reset so cameras can snap instead of gliding across the jump */
	int32 GetTeleportCount() const { return TeleportCount; }
	FVector GetCockpitCameraOffset() const;
	FBox GetLocalVehicleBounds() const { return LocalBounds; }

protected:

	/** Runs the input pipeline and pushes the result into Chaos */
	void UpdateVehicleInputs(float Delta);

	/** Arcade assists: lateral grip, yaw stability, extra downforce */
	void ApplyArcadeAssists(float Delta, float SteeringInput, bool bHandbrake);

	/** Applies per-wheel grip, including the handbrake drift scale */
	void ApplyWheelGrip(bool bHandbrakeDrift);

	/** Pushes the current settings into the settings subsystem (persisted) */
	void CommitDrivingSettings(const FString& Notification);

	void HandleDrivingSettingsChanged(const FURDrivingSettings& NewSettings);

	FURVehicleSpec ActiveSpec;
	bool bHasSpec = false;

	/** The Blueprint's engine torque curve, captured once; re-stretched to each spec's redline */
	TArray<FRichCurveKey> TemplateTorqueKeys;

	/** Procedural engine / tyre / wind sound (not created on dedicated servers) */
	UPROPERTY(Transient)
	TObjectPtr<class UURCarAudioComponent> CarAudio;
	int32 SoundCylinders = 6;
	void UpdateCarAudio(float Delta);

	/** Controller rumble for the locally controlled car */
	void UpdateForceFeedback(float Delta);
	void StopForceFeedback();
	uint64 RumbleHandle = 0;
	FVector PreviousVelocity = FVector::ZeroVector;
	float ImpactRumble = 0.0f;

	FURDrivingSettings DrivingSettings;
	FDelegateHandle SettingsChangedHandle;

	// raw player inputs
	float PlayerThrottle = 0.0f;
	float PlayerBrake = 0.0f;
	float PlayerSteering = 0.0f;
	bool bPlayerHandbrake = false;

	// AI / autopilot
	bool bExternalControl = false;
	FURDriverInputs ExternalInputs;

	/** What was actually sent to Chaos last frame (after assists/locks) */
	FURDriverInputs AppliedInputs;

	bool bInputLocked = false;
	float SmoothedSteering = 0.0f;
	int32 TeleportCount = 0;
	bool bAppliedHandbrake = false;
	bool bGripReducedForDrift = false;
	bool bBrakeLightsOn = false;
	float SlipAngleDeg = 0.0f;
	float CameraLookYaw = 0.0f;
	float DriftAssistCooldown = 0.0f;
	FBox LocalBounds = FBox(FVector(-250, -100, 0), FVector(250, 100, 140));

	// ---- boost ----
	UFUNCTION(Server, Reliable)
	void ServerSetBoost(bool bWantBoost);
	void UpdateBoost(float Delta, float ThrottleInput, bool bWantBoost);
	void UpdateBoostEffects();
	bool bPlayerBoost = false;
	bool bBoosting = false;
	float BoostAmount = 0.35f;
	UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> BoostFlameLeft;
	UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> BoostFlameRight;
	UPROPERTY(Transient) TObjectPtr<class UPointLightComponent> BoostLight;
	void CreateBoostEffects();

	// ---- air time / tricks ----
	void UpdateAirAndTricks(float Delta);
	void ApplyAirControl(float Delta);
	bool bAirborne = false;
	float NoContactTime = 0.0f;
	float ContactTime = 0.0f;
	float AirTime = 0.0f;
	float AirControlIdle = 0.0f;
	FVector TakeoffLocation = FVector::ZeroVector;
	float AirPeakZ = 0.0f;
	FVector AirRotation = FVector::ZeroVector;	// X roll, Y pitch, Z yaw (abs accumulated degrees)
	FQuat PreviousAirRotation = FQuat::Identity;
	int32 TotalTricks = 0;
};
