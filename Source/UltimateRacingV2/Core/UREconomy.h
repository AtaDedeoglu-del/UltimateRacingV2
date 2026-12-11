// Ultimate Racing V2 - coin economy rules (pure functions, unit tested).

#pragma once

#include "CoreMinimal.h"

/** Inputs needed to price a race result */
struct FURRaceRewardInput
{
	int32 Position = 1;
	int32 NumRacers = 1;
	int32 Laps = 1;
	/** 0 Easy .. 3 Expert */
	int32 Difficulty = 1;
	bool bNewLapRecord = false;
	bool bFinished = true;
};

/** Itemised reward so the results screen can explain it */
struct FURRaceRewardBreakdown
{
	int32 Base = 0;
	int32 PositionBonus = 0;
	int32 RecordBonus = 0;
	int32 Total() const { return Base + PositionBonus + RecordBonus; }
};

struct FUREconomy
{
	/** Coins a new profile starts with */
	static constexpr int32 StartingCoins = 15000;

	/** Coins for a world collectible */
	static constexpr int32 WorldCoinValue = 250;

	/** Coins for a new lap record on a track */
	static constexpr int32 LapRecordBonus = 750;

	static FURRaceRewardBreakdown ComputeRaceReward(const FURRaceRewardInput& In)
	{
		FURRaceRewardBreakdown Out;
		if (!In.bFinished || In.NumRacers <= 0)
		{
			return Out;
		}

		static const float DifficultyScale[] = { 0.8f, 1.0f, 1.3f, 1.6f };
		const float Difficulty = DifficultyScale[FMath::Clamp(In.Difficulty, 0, 3)];

		// solo runs (no opponents) pay half: they are practice
		const float FieldScale = In.NumRacers > 1 ? 1.0f : 0.5f;

		Out.Base = FMath::RoundToInt(400.0f * FMath::Clamp(In.Laps, 1, 20) * Difficulty * FieldScale);

		if (In.NumRacers > 1)
		{
			static const float PodiumScale[] = { 1.5f, 0.8f, 0.4f };
			if (In.Position >= 1 && In.Position <= 3)
			{
				Out.PositionBonus = FMath::RoundToInt(Out.Base * PodiumScale[In.Position - 1]);
			}
		}

		Out.RecordBonus = In.bNewLapRecord ? LapRecordBonus : 0;
		return Out;
	}

	/** EURRaceMode::Drift as an integer (Core does not depend on the race module headers) */
	static constexpr int32 DriftModeIndex = 2;

	/** Drift event payout: 1 coin per 25 points, capped */
	static int32 ComputeDriftReward(int32 Score) { return FMath::Clamp(Score / 25, 0, 20000); }

	/** EURRaceMode::Drag as an integer */
	static constexpr int32 DragModeIndex = 5;

	/** Drag run payout (a run lasts ~10-15 s, so it pays far less than a lap): 120 x difficulty, doubled for a win against rivals */
	static FURRaceRewardBreakdown ComputeDragReward(int32 Position, int32 NumRacers, int32 Difficulty)
	{
		static const float DifficultyScale[] = { 0.8f, 1.0f, 1.3f, 1.6f };
		FURRaceRewardBreakdown Out;
		Out.Base = FMath::RoundToInt(120.0f * DifficultyScale[FMath::Clamp(Difficulty, 0, 3)] * (NumRacers > 1 ? 1.0f : 0.5f));
		Out.PositionBonus = (NumRacers > 1 && Position == 1) ? Out.Base : 0;
		return Out;
	}

	/** Championship final bonus by overall position (1-based); 0 outside the podium */
	static int32 GetChampionshipBonus(int32 Position) { return Position == 1 ? 25000 : (Position == 2 ? 12000 : (Position == 3 ? 6000 : 0)); }

	/** Bonus for reaching a number of race wins (milestones); 0 if WinCount is not a milestone */
	static int32 GetWinMilestoneBonus(int32 WinCount)
	{
		switch (WinCount)
		{
		case 1:  return 2500;
		case 5:  return 7500;
		case 10: return 15000;
		case 25: return 40000;
		case 50: return 100000;
		default: return 0;
		}
	}
};
