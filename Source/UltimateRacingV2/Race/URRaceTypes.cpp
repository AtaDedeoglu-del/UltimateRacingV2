// Ultimate Racing V2 - race state types and pure race rules.

#include "Race/URRaceTypes.h"

bool FURRaceRules::CrossedGate(const FVector& Prev, const FVector& Cur, const FURCheckpoint& Gate)
{
	const float PrevSide = FVector::DotProduct(Prev - Gate.Location, Gate.Forward);
	const float CurSide = FVector::DotProduct(Cur - Gate.Location, Gate.Forward);

	if (!(PrevSide < 0.0f && CurSide >= 0.0f))
	{
		return false;
	}

	// ignore teleports / huge jumps
	if (FVector::DistSquared(Prev, Cur) > FMath::Square(5000.0f))
	{
		return false;
	}

	const float Alpha = PrevSide / (PrevSide - CurSide);
	const FVector CrossPoint = FMath::Lerp(Prev, Cur, Alpha);
	const float Lateral = FMath::Abs(FVector::DotProduct(CrossPoint - Gate.Location, Gate.Right));
	const float Vertical = FMath::Abs(CrossPoint.Z - Gate.Location.Z);

	return Lateral <= Gate.HalfWidth && Vertical <= 1500.0f;
}

bool FURRaceRules::IsAhead(const FURRacerState& A, const FURRacerState& B)
{
	if (A.bDNF != B.bDNF)
	{
		return !A.bDNF;
	}
	if (A.bFinished != B.bFinished)
	{
		return A.bFinished;
	}
	if (A.bFinished && B.bFinished)
	{
		return A.FinishTime < B.FinishTime;
	}
	if (A.CheckpointsPassed != B.CheckpointsPassed)
	{
		return A.CheckpointsPassed > B.CheckpointsPassed;
	}
	return A.DistanceToNext < B.DistanceToNext;
}

void FURRaceRules::AssignPositions(TArray<FURRacerState>& Racers)
{
	TArray<int32> Order;
	Order.Reserve(Racers.Num());
	for (int32 Index = 0; Index < Racers.Num(); ++Index)
	{
		Order.Add(Index);
	}

	Order.StableSort([&Racers](int32 A, int32 B) { return IsAhead(Racers[A], Racers[B]); });

	for (int32 Rank = 0; Rank < Order.Num(); ++Rank)
	{
		Racers[Order[Rank]].Position = Rank + 1;
	}
}

bool FURRaceRules::IsAheadSpeedTrap(const FURRacerState& A, const FURRacerState& B)
{
	if (A.bDNF != B.bDNF)
	{
		return !A.bDNF;
	}
	if (!FMath::IsNearlyEqual(A.SpeedTrapTotal, B.SpeedTrapTotal, 0.01f))
	{
		return A.SpeedTrapTotal > B.SpeedTrapTotal;
	}
	return IsAhead(A, B);
}

void FURRaceRules::AssignSpeedTrapPositions(TArray<FURRacerState>& Racers)
{
	TArray<int32> Order;
	Order.Reserve(Racers.Num());
	for (int32 Index = 0; Index < Racers.Num(); ++Index)
	{
		Order.Add(Index);
	}
	Order.StableSort([&Racers](int32 A, int32 B) { return IsAheadSpeedTrap(Racers[A], Racers[B]); });
	for (int32 Rank = 0; Rank < Order.Num(); ++Rank)
	{
		Racers[Order[Rank]].Position = Rank + 1;
	}
}

float FURRaceRules::CheckpointPaceKmh(int32 TrackLayout)
{
	// measured autopilot/AI averages (2026-12-10): Velocity Park ~101-111, Harbour Loop ~150-171, Canyon Ridge ~102 km/h
	switch (TrackLayout)
	{
	case 1: return 160.0f;
	case 2: return 105.0f;
	default: return 110.0f;
	}
}

float FURRaceRules::CheckpointBonusSeconds(float GateSpacingCm, int32 Difficulty, float PaceKmh)
{
	static const float PaceFraction[] = { 0.72f, 0.82f, 0.90f, 0.97f };
	const float Kmh = FMath::Max(PaceKmh, 20.0f) * PaceFraction[FMath::Clamp(Difficulty, 0, 3)];
	return FMath::Max(GateSpacingCm, 0.0f) / 100.0f / (Kmh / 3.6f);
}

bool FURRaceRules::AdvanceCheckpoint(FURRacerState& Racer, int32 NumCheckpoints, int32 TotalLaps, float Now, float RaceStartTime)
{
	if (Racer.bFinished || NumCheckpoints <= 0)
	{
		return false;
	}

	// first crossing of the start line after a standing start begins the timed lap sequence
	if (!Racer.bCrossedStart)
	{
		if (Racer.NextCheckpoint == 0)
		{
			Racer.bCrossedStart = true;
			Racer.NextCheckpoint = NumCheckpoints > 1 ? 1 : 0;
			Racer.CheckpointsPassed++;
		}
		return false;
	}

	Racer.CheckpointsPassed++;

	if (Racer.NextCheckpoint != 0)
	{
		Racer.NextCheckpoint = (Racer.NextCheckpoint + 1) % NumCheckpoints;
		return false;
	}

	// crossed the finish line with every sector done: lap complete
	const float LapTime = Now - Racer.LapStartTime;
	Racer.LastLap = LapTime;
	Racer.BestLap = (Racer.BestLap <= 0.0f) ? LapTime : FMath::Min(Racer.BestLap, LapTime);
	Racer.LapStartTime = Now;

	if (Racer.Lap >= TotalLaps)
	{
		Racer.bFinished = true;
		Racer.FinishTime = Now - RaceStartTime;
	}
	else
	{
		Racer.Lap++;
		Racer.NextCheckpoint = NumCheckpoints > 1 ? 1 : 0;
	}
	return true;
}

bool FURRaceRules::AdvancePointToPoint(FURRacerState& Racer, int32 NumGates, float Now, float RaceStartTime)
{
	if (Racer.bFinished || NumGates <= 0 || Racer.NextCheckpoint >= NumGates)
	{
		return false;
	}

	Racer.bCrossedStart = true;
	Racer.CheckpointsPassed++;
	Racer.NextCheckpoint++;

	if (Racer.NextCheckpoint < NumGates)
	{
		return false;
	}

	// the whole run is one timed "lap", so records and the results screen work like a circuit lap
	Racer.bFinished = true;
	Racer.FinishTime = Now - RaceStartTime;
	Racer.LastLap = Racer.FinishTime;
	Racer.BestLap = Racer.FinishTime;
	Racer.RemainingDistance = 0.0f;
	return true;
}

float FURRaceRules::DriftPointsPerSecond(float SlipDeg, float SpeedKmh)
{
	const float Slip = FMath::Abs(SlipDeg);
	// a drift needs real angle and speed; spinning out (very large angle) scores nothing
	if (Slip < 12.0f || Slip > 75.0f || SpeedKmh < 35.0f)
	{
		return 0.0f;
	}
	return SpeedKmh * FMath::Min(Slip, 50.0f) * 0.08f;
}

float FURRaceRules::DriftMultiplier(float ChainSeconds)
{
	return FMath::Clamp(1.0f + FMath::FloorToFloat(FMath::Max(ChainSeconds, 0.0f) / 2.0f) * 0.5f, 1.0f, 5.0f);
}

FString FURRaceRules::FormatTime(float Seconds)
{
	if (Seconds <= 0.0f)
	{
		return TEXT("-:--.---");
	}
	const int32 TotalMs = FMath::RoundToInt(Seconds * 1000.0f);
	const int32 Minutes = TotalMs / 60000;
	const int32 Secs = (TotalMs / 1000) % 60;
	const int32 Ms = TotalMs % 1000;
	return FString::Printf(TEXT("%d:%02d.%03d"), Minutes, Secs, Ms);
}
