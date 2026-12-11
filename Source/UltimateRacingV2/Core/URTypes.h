// Ultimate Racing V2 - shared gameplay types.

#pragma once

#include "CoreMinimal.h"
#include "URTypes.generated.h"

class AUltimateRacingV2Pawn;

/** Vehicle categories used by the dealership, AI selection and events. */
UENUM(BlueprintType)
enum class EURVehicleClass : uint8
{
	Street		UMETA(DisplayName = "Starter / Street"),
	Sports		UMETA(DisplayName = "Sports"),
	Super		UMETA(DisplayName = "Supercar"),
	Hyper		UMETA(DisplayName = "Hypercar"),
	Drift		UMETA(DisplayName = "Drift"),
	OffRoad		UMETA(DisplayName = "Off-Road")
};

/** Which axles receive engine torque. */
UENUM(BlueprintType)
enum class EURDrivetrain : uint8
{
	RWD		UMETA(DisplayName = "Rear-Wheel Drive"),
	FWD		UMETA(DisplayName = "Front-Wheel Drive"),
	AWD		UMETA(DisplayName = "All-Wheel Drive")
};

/** Overall handling model selected by the player. */
UENUM(BlueprintType)
enum class EURDrivingModel : uint8
{
	/** Grip and stability assists, stronger speed-sensitive steering. */
	Arcade		UMETA(DisplayName = "Arcade"),
	/** Raw Chaos vehicle simulation with only the assists the player enables. */
	Simulation	UMETA(DisplayName = "Simulation")
};

/** Camera views available while driving. */
UENUM(BlueprintType)
enum class EURCameraMode : uint8
{
	Chase		UMETA(DisplayName = "Chase"),
	Cockpit		UMETA(DisplayName = "Cockpit"),
	Hood		UMETA(DisplayName = "Hood"),
	Bumper		UMETA(DisplayName = "Bumper"),
	Cinematic	UMETA(DisplayName = "Cinematic"),
	MAX			UMETA(Hidden)
};

/**
 *  Complete, data-driven description of one vehicle.
 *  Specs live in Config/DefaultGame.ini under [/Script/UltimateRacingV2.URVehicleCatalog]
 *  so new cars can be added without touching code.
 */
USTRUCT(BlueprintType)
struct FURVehicleSpec
{
	GENERATED_BODY()

	/** Unique id, referenced by save games, dealership and races */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FString Manufacturer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	EURVehicleClass VehicleClass = EURVehicleClass::Street;

	/** Blueprint pawn providing mesh, wheels and animation for this car */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	TSoftClassPtr<AUltimateRacingV2Pawn> PawnClass;

	/** Dealership price in coins */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	int32 Price = 0;

	// ---- Engine ----

	/** Speed governor; the car cannot be driven faster than this under power */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine", meta = (Units = "km/h"))
	float TopSpeedKmh = 220.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
	float MaxTorqueNm = 500.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
	float MaxRPM = 7000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
	float IdleRPM = 900.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
	float EngineBrakeEffect = 0.2f;

	/** Engine inertia: lower revs up faster */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
	float EngineRevUpMOI = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
	float EngineRevDownRate = 600.0f;

	/** Turbocharged engines get turbo audio/visual cues */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Engine")
	bool bTurbo = false;

	// ---- Transmission ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transmission")
	TArray<float> GearRatios;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transmission")
	float ReverseRatio = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transmission")
	float FinalDrive = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transmission", meta = (Units = "s"))
	float ShiftTime = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transmission")
	EURDrivetrain Drivetrain = EURDrivetrain::RWD;

	/** AWD torque split: 0 = all front, 1 = all rear */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Transmission")
	float FrontRearSplit = 0.5f;

	// ---- Chassis ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis", meta = (Units = "kg"))
	float MassKg = 1400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis")
	float DragCoefficient = 0.32f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis")
	float DownforceCoefficient = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis")
	bool bOverrideCenterOfMass = false;

	/** Offset of the center of mass from the mesh origin (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chassis", meta = (EditCondition = "bOverrideCenterOfMass"))
	FVector CenterOfMassOffset = FVector::ZeroVector;

	// ---- Tyres, brakes, steering ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tyres")
	float FrontGrip = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tyres")
	float RearGrip = 3.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brakes")
	float BrakeTorque = 4000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Brakes")
	float HandbrakeTorque = 6000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering", meta = (Units = "deg"))
	float MaxSteerAngle = 40.0f;

	/** Fraction of full steering lock still available at 200 km/h (speed-sensitive steering) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Steering")
	float HighSpeedSteerFactor = 0.35f;

	/** Rear grip multiplier while the handbrake is held (drift initiation) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tyres")
	float HandbrakeRearGripScale = 0.55f;

	// ---- Suspension ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension")
	bool bOverrideSuspension = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension", meta = (EditCondition = "bOverrideSuspension"))
	float SpringRate = 250.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension", meta = (EditCondition = "bOverrideSuspension"))
	float SpringPreload = 50.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension", meta = (EditCondition = "bOverrideSuspension"))
	float SuspensionDamping = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension", meta = (EditCondition = "bOverrideSuspension"))
	float SuspensionMaxRaise = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Suspension", meta = (EditCondition = "bOverrideSuspension"))
	float SuspensionMaxDrop = 10.0f;

	// ---- Camera ----

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	float ChaseDistance = 650.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	float ChaseHeight = 190.0f;

	/** Driver eye position relative to the mesh; zero = use the pawn's front camera mount */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	FVector CockpitOffset = FVector::ZeroVector;

	// ---- Appearance ----

	/** Factory paint (the template bodies are shared, so colour tells the cars apart). Black = keep the Blueprint paint */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Appearance")
	FLinearColor DefaultPaint = FLinearColor::Black;

	bool IsValid() const { return !Id.IsNone() && GearRatios.Num() > 0 && MaxTorqueNm > 0.0f && MaxRPM > IdleRPM && MassKg > 0.0f; }

	/** 0..10 ratings for menus, derived from the physical numbers */
	float GetSpeedRating() const { return FMath::Clamp((TopSpeedKmh - 150.0f) / 25.0f, 0.0f, 10.0f); }
	float GetAccelerationRating() const { return FMath::Clamp((MaxTorqueNm * FinalDrive / MassKg) * 4.0f, 0.0f, 10.0f); }
	float GetHandlingRating() const { return FMath::Clamp(((FrontGrip + RearGrip) * 0.5f - 1.5f) * 3.0f + DownforceCoefficient * 4.0f, 0.0f, 10.0f); }
	float GetBrakingRating() const { return FMath::Clamp(BrakeTorque / MassKg * 2.2f, 0.0f, 10.0f); }
};

/** Per-car upgrades and appearance, owned by the player's profile and replicated on the car */
USTRUCT(BlueprintType)
struct FURVehicleCustomization
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Upgrades") int32 EngineLevel = 0;
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Upgrades") int32 TransmissionLevel = 0;
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Upgrades") int32 BrakeLevel = 0;
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Upgrades") int32 SuspensionLevel = 0;
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Upgrades") int32 TireLevel = 0;

	/** Paint colour; alpha unused. Black = factory paint */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Appearance") FLinearColor PaintColor = FLinearColor::Black;
	/** 0 gloss, 1 metallic, 2 matte */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Appearance") int32 PaintFinish = 0;
	/** 0 = factory rims, otherwise an entry of the rim colour palette */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Appearance") int32 RimStyle = 0;
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Appearance") int32 SpoilerStyle = 0;
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Appearance") int32 BodyKit = 0;
	/** 0..1 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Appearance") float WindowTint = 0.0f;

	bool operator==(const FURVehicleCustomization& Other) const
	{
		return EngineLevel == Other.EngineLevel && TransmissionLevel == Other.TransmissionLevel && BrakeLevel == Other.BrakeLevel
			&& SuspensionLevel == Other.SuspensionLevel && TireLevel == Other.TireLevel && PaintColor == Other.PaintColor
			&& PaintFinish == Other.PaintFinish && RimStyle == Other.RimStyle && SpoilerStyle == Other.SpoilerStyle
			&& BodyKit == Other.BodyKit && WindowTint == Other.WindowTint;
	}
};

/** Inputs sent to a vehicle by a player, the AI or the autopilot */
USTRUCT(BlueprintType)
struct FURDriverInputs
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Input")
	float Throttle = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Input")
	float Brake = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Input")
	float Steering = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Input")
	bool bHandbrake = false;

	/** Nitro boost held */
	UPROPERTY(BlueprintReadWrite, Category = "Input")
	bool bBoost = false;
};

/** Player-selected driving options (persisted by the settings subsystem) */
USTRUCT(BlueprintType)
struct FURDrivingSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Driving")
	EURDrivingModel DrivingModel = EURDrivingModel::Arcade;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Driving")
	bool bAutomaticTransmission = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Driving")
	bool bABS = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Driving")
	bool bTractionControl = true;

	/** Multiplier on steering input (0.5 - 1.5) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Driving")
	float SteeringSensitivity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Camera")
	EURCameraMode CameraMode = EURCameraMode::Chase;

	/** Base horizontal field of view (60 - 120) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Camera")
	float CameraFOV = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Display")
	bool bMetricUnits = true;

	/** Controller vibration: tyre slip, impacts, kerbs, rev limiter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, SaveGame, Category = "Driving")
	bool bVibration = true;
};
