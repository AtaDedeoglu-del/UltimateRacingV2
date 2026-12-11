// Ultimate Racing V2 - replicated race state.

#include "Race/URRaceGameState.h"
#include "Net/UnrealNetwork.h"
#include "Race/URRaceTrack.h"
#include "UltimateRacingV2.h"

void AURRaceGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AURRaceGameState, Phase);
	DOREPLIFETIME(AURRaceGameState, TotalLaps);
	DOREPLIFETIME(AURRaceGameState, CountdownEndTime);
	DOREPLIFETIME(AURRaceGameState, RaceStartTime);
	DOREPLIFETIME(AURRaceGameState, RaceEndTime);
	DOREPLIFETIME(AURRaceGameState, Racers);
	DOREPLIFETIME(AURRaceGameState, TrackName);
	DOREPLIFETIME(AURRaceGameState, Mode);
	DOREPLIFETIME(AURRaceGameState, ChampionshipRound);
	DOREPLIFETIME(AURRaceGameState, ChampionshipRounds);
	DOREPLIFETIME(AURRaceGameState, RaceDistance);
	DOREPLIFETIME(AURRaceGameState, FinishLocation);
	DOREPLIFETIME(AURRaceGameState, CareerEventId);
	DOREPLIFETIME(AURRaceGameState, TrackLayout);
	DOREPLIFETIME(AURRaceGameState, bSideBySideGrid);
}

void AURRaceGameState::OnRep_TrackSetup()
{
	AURRaceTrack* Track = AURRaceTrack::FindTrack(this);
	if (!Track)
	{
		return;
	}
	if (TrackLayout >= 0 && AppliedLayout != TrackLayout)
	{
		Track->ApplyPresetLayout(TrackLayout);
		AppliedLayout = TrackLayout;
		UE_LOG(LogUltimateRacingV2, Log, TEXT("Race (client): applied the server's layout '%s'"), *Track->GetTrackName());
	}
	const bool bLayoutReady = TrackLayout < 0 || AppliedLayout == TrackLayout;
	if (RaceDistance > 0.0f && bLayoutReady && !bFinishGantryBuilt)
	{
		Track->AddFinishGantry(RaceDistance);
		bFinishGantryBuilt = true;
	}
}

float AURRaceGameState::GetRaceTime() const
{
	switch (Phase)
	{
	case EURRacePhase::Racing:
		return FMath::Max(0.0f, static_cast<float>(GetServerWorldTimeSeconds()) - RaceStartTime);
	case EURRacePhase::Finished:
		return FMath::Max(0.0f, RaceEndTime - RaceStartTime);
	default:
		return 0.0f;
	}
}

float AURRaceGameState::GetCountdownRemaining() const
{
	if (Phase != EURRacePhase::Countdown)
	{
		return 0.0f;
	}
	return FMath::Max(0.0f, CountdownEndTime - static_cast<float>(GetServerWorldTimeSeconds()));
}

const FURRacerState* AURRaceGameState::FindRacer(const APawn* Vehicle) const
{
	if (!Vehicle)
	{
		return nullptr;
	}
	return Racers.FindByPredicate([Vehicle](const FURRacerState& Racer) { return Racer.Vehicle == Vehicle; });
}

TArray<const FURRacerState*> AURRaceGameState::GetStandings() const
{
	TArray<const FURRacerState*> Result;
	for (const FURRacerState& Racer : Racers)
	{
		Result.Add(&Racer);
	}
	Result.Sort([](const FURRacerState& A, const FURRacerState& B) { return A.Position < B.Position; });
	return Result;
}
