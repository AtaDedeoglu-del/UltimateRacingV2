// Ultimate Racing V2 - stunt / trick rules.

#include "Core/URStunts.h"

void FURStunts::Evaluate(FURTrickResult& Result)
{
	Result.Flips = CountTurns(Result.FlipDegrees);
	Result.Rolls = CountTurns(Result.RollDegrees);
	Result.Spins = CountTurns(Result.SpinDegrees);

	if (Result.bCrashed || Result.AirTime < MinAirTime)
	{
		Result.Score = 0;
		return;
	}

	float Score = Result.AirTime * 150.0f + Result.DistanceCm / 100.0f * 4.0f + Result.HeightCm / 100.0f * 10.0f;
	Score += Result.Flips * 1000.0f + Result.Rolls * 800.0f + Result.Spins * 500.0f;

	// combos: every extra kind of trick in one jump adds 50 %
	const int32 Kinds = (Result.Flips > 0) + (Result.Rolls > 0) + (Result.Spins > 0);
	if (Kinds > 1)
	{
		Score *= 1.0f + 0.5f * (Kinds - 1);
	}
	if (Result.bCleanLanding)
	{
		Score *= 1.25f;
	}
	Result.Score = FMath::RoundToInt(Score / 10.0f) * 10;
}

namespace
{
	FString Counted(int32 Count, const TCHAR* Name)
	{
		switch (Count)
		{
		case 0: return FString();
		case 1: return Name;
		case 2: return FString(TEXT("DOUBLE ")) + Name;
		case 3: return FString(TEXT("TRIPLE ")) + Name;
		default: return FString::Printf(TEXT("%dx %s"), Count, Name);
		}
	}
}

FString FURStunts::Describe(const FURTrickResult& Result)
{
	if (Result.bCrashed)
	{
		return TEXT("CRASH LANDING");
	}

	TArray<FString> Parts;
	if (Result.Flips > 0)
	{
		Parts.Add(Counted(Result.Flips, TEXT("FLIP")));
	}
	if (Result.Rolls > 0)
	{
		Parts.Add(Counted(Result.Rolls, TEXT("BARREL ROLL")));
	}
	if (Result.Spins > 0)
	{
		Parts.Add(FString::Printf(TEXT("%d SPIN"), Result.Spins * 360));
	}
	if (Parts.Num() == 0)
	{
		Parts.Add(Result.AirTime >= 2.0f ? TEXT("HUGE AIR") : (Result.AirTime >= 1.2f ? TEXT("BIG AIR") : TEXT("AIR")));
	}
	FString Text = FString::Join(Parts, TEXT(" + "));
	if (Result.bCleanLanding)
	{
		Text += TEXT("  -  CLEAN LANDING");
	}
	return Text;
}

float FURStunts::BoostReward(const FURTrickResult& Result)
{
	if (Result.bCrashed || Result.AirTime < MinAirTime)
	{
		return 0.0f;
	}
	return FMath::Clamp(Result.AirTime * 0.12f + (Result.Flips + Result.Rolls + Result.Spins) * 0.25f, 0.0f, 1.0f);
}
