// Ultimate Racing V2 - free roam: drive the open world with the garage car, collect coins, day/night cycle.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Core/URPerfRecorder.h"
#include "URFreeRoamGameMode.generated.h"

class AURFreeRoamWorld;

/**
 *  Command line (testing): -URVehicle=<Id>  -URAutoTest (drive for a while, report coins and quit)
 *                          -URStuntTest (with -URAutoTest: jump every stunt park feature, check landings, tricks and nitro)
 *                          -URPerfTour (with -URAutoTest: visit city / downtown / highway / countryside viewpoints and log measured frame times)
 */
UCLASS(Config = Game)
class AURFreeRoamGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AURFreeRoamGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;
	virtual void RestartPlayer(AController* NewPlayer) override;

protected:

	/** Real minutes per in-game day */
	UPROPERTY(Config, EditAnywhere, Category = "Free Roam")
	float DayLengthMinutes = 24.0f;

	UPROPERTY(Config, EditAnywhere, Category = "Free Roam")
	float StartTimeOfDay = 16.0f;

	/** Bonus for finding every coin in the world */
	UPROPERTY(Config, EditAnywhere, Category = "Free Roam")
	int32 AllCoinsBonus = 10000;

private:

	FName ResolveVehicle() const;
	void CheckMilestones();

	/** AI cars cruising the ring highway */
	void SpawnTraffic();

	UPROPERTY(Config, EditAnywhere, Category = "Free Roam")
	int32 NumTrafficCars = (PLATFORM_IOS || PLATFORM_ANDROID) ? 8 : 12;

	UPROPERTY()
	TObjectPtr<AURFreeRoamWorld> WorldGen;

	bool bAutoTest = false;
	float AutoTestTime = 0.0f;
	int32 AutoTestCoinsBefore = 0;
	int32 AutoTestRemainingBefore = 0;
	float AutoTestSpawnZ = -1000.0f;
	float MilestoneTimer = 0.0f;
	FName CommandLineVehicle;

	void TickPerfTour(float DeltaSeconds);
	bool bPerfTour = false;
	float PerfTourTime = 0.0f;
	int32 PerfTourStop = -1;
	FURPerfRecorder Perf;

	/** -URStuntTest (with -URAutoTest): drive each stunt park feature with scripted inputs, log the landings and quit */
	void TickStuntTest(float DeltaSeconds);
	bool bStuntTest = false;
	int32 StuntRun = -1;
	float StuntRunTime = 0.0f;
	bool bStuntLanded = false;
	bool bStuntWasAirborne = false;
	int32 StuntPasses = 0;
	int32 StuntBoostChecks = 0;
	FString StuntReport;
	FDelegateHandle StuntHandle;
	float StuntBoostStartSpeed = 0.0f;
	float StuntBoostStartAmount = 0.0f;
	int32 StuntLastScore = 0;
	bool bStuntLastCrashed = false;
	float StuntLastAir = 0.0f;
	int32 StuntLastTricks = 0;
};
