// Ultimate Racing V2 - travelling between the menu, races, free roam and multiplayer sessions.

#include "Core/URGameFlow.h"
#include "Core/URProfileSubsystem.h"
#include "Core/URChampionshipSubsystem.h"
#include "Core/URUpgrades.h"
#include "Core/URCareer.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "UltimateRacingV2.h"

FString FURGameFlow::MakeRaceOptions(int32 Laps, int32 Opponents, EURAIDifficulty Difficulty, EURRaceMode Mode, int32 Track)
{
	return FString::Printf(TEXT("URLaps=%d?URAI=%d?URDifficulty=%s?URMode=%s?URTrack=%d"), FMath::Clamp(Laps, 1, 50), FMath::Clamp(Opponents, 0, 11),
		*StaticEnum<EURAIDifficulty>()->GetNameStringByValue(static_cast<int64>(Difficulty)),
		*StaticEnum<EURRaceMode>()->GetNameStringByValue(static_cast<int64>(Mode)), FMath::Clamp(Track, 0, 2));
}

void FURGameFlow::StartRace(const UObject* WorldContext, int32 Laps, int32 Opponents, EURAIDifficulty Difficulty, EURRaceMode Mode, int32 Track)
{
	UE_LOG(LogUltimateRacingV2, Log, TEXT("GameFlow: start race (%d laps, %d AI, mode %d, track %d)"), Laps, Opponents, static_cast<int32>(Mode), Track);
	if (UURChampionshipSubsystem* Championship = UURChampionshipSubsystem::Get(WorldContext))
	{
		Championship->Cancel();
	}
	UGameplayStatics::OpenLevel(WorldContext, FName(TestCircuitMap), true, MakeRaceOptions(Laps, Opponents, Difficulty, Mode, Track));
}

void FURGameFlow::StartChampionship(const UObject* WorldContext, int32 Laps, int32 Opponents, EURAIDifficulty Difficulty)
{
	UURChampionshipSubsystem* Championship = UURChampionshipSubsystem::Get(WorldContext);
	if (!Championship)
	{
		return;
	}
	Championship->Start(3, Laps, FMath::Max(Opponents, 1), static_cast<int32>(Difficulty));
	UGameplayStatics::OpenLevel(WorldContext, FName(TestCircuitMap), true, Championship->GetNextRoundOptions());
}

void FURGameFlow::StartCareerEvent(const UObject* WorldContext, const FURCareerEvent& Event)
{
	UE_LOG(LogUltimateRacingV2, Log, TEXT("GameFlow: career event %s"), *Event.Id.ToString());
	if (UURChampionshipSubsystem* Championship = UURChampionshipSubsystem::Get(WorldContext))
	{
		Championship->Cancel();
	}
	UGameplayStatics::OpenLevel(WorldContext, FName(TestCircuitMap), true, FURCareer::MakeOptions(Event));
}

void FURGameFlow::StartFreeRoam(const UObject* WorldContext)
{
	UE_LOG(LogUltimateRacingV2, Log, TEXT("GameFlow: free roam"));
	UGameplayStatics::OpenLevel(WorldContext, FName(FreeRoamMap), true);
}

void FURGameFlow::HostRace(const UObject* WorldContext, int32 Laps, int32 Opponents, EURAIDifficulty Difficulty, EURRaceMode Mode, int32 Track)
{
	UE_LOG(LogUltimateRacingV2, Log, TEXT("GameFlow: hosting race"));
	UGameplayStatics::OpenLevel(WorldContext, FName(TestCircuitMap), true, TEXT("listen?") + MakeRaceOptions(Laps, Opponents, Difficulty, Mode, Track));
}

bool FURGameFlow::JoinRace(const UObject* WorldContext, const FString& Address)
{
	FString Trimmed = Address.TrimStartAndEnd();
	// only host names / IPs with an optional port; anything else is rejected before travelling
	for (const TCHAR C : Trimmed)
	{
		if (!(FChar::IsAlnum(C) || C == '.' || C == ':' || C == '-'))
		{
			return false;
		}
	}
	if (Trimmed.IsEmpty())
	{
		return false;
	}

	APlayerController* PC = UGameplayStatics::GetPlayerController(WorldContext, 0);
	if (!PC)
	{
		return false;
	}

	// tell the server which car this player selected in the garage
	FString Url = Trimmed;
	if (const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(WorldContext))
	{
		const FName Car = Profile->GetSelectedVehicle();
		Url += FString::Printf(TEXT("?URCar=%s?URMod=%s"), *Car.ToString(), *FURUpgrades::ToOptionString(Profile->GetCustomization(Car)));
	}
	UE_LOG(LogUltimateRacingV2, Log, TEXT("GameFlow: joining %s"), *Url);
	PC->ClientTravel(Url, TRAVEL_Absolute);
	return true;
}

void FURGameFlow::ReturnToMainMenu(const UObject* WorldContext)
{
	UGameplayStatics::SetGamePaused(WorldContext, false);
	UGameplayStatics::OpenLevel(WorldContext, FName(MainMenuMap), true);
}

void FURGameFlow::QuitGame(const UObject* WorldContext)
{
	UKismetSystemLibrary::QuitGame(WorldContext, UGameplayStatics::GetPlayerController(WorldContext, 0), EQuitPreference::Quit, false);
}
