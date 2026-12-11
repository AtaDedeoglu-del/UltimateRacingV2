// Ultimate Racing V2 - performance upgrades and paint/rim options (pure rules, unit tested).
// Upgrades modify the car's physics spec before it is applied to Chaos, so they really change how it drives.

#pragma once

#include "CoreMinimal.h"
#include "Core/URTypes.h"

enum class EURUpgradeType : uint8
{
	Engine,
	Transmission,
	Brakes,
	Suspension,
	Tires,
	Count
};

struct FURPaintOption
{
	const TCHAR* Name;
	FLinearColor Color;
};

struct FURUpgrades
{
	static constexpr int32 MaxLevel = 3;
	static constexpr int32 NumTypes = static_cast<int32>(EURUpgradeType::Count);

	static const TCHAR* GetTypeName(EURUpgradeType Type);
	static const TCHAR* GetLevelName(int32 Level);
	/** Short description of what the next level does, e.g. "+8% torque, +3.5% top speed" */
	static FString DescribeEffect(EURUpgradeType Type);

	static int32 GetLevel(const FURVehicleCustomization& Custom, EURUpgradeType Type);
	static void SetLevel(FURVehicleCustomization& Custom, EURUpgradeType Type, int32 Level);

	/** Price of buying level TargetLevel (1..MaxLevel); scales with the car's price so hypercars cost more to tune */
	static int32 GetUpgradeCost(const FURVehicleSpec& Spec, EURUpgradeType Type, int32 TargetLevel);

	/** Returns the spec with all upgrade levels applied */
	static FURVehicleSpec ApplyToSpec(const FURVehicleSpec& Base, const FURVehicleCustomization& Custom);

	/** Performance index 100..999 from the (upgraded) spec, for menus */
	static int32 GetPerformanceIndex(const FURVehicleSpec& Spec);

	// ---- appearance ----
	static constexpr int32 PaintCost = 1500;
	static constexpr int32 RimCost = 1000;
	static TConstArrayView<FURPaintOption> GetPaintPalette();
	/** Index 0 = factory rims */
	static TConstArrayView<FURPaintOption> GetRimPalette();
	static const TCHAR* GetFinishName(int32 Finish);
	static constexpr int32 NumFinishes = 3;

	/** Rear spoilers built from simple shapes: 0 none, 1 ducktail lip, 2 GT wing, 3 swan-neck race wing */
	static constexpr int32 NumSpoilers = 4;
	static constexpr int32 SpoilerCost = 2500;
	static const TCHAR* GetSpoilerName(int32 Style);

	/** A random cosmetic look (paint colour, finish, rims, optional aero kit) for AI rivals and traffic; never changes performance */
	static FURVehicleCustomization MakeRandomLivery(FRandomStream& Random, bool bAllowAero = true);

	/** The paint a car shows: custom paint, else the catalog factory paint, else black (= keep the Blueprint's own) */
	static FLinearColor ResolvePaint(const FURVehicleSpec* Spec, const FURVehicleCustomization& Custom);

	// ---- travel options (multiplayer join URL) ----
	static FString ToOptionString(const FURVehicleCustomization& Custom);
	static bool FromOptionString(const FString& Text, FURVehicleCustomization& OutCustom);
	/** Clamps every field to its legal range (never trust values from the network) */
	static void Sanitize(FURVehicleCustomization& Custom);
};
