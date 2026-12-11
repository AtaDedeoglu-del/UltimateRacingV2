// Ultimate Racing V2 - circuit race game mode (offline AI racing; server-authoritative for multiplayer).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Race/URRaceTypes.h"
#include "Core/URPerfRecorder.h"
#include "Core/URTypes.h"
#include "URRaceGameMode.generated.h"

class AURRaceTrack;
class UInputAction;
class AURRaceGameState;
class AUltimateRacingV2Pawn;

/**
 *  Runs a circuit race on the first AURRaceTrack in the level (spawning a default track and sky if the map has none):
 *  grid spawning, AI opponents, countdown, checkpoint/lap validation, positions, finish and results, restart.
 *
 *  Command line options (useful for testing):
 *    -URLaps=N  -URAI=N  -URVehicle=<Id>  -URDifficulty=Easy|Medium|Hard|Expert
 *    -URAutopilot  (the player's car is driven by the AI driver)
 *    -URAutoTest   (log results and quit when the race ends; exit code 0 = player finished)
 */
UCLASS(Config = Game)
class AURRaceGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AURRaceGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;
	virtual void Logout(AController* Exiting) override;
	virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;

	/** Restarts the race on the same map (only once the race is over, unless forced by the host's pause menu) */
	UFUNCTION(BlueprintCallable, Category = "Race")
	void RequestRestart(bool bForce = false);

	AURRaceTrack* GetTrack() const { return Track; }

protected:

	UPROPERTY(Config, EditAnywhere, Category = "Race")
	int32 NumLaps = 3;

	UPROPERTY(Config, EditAnywhere, Category = "Race")
	int32 NumAIOpponents = 5;

	UPROPERTY(Config, EditAnywhere, Category = "Race")
	EURAIDifficulty Difficulty = EURAIDifficulty::Medium;

	/** Circuit, Time Trial (solo), Drift (solo, score) or Elimination (last place out every lap) */
	UPROPERTY(Config, EditAnywhere, Category = "Race")
	EURRaceMode RaceMode = EURRaceMode::Circuit;

	/** Built-in circuit (0 Velocity Park, 1 Harbour Loop, 2 Canyon Ridge); -1 = keep the map's track */
	UPROPERTY(Config, EditAnywhere, Category = "Race")
	int32 TrackLayout = -1;

	UPROPERTY(Config, EditAnywhere, Category = "Race", meta = (Units = "s"))
	float CountdownSeconds = 3.0f;

	/** Extra delay before the countdown begins (lets streaming / physics settle) */
	UPROPERTY(Config, EditAnywhere, Category = "Race", meta = (Units = "s"))
	float PreCountdownDelay = 1.5f;

	/** After the last human finishes, remaining cars get this long before being marked DNF */
	UPROPERTY(Config, EditAnywhere, Category = "Race", meta = (Units = "s"))
	float FinishTimeout = 30.0f;

	/** Autotest safety net */
	UPROPERTY(Config, EditAnywhere, Category = "Race|Testing", meta = (Units = "s"))
	float AutoTestTimeout = 900.0f;

	/** Vehicle used when the player has not chosen one */
	UPROPERTY(Config, EditAnywhere, Category = "Race")
	FName PlayerVehicleId;

	UPROPERTY(Config, EditAnywhere, Category = "Race")
	TArray<FString> AIDriverNames;

private:

	AURRaceGameState* GetRaceState() const;
	void EnsureTrackAndSky();
	void SpawnAIOpponents();
	void RegisterRacer(AUltimateRacingV2Pawn* Vehicle, bool bIsPlayer, const FString& Name);
	void LockAllVehicles(bool bLocked);
	void UpdateRacers(float Now);
	void BeginRacing(float Now);
	void FinishRace(float Now);
	void OnRacerFinished(FURRacerState& Racer);
	void ReportAutoTestAndExit(bool bTimedOut);
	FName ResolvePlayerVehicleId() const;
	FName ResolveVehicleFor(const AController* Controller) const;
	void SendResultToPlayer(const FURRacerState& Racer, int32 FinishPosition);

	/** Vehicles requested by remote players in their join URL */
	TMap<TWeakObjectPtr<const AController>, FName> RequestedVehicles;
	/** Upgrades/paint requested by remote players (?URMod=), sanitized */
	TMap<TWeakObjectPtr<const AController>, FURVehicleCustomization> RequestedCustomization;

	FURVehicleCustomization ResolveCustomizationFor(const AController* Controller, FName VehicleId) const;
	float GetSkillForDifficulty(int32 Index) const;
	void UpdateDrift(FURRacerState& Racer, float DeltaSeconds);
	void EliminateLastPlace(int32 CompletedLap);
	/** Sprint / drag: gates from the start line to the finish (no laps) */
	void BuildPointToPointGates();
	TArray<FURCheckpoint> RaceGates;
	float RaceDistance = 0.0f;
	int32 SoundTestStage = 0;
	void RecordChampionshipRound();
	bool bChampionship = false;
	float LastUpdateTime = -1.0f;
	int32 EliminationLapsDone = 0;

	/** Career event / mission being raced (offline only), and the car it puts the player in */
	FName CareerEventId;
	FName CareerVehicle;
	/** Checkpoint rush: seconds each gate adds */
	float CheckpointBonus = 0.0f;
	/** Speed trap / checkpoint rush gate bookkeeping */
	void OnGatePassed(FURRacerState& Racer, float Now);
	void UpdateCheckpointClock(FURRacerState& Racer, float DeltaSeconds);

	UPROPERTY()
	TObjectPtr<AURRaceTrack> Track;

	int32 PlayerGridSlot = 0;
	int32 NextGridSlot = 0;
	TSet<int32> UsedGridSlots;

	float StartPlayTime = 0.0f;
	float LastHumanFinishTime = -1.0f;
	bool bAutopilot = false;
	bool bAutoTest = false;
	bool bAutoTestReported = false;
	FName CommandLineVehicle;

	/** Autotest performance capture (measured frame times during the race) */
	FURPerfRecorder Perf;
};
