// Ultimate Racing V2 - autonomous racing driver (AI opponents, autopilot, cool-down laps).

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/URTypes.h"
#include "URRacingDriverComponent.generated.h"

class AURRaceTrack;
class AUltimateRacingV2Pawn;

/**
 *  Drives an AUltimateRacingV2Pawn around an AURRaceTrack:
 *  - pure-pursuit steering towards a look-ahead point on the racing line
 *  - speed planning from the track curvature profile (corner speed + braking distance)
 *  - overtaking / collision avoidance against nearby cars
 *  - recovery: reverse when stuck, reset to the track when lost
 *  Skill (0..1) scales cornering commitment and braking.
 */
UCLASS(ClassGroup = (UltimateRacing), meta = (BlueprintSpawnableComponent))
class UURRacingDriverComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UURRacingDriverComponent();

	/** 0 = cautious beginner, 1 = on the limit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driver", meta = (ClampMin = "0", ClampMax = "1"))
	float Skill = 0.8f;

	/** Preferred offset from the centre line (cm), gives each AI its own line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driver")
	float PreferredLateralOffset = 0.0f;

	/** Limits speed for a relaxed cool-down lap after finishing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driver")
	bool bCoolDown = false;

	/** Personality: 0 = gives room, lifts early; 1 = late braking, tight passes, defends its line */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driver", meta = (ClampMin = "0", ClampMax = "1"))
	float Aggression = 0.5f;

	/** Personality: 1 = never makes mistakes; lower values occasionally run wide or brake too early */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driver", meta = (ClampMin = "0", ClampMax = "1"))
	float Consistency = 0.85f;

	/** Traffic mode (free roam): keeps its lane, cruises at MaxSpeedKmh and brakes for cars ahead instead of overtaking */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driver")
	bool bTraffic = false;

	/** Drag racing: stay exactly on PreferredLateralOffset (own lane), never swerve to pass, defend or run wide */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driver")
	bool bHoldLane = false;

	/** Speed cap (km/h), 0 = none */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Driver")
	float MaxSpeedKmh = 0.0f;

	/** Mistakes made this session (diagnostics) */
	int32 GetMistakeCount() const { return MistakeCount; }

	/** Off-track / stuck events this session (diagnostics, tests) */
	int32 GetResetCount() const { return ResetCount; }

	/** Debug: last planned target speed (km/h) */
	float GetTargetSpeedKmh() const { return TargetSpeed * 0.036f; }

protected:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:

	FURDriverInputs ComputeInputs(AUltimateRacingV2Pawn* Vehicle, float DeltaTime);
	float PlanSpeed(float Distance, float Speed) const;
	void UpdateAvoidance(AUltimateRacingV2Pawn* Vehicle, float Distance, float DeltaTime, float& InOutThrottleScale);

	UPROPERTY()
	TObjectPtr<AURRaceTrack> Track;

	TArray<TWeakObjectPtr<AUltimateRacingV2Pawn>> OtherCars;
	float OtherCarsRefreshTimer = 0.0f;

	float TargetLateral = 0.0f;
	float SmoothedSteer = 0.0f;
	float TargetSpeed = 0.0f;

	// personality state
	float MistakeTimer = 0.0f;		// until the next possible mistake
	float MistakeTime = 0.0f;		// remaining duration of the current one
	float MistakeLateral = 0.0f;	// cm pushed off the line (running wide)
	float MistakeSpeedScale = 1.0f;	// <1 = braking too early
	int32 MistakeCount = 0;
	bool bTrafficBrake = false;
	void UpdatePersonality(AUltimateRacingV2Pawn* Vehicle, float Lateral, float Speed, float DeltaTime);

	float StuckTime = 0.0f;
	float ReverseTime = 0.0f;
	float LostTime = 0.0f;
	int32 ResetCount = 0;

	/** -URTelemetry: periodic driving diagnostics in the log */
	bool bTelemetry = false;
	float TelemetryTimer = 0.0f;
	FURDriverInputs LastInputs;
	void LogTelemetry(AUltimateRacingV2Pawn* Vehicle, float DeltaTime);
};
