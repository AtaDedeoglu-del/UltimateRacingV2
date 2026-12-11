// Ultimate Racing V2 - replicated race state.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "Race/URRaceTypes.h"
#include "URRaceGameState.generated.h"

/**
 *  Race state shared with every client: phase, timing and per-racer progress.
 *  The server (race game mode) is the only writer.
 */
UCLASS()
class AURRaceGameState : public AGameStateBase
{
	GENERATED_BODY()

public:

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	EURRacePhase Phase = EURRacePhase::Waiting;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	int32 TotalLaps = 3;

	/** Server time when the lights go green */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	float CountdownEndTime = 0.0f;

	/** Server time the race started */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	float RaceStartTime = 0.0f;

	/** Server time the race ended (results) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	float RaceEndTime = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	TArray<FURRacerState> Racers;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	FString TrackName;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	EURRaceMode Mode = EURRaceMode::Circuit;

	/** Championship round shown on the HUD (0 = not a championship) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	int32 ChampionshipRound = 0;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	int32 ChampionshipRounds = 0;

	/** Built-in layout the server applied to the track (-1 = the map's own); clients rebuild the same layout */
	UPROPERTY(ReplicatedUsing = OnRep_TrackSetup, BlueprintReadOnly, Category = "Race")
	int32 TrackLayout = -1;

	/** Sprint / drag: length of the run from the start line to the finish (cm), 0 for lap events */
	UPROPERTY(ReplicatedUsing = OnRep_TrackSetup, BlueprintReadOnly, Category = "Race")
	float RaceDistance = 0.0f;

	/** Drag: cars line up side by side */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	bool bSideBySideGrid = false;

	/** Sprint / drag: where the finish gantry stands (minimap) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	FVector FinishLocation = FVector::ZeroVector;

	/** Career event / mission being raced (None for a normal race) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Race")
	FName CareerEventId;

	/** Seconds since the green light (0 before, frozen after the race ended) */
	float GetRaceTime() const;

	/** Seconds remaining in the countdown */
	float GetCountdownRemaining() const;

	/** Racer entry for a vehicle, or nullptr */
	const FURRacerState* FindRacer(const APawn* Vehicle) const;

	/** Racers sorted by position */
	TArray<const FURRacerState*> GetStandings() const;

private:

	/** Clients: rebuild the server's circuit layout and finish gantry locally (track geometry is not replicated) */
	UFUNCTION()
	void OnRep_TrackSetup();

	int32 AppliedLayout = -1;
	bool bFinishGantryBuilt = false;
};
