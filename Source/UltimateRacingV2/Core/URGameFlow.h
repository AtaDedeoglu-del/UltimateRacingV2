// Ultimate Racing V2 - travelling between the menu, races, free roam and multiplayer sessions.

#pragma once

#include "CoreMinimal.h"
#include "Race/URRaceTypes.h"

class UObject;

struct FURGameFlow
{
	static constexpr const TCHAR* MainMenuMap = TEXT("/Game/UltimateRacing/Maps/MainMenu");
	static constexpr const TCHAR* TestCircuitMap = TEXT("/Game/UltimateRacing/Maps/TestCircuit");
	static constexpr const TCHAR* FreeRoamMap = TEXT("/Game/UltimateRacing/Maps/FreeRoam");

	/** Offline race on the test circuit with the garage-selected car */
	static void StartRace(const UObject* WorldContext, int32 Laps, int32 Opponents, EURAIDifficulty Difficulty, EURRaceMode Mode = EURRaceMode::Circuit, int32 Track = 0);

	/** Offline championship over the built-in circuits (3 rounds) */
	static void StartChampionship(const UObject* WorldContext, int32 Laps, int32 Opponents, EURAIDifficulty Difficulty);
	static constexpr const TCHAR* RaceMap = TestCircuitMap;

	/** Career event or mission (offline) */
	static void StartCareerEvent(const UObject* WorldContext, const struct FURCareerEvent& Event);

	static void StartFreeRoam(const UObject* WorldContext);

	/** Listen server: other players can join this machine's race */
	static void HostRace(const UObject* WorldContext, int32 Laps, int32 Opponents, EURAIDifficulty Difficulty, EURRaceMode Mode = EURRaceMode::Circuit, int32 Track = 0);

	/** Connects to a host by IP address or host name (port optional) */
	static bool JoinRace(const UObject* WorldContext, const FString& Address);

	static void ReturnToMainMenu(const UObject* WorldContext);

	static void QuitGame(const UObject* WorldContext);

	/** Builds ?URLaps=..?URAI=..?URDifficulty=.. */
	static FString MakeRaceOptions(int32 Laps, int32 Opponents, EURAIDifficulty Difficulty, EURRaceMode Mode = EURRaceMode::Circuit, int32 Track = 0);
};
