// Ultimate Racing V2 - race state types and pure race rules.

#pragma once

#include "CoreMinimal.h"
#include "Race/URRaceTrack.h"
#include "URRaceTypes.generated.h"

class APawn;

UENUM(BlueprintType)
enum class EURRacePhase : uint8
{
	Waiting		UMETA(DisplayName = "Waiting"),
	Countdown	UMETA(DisplayName = "Countdown"),
	Racing		UMETA(DisplayName = "Racing"),
	Finished	UMETA(DisplayName = "Finished")
};

UENUM(BlueprintType)
enum class EURRaceMode : uint8
{
	Circuit		UMETA(DisplayName = "Circuit Race"),
	TimeTrial	UMETA(DisplayName = "Time Trial"),
	Drift		UMETA(DisplayName = "Drift"),
	Elimination	UMETA(DisplayName = "Elimination"),
	/** Point to point: one run from the grid to a finish gantry on the far side of the circuit (no laps) */
	Sprint		UMETA(DisplayName = "Sprint"),
	/** Quarter mile (402 m) side-by-side launch on the drag strip */
	Drag		UMETA(DisplayName = "Drag"),
	/** Circuit laps with a speed camera at every gate: the highest total of camera speeds wins */
	SpeedTrap	UMETA(DisplayName = "Speed Trap"),
	/** Solo against the clock: the timer runs down, every gate adds time, reach the flag before it hits zero */
	Checkpoint	UMETA(DisplayName = "Checkpoint Rush")
};

UENUM(BlueprintType)
enum class EURAIDifficulty : uint8
{
	Easy, Medium, Hard, Expert
};

/** Progress of one racer (replicated through the race game state) */
USTRUCT(BlueprintType)
struct FURRacerState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	TObjectPtr<APawn> Vehicle;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	FName VehicleId;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	bool bIsPlayer = false;

	/** Current lap, 1-based (0 before the start) */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 Lap = 0;

	/** Index of the next checkpoint to pass */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 NextCheckpoint = 0;

	/** True once the car has crossed the start line after the green light */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	bool bCrossedStart = false;

	/** Total gates passed in the race (monotonic), used for positions */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 CheckpointsPassed = 0;

	/** Track distance to the next checkpoint (cm) */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float DistanceToNext = 0.0f;

	/** 1-based race position */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 Position = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	bool bFinished = false;

	/** Did not finish (timed out) */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	bool bDNF = false;

	/** Total race time at the finish (s) */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float FinishTime = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float BestLap = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float LastLap = 0.0f;

	/** Server time the current lap started */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float LapStartTime = 0.0f;

	/** Drift mode: banked points */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 DriftScore = 0;

	/** Drift mode: points of the current (unbanked) chain and its multiplier */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	int32 DriftChain = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float DriftMultiplier = 1.0f;

	/** Elimination mode: knocked out (also counts as DNF) */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	bool bEliminated = false;

	/** Sprint / drag: distance left to the finish (cm) */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float RemainingDistance = 0.0f;

	/** Drag: speed through the finish gate (km/h) */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float TrapSpeedKmh = 0.0f;

	/** Speed trap: sum of the camera speeds (km/h) and the last camera reading */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float SpeedTrapTotal = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float LastCameraKmh = 0.0f;

	/** Checkpoint rush: seconds left on the clock, and the bonus from the last gate */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float TimeLeft = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float LastTimeBonus = 0.0f;

	/** Server time of the last camera / checkpoint event (HUD pop-ups) */
	UPROPERTY(BlueprintReadOnly, Category = "Race")
	float LastGateEventTime = -100.0f;

	/** Server-only bookkeeping */
	UPROPERTY(NotReplicated)
	FVector LastLocation = FVector::ZeroVector;

	UPROPERTY(NotReplicated)
	bool bHasLastLocation = false;

	UPROPERTY(NotReplicated)
	float DriftChainTime = 0.0f;

	UPROPERTY(NotReplicated)
	float DriftIdleTime = 0.0f;

	UPROPERTY(NotReplicated)
	float DriftChainExact = 0.0f;
};

/** Stateless race rules, kept separate so they can be unit tested */
struct FURRaceRules
{
	/** True if the segment Prev -> Cur passes forwards through the gate */
	static bool CrossedGate(const FVector& Prev, const FVector& Cur, const FURCheckpoint& Gate);

	/** Ordering: finished (by time) first, then most gates passed, then closest to the next gate. DNF last */
	static bool IsAhead(const FURRacerState& A, const FURRacerState& B);

	/** Assigns 1-based Position to every racer without reordering the array */
	static void AssignPositions(TArray<FURRacerState>& Racers);

	/** Speed trap ordering: DNF last, otherwise the higher camera total; ties broken by IsAhead */
	static bool IsAheadSpeedTrap(const FURRacerState& A, const FURRacerState& B);
	static void AssignSpeedTrapPositions(TArray<FURRacerState>& Racers);

	/** Typical average race speed of a preset layout (measured AI pace): the checkpoint clock is a fraction of it */
	static float CheckpointPaceKmh(int32 TrackLayout);
	/** Checkpoint rush: seconds a gate adds when the next gate is GateSpacingCm away. The clock expects
	 *  72 / 82 / 90 / 97 % of the track's pace for difficulty 0..3 (fixed speeds made fast tracks trivial and slow ones impossible). */
	static float CheckpointBonusSeconds(float GateSpacingCm, int32 Difficulty, float PaceKmh = 110.0f);
	/** Seconds on the clock at the green light */
	static float CheckpointStartSeconds(float GateSpacingCm, int32 Difficulty, float PaceKmh = 110.0f) { return CheckpointBonusSeconds(GateSpacingCm, Difficulty, PaceKmh) * 2.0f + 6.0f; }

	/**
	 *  Advances a racer through a gate crossing. Returns true if a lap was completed.
	 *  NumCheckpoints includes the start/finish gate (index 0). Now = current server time.
	 */
	static bool AdvanceCheckpoint(FURRacerState& Racer, int32 NumCheckpoints, int32 TotalLaps, float Now, float RaceStartTime);

	/** Sprint / drag modes have no laps: gates are passed once in order and the last gate is the finish */
	static bool IsPointToPoint(EURRaceMode Mode) { return Mode == EURRaceMode::Sprint || Mode == EURRaceMode::Drag; }

	/** Point-to-point gate crossing (gates 0..NumGates-1, the last one is the finish). Returns true when the racer finished. */
	static bool AdvancePointToPoint(FURRacerState& Racer, int32 NumGates, float Now, float RaceStartTime);

	/** Drift points earned this frame for a car sliding at SlipDeg and SpeedKmh (0 when not drifting) */
	static float DriftPointsPerSecond(float SlipDeg, float SpeedKmh);

	/** Chain multiplier after drifting continuously for ChainSeconds (1x .. 5x) */
	static float DriftMultiplier(float ChainSeconds);

	/** m:ss.mmm */
	static FString FormatTime(float Seconds);
};
