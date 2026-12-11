// Ultimate Racing V2 - stunt / trick rules: what counts as a jump, flip, barrel roll or spin, and what it is worth.

#pragma once

#include "CoreMinimal.h"

/** One jump, measured from take-off to landing */
struct FURTrickResult
{
	float AirTime = 0.0f;			// seconds with no wheel touching
	float DistanceCm = 0.0f;		// horizontal distance from take-off to landing
	float HeightCm = 0.0f;			// highest point above the take-off point
	float FlipDegrees = 0.0f;		// accumulated rotation around the car's pitch axis (abs)
	float RollDegrees = 0.0f;		// ... roll axis
	float SpinDegrees = 0.0f;		// ... yaw axis
	bool bCrashed = false;			// landed on the roof / side
	bool bCleanLanding = false;		// landed on its wheels, nearly level

	int32 Flips = 0;
	int32 Rolls = 0;
	int32 Spins = 0;
	int32 Score = 0;
};

struct ULTIMATERACINGV2_API FURStunts
{
	/** Shorter hops are just bumps */
	static constexpr float MinAirTime = 0.5f;

	/** Full turns in an accumulated rotation; 320 degrees counts as a turn (landings are rarely exact) */
	static int32 CountTurns(float Degrees) { return FMath::FloorToInt((FMath::Abs(Degrees) + 40.0f) / 360.0f); }

	/** Fills Flips / Rolls / Spins / Score from the measured values */
	static void Evaluate(FURTrickResult& Result);

	/** "DOUBLE FLIP + 360 SPIN", "BIG AIR" ... */
	static FString Describe(const FURTrickResult& Result);

	/** Boost bar gained (0..1) */
	static float BoostReward(const FURTrickResult& Result);

	/** Coins paid in free roam */
	static int32 CoinReward(const FURTrickResult& Result) { return Result.bCrashed ? 0 : Result.Score / 20; }
};
