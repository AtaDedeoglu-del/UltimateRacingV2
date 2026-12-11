// Ultimate Racing V2 - performance upgrades and paint/rim options.

#include "Core/URUpgrades.h"

namespace
{
	const FURPaintOption PaintPalette[] = {
		{ TEXT("Blaze Orange"),   FLinearColor(1.0f, 0.095f, 0.0f) },
		{ TEXT("Racing Red"),     FLinearColor(0.70f, 0.01f, 0.01f) },
		{ TEXT("Crimson"),        FLinearColor(0.32f, 0.0f, 0.02f) },
		{ TEXT("Sunburst Yellow"),FLinearColor(1.0f, 0.62f, 0.0f) },
		{ TEXT("Lime"),           FLinearColor(0.35f, 0.80f, 0.02f) },
		{ TEXT("Forest Green"),   FLinearColor(0.02f, 0.18f, 0.05f) },
		{ TEXT("Teal"),           FLinearColor(0.0f, 0.38f, 0.38f) },
		{ TEXT("Sky Blue"),       FLinearColor(0.12f, 0.45f, 1.0f) },
		{ TEXT("Deep Blue"),      FLinearColor(0.01f, 0.04f, 0.35f) },
		{ TEXT("Violet"),         FLinearColor(0.25f, 0.03f, 0.55f) },
		{ TEXT("Hot Pink"),       FLinearColor(1.0f, 0.06f, 0.35f) },
		{ TEXT("Pearl White"),    FLinearColor(0.85f, 0.85f, 0.82f) },
		{ TEXT("Silver"),         FLinearColor(0.45f, 0.47f, 0.50f) },
		{ TEXT("Gunmetal"),       FLinearColor(0.08f, 0.09f, 0.10f) },
		{ TEXT("Midnight Black"), FLinearColor(0.012f, 0.012f, 0.014f) },
		{ TEXT("Bronze"),         FLinearColor(0.42f, 0.18f, 0.05f) },
	};

	const FURPaintOption RimPalette[] = {
		{ TEXT("Factory"),  FLinearColor::Black },
		{ TEXT("Silver"),   FLinearColor(0.60f, 0.62f, 0.65f) },
		{ TEXT("Black"),    FLinearColor(0.01f, 0.01f, 0.01f) },
		{ TEXT("Gold"),     FLinearColor(0.80f, 0.50f, 0.08f) },
		{ TEXT("Gunmetal"), FLinearColor(0.07f, 0.08f, 0.09f) },
		{ TEXT("White"),    FLinearColor(0.85f, 0.85f, 0.85f) },
		{ TEXT("Orange"),   FLinearColor(1.0f, 0.20f, 0.0f) },
		{ TEXT("Bronze"),   FLinearColor(0.40f, 0.20f, 0.06f) },
	};

	// cost weighting per upgrade type
	const float TypeCostScale[] = { 1.4f, 1.0f, 0.8f, 0.9f, 1.0f };
}

const TCHAR* FURUpgrades::GetTypeName(EURUpgradeType Type)
{
	switch (Type)
	{
	case EURUpgradeType::Engine:       return TEXT("Engine");
	case EURUpgradeType::Transmission: return TEXT("Transmission");
	case EURUpgradeType::Brakes:       return TEXT("Brakes");
	case EURUpgradeType::Suspension:   return TEXT("Chassis");
	case EURUpgradeType::Tires:        return TEXT("Tyres");
	default:                           return TEXT("?");
	}
}

const TCHAR* FURUpgrades::GetLevelName(int32 Level)
{
	switch (Level)
	{
	case 0:  return TEXT("Stock");
	case 1:  return TEXT("Street");
	case 2:  return TEXT("Sport");
	case 3:  return TEXT("Race");
	default: return TEXT("?");
	}
}

FString FURUpgrades::DescribeEffect(EURUpgradeType Type)
{
	switch (Type)
	{
	case EURUpgradeType::Engine:       return TEXT("+8% torque, +3.5% top speed / level");
	case EURUpgradeType::Transmission: return TEXT("-20% shift time, +3% final drive / level");
	case EURUpgradeType::Brakes:       return TEXT("+15% brake torque / level");
	case EURUpgradeType::Suspension:   return TEXT("+3% grip, -2.5% weight, downforce / level");
	case EURUpgradeType::Tires:        return TEXT("+7% tyre grip / level");
	default:                           return FString();
	}
}

int32 FURUpgrades::GetLevel(const FURVehicleCustomization& Custom, EURUpgradeType Type)
{
	switch (Type)
	{
	case EURUpgradeType::Engine:       return Custom.EngineLevel;
	case EURUpgradeType::Transmission: return Custom.TransmissionLevel;
	case EURUpgradeType::Brakes:       return Custom.BrakeLevel;
	case EURUpgradeType::Suspension:   return Custom.SuspensionLevel;
	case EURUpgradeType::Tires:        return Custom.TireLevel;
	default:                           return 0;
	}
}

void FURUpgrades::SetLevel(FURVehicleCustomization& Custom, EURUpgradeType Type, int32 Level)
{
	Level = FMath::Clamp(Level, 0, MaxLevel);
	switch (Type)
	{
	case EURUpgradeType::Engine:       Custom.EngineLevel = Level; break;
	case EURUpgradeType::Transmission: Custom.TransmissionLevel = Level; break;
	case EURUpgradeType::Brakes:       Custom.BrakeLevel = Level; break;
	case EURUpgradeType::Suspension:   Custom.SuspensionLevel = Level; break;
	case EURUpgradeType::Tires:        Custom.TireLevel = Level; break;
	default: break;
	}
}

int32 FURUpgrades::GetUpgradeCost(const FURVehicleSpec& Spec, EURUpgradeType Type, int32 TargetLevel)
{
	if (TargetLevel < 1 || TargetLevel > MaxLevel || Type >= EURUpgradeType::Count)
	{
		return 0;
	}
	// 2,000 minimum (starter car), otherwise 5% of the car's price per level step
	const float Base = FMath::Max(2000.0f, Spec.Price * 0.05f);
	const float Raw = Base * TypeCostScale[static_cast<int32>(Type)] * TargetLevel;
	// round to 50 coins
	return FMath::RoundToInt(Raw / 50.0f) * 50;
}

FURVehicleSpec FURUpgrades::ApplyToSpec(const FURVehicleSpec& Base, const FURVehicleCustomization& InCustom)
{
	FURVehicleCustomization Custom = InCustom;
	Sanitize(Custom);

	FURVehicleSpec Spec = Base;

	const float Engine = static_cast<float>(Custom.EngineLevel);
	Spec.MaxTorqueNm *= 1.0f + 0.08f * Engine;
	Spec.TopSpeedKmh *= 1.0f + 0.035f * Engine;
	Spec.MaxRPM += 150.0f * Engine;

	const float Gearbox = static_cast<float>(Custom.TransmissionLevel);
	Spec.ShiftTime = FMath::Max(0.05f, Spec.ShiftTime * (1.0f - 0.2f * Gearbox));
	Spec.FinalDrive *= 1.0f + 0.03f * Gearbox;

	Spec.BrakeTorque *= 1.0f + 0.15f * Custom.BrakeLevel;

	const float Suspension = static_cast<float>(Custom.SuspensionLevel);
	const float Tires = static_cast<float>(Custom.TireLevel);
	const float GripScale = (1.0f + 0.03f * Suspension) * (1.0f + 0.07f * Tires);
	Spec.FrontGrip *= GripScale;
	Spec.RearGrip *= GripScale;
	Spec.MassKg *= 1.0f - 0.025f * Suspension;
	Spec.DownforceCoefficient += 0.03f * Suspension;

	return Spec;
}

int32 FURUpgrades::GetPerformanceIndex(const FURVehicleSpec& Spec)
{
	const float Rating = Spec.GetSpeedRating() * 0.3f + Spec.GetAccelerationRating() * 0.3f + Spec.GetHandlingRating() * 0.25f + Spec.GetBrakingRating() * 0.15f;
	return FMath::Clamp(FMath::RoundToInt(100.0f + Rating * 90.0f), 100, 999);
}

TConstArrayView<FURPaintOption> FURUpgrades::GetPaintPalette()
{
	return MakeArrayView(PaintPalette);
}

TConstArrayView<FURPaintOption> FURUpgrades::GetRimPalette()
{
	return MakeArrayView(RimPalette);
}

const TCHAR* FURUpgrades::GetFinishName(int32 Finish)
{
	switch (Finish)
	{
	case 1:  return TEXT("Metallic");
	case 2:  return TEXT("Matte");
	default: return TEXT("Gloss");
	}
}

FURVehicleCustomization FURUpgrades::MakeRandomLivery(FRandomStream& Random, bool bAllowAero)
{
	FURVehicleCustomization Livery;
	const float Pick = Random.FRand();
	if (Pick < 0.35f)
	{
		// a named shop colour
		Livery.PaintColor = PaintPalette[Random.RandRange(0, UE_ARRAY_COUNT(PaintPalette) - 1)].Color;
	}
	else if (Pick < 0.5f)
	{
		// greys, from near-black graphite to bright white (never exactly black: black means "factory paint")
		const uint8 Grey = static_cast<uint8>(Random.RandRange(18, 245));
		Livery.PaintColor = FLinearColor(FColor(Grey, Grey, static_cast<uint8>(FMath::Min(255, Grey + 4))));
	}
	else
	{
		// any hue, from pastel to deep
		const uint8 Hue = static_cast<uint8>(Random.RandRange(0, 255));
		const uint8 Sat = static_cast<uint8>(Random.RandRange(140, 255));
		const uint8 Val = static_cast<uint8>(Random.RandRange(90, 255));
		Livery.PaintColor = FLinearColor::MakeFromHSV8(Hue, Sat, Val);
	}
	Livery.PaintFinish = Random.RandRange(0, NumFinishes - 1);
	Livery.RimStyle = Random.RandRange(0, UE_ARRAY_COUNT(RimPalette) - 1);
	Livery.SpoilerStyle = bAllowAero ? Random.RandRange(0, NumSpoilers - 1) : 0;
	return Livery;
}

FLinearColor FURUpgrades::ResolvePaint(const FURVehicleSpec* Spec, const FURVehicleCustomization& Custom)
{
	if (!Custom.PaintColor.Equals(FLinearColor::Black, 0.0001f))
	{
		return Custom.PaintColor;
	}
	return Spec ? Spec->DefaultPaint : FLinearColor::Black;
}

FString FURUpgrades::ToOptionString(const FURVehicleCustomization& Custom)
{
	// compact and URL safe: levels, finish, rim, paint as hex, spoiler (no '?', '=' or spaces)
	const FColor Paint = Custom.PaintColor.ToFColor(false);
	return FString::Printf(TEXT("%d%d%d%d%d-%d-%d-%02X%02X%02X-%d"),
		Custom.EngineLevel, Custom.TransmissionLevel, Custom.BrakeLevel, Custom.SuspensionLevel, Custom.TireLevel,
		Custom.PaintFinish, Custom.RimStyle, Paint.R, Paint.G, Paint.B, Custom.SpoilerStyle);
}

const TCHAR* FURUpgrades::GetSpoilerName(int32 Style)
{
	switch (Style)
	{
	case 1:  return TEXT("Front splitter");
	case 2:  return TEXT("Splitter + skirts");
	case 3:  return TEXT("Full aero kit");
	default: return TEXT("None");
	}
}

bool FURUpgrades::FromOptionString(const FString& Text, FURVehicleCustomization& OutCustom)
{
	TArray<FString> Parts;
	Text.ParseIntoArray(Parts, TEXT("-"));
	// 4 parts = older builds without a spoiler field, 5 = with spoiler
	if ((Parts.Num() != 4 && Parts.Num() != 5) || Parts[0].Len() != 5 || Parts[3].Len() != 6)
	{
		return false;
	}
	if (Parts.Num() == 5 && !Parts[4].IsNumeric())
	{
		return false;
	}
	for (const TCHAR Ch : Parts[0])
	{
		if (!FChar::IsDigit(Ch))
		{
			return false;
		}
	}
	if (!Parts[1].IsNumeric() || !Parts[2].IsNumeric())
	{
		return false;
	}
	for (const TCHAR Ch : Parts[3])
	{
		if (!FChar::IsHexDigit(Ch))
		{
			return false;
		}
	}

	FURVehicleCustomization Custom;
	Custom.EngineLevel = Parts[0][0] - TEXT('0');
	Custom.TransmissionLevel = Parts[0][1] - TEXT('0');
	Custom.BrakeLevel = Parts[0][2] - TEXT('0');
	Custom.SuspensionLevel = Parts[0][3] - TEXT('0');
	Custom.TireLevel = Parts[0][4] - TEXT('0');
	Custom.PaintFinish = FCString::Atoi(*Parts[1]);
	Custom.RimStyle = FCString::Atoi(*Parts[2]);
	const FColor Paint = FColor::FromHex(Parts[3]);
	// linear 8-bit, the same encoding ToOptionString uses
	Custom.PaintColor = FLinearColor(Paint.R / 255.0f, Paint.G / 255.0f, Paint.B / 255.0f, 1.0f);
	Custom.SpoilerStyle = Parts.Num() == 5 ? FCString::Atoi(*Parts[4]) : 0;
	Sanitize(Custom);
	OutCustom = Custom;
	return true;
}

void FURUpgrades::Sanitize(FURVehicleCustomization& Custom)
{
	Custom.EngineLevel = FMath::Clamp(Custom.EngineLevel, 0, MaxLevel);
	Custom.TransmissionLevel = FMath::Clamp(Custom.TransmissionLevel, 0, MaxLevel);
	Custom.BrakeLevel = FMath::Clamp(Custom.BrakeLevel, 0, MaxLevel);
	Custom.SuspensionLevel = FMath::Clamp(Custom.SuspensionLevel, 0, MaxLevel);
	Custom.TireLevel = FMath::Clamp(Custom.TireLevel, 0, MaxLevel);
	Custom.PaintFinish = FMath::Clamp(Custom.PaintFinish, 0, NumFinishes - 1);
	Custom.RimStyle = FMath::Clamp(Custom.RimStyle, 0, GetRimPalette().Num() - 1);
	Custom.SpoilerStyle = FMath::Clamp(Custom.SpoilerStyle, 0, NumSpoilers - 1);
	Custom.WindowTint = FMath::Clamp(Custom.WindowTint, 0.0f, 1.0f);
	Custom.PaintColor.R = FMath::Clamp(Custom.PaintColor.R, 0.0f, 1.0f);
	Custom.PaintColor.G = FMath::Clamp(Custom.PaintColor.G, 0.0f, 1.0f);
	Custom.PaintColor.B = FMath::Clamp(Custom.PaintColor.B, 0.0f, 1.0f);
	Custom.PaintColor.A = 1.0f;
}
