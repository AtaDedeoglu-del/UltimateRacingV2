// Ultimate Racing V2 - free roam: drive the open world with the garage car, collect coins, day/night cycle.

#include "World/URFreeRoamGameMode.h"
#include "World/URFreeRoamWorld.h"
#include "World/URAmbientLife.h"
#include "Race/URRaceTrack.h"
#include "AI/URAIRacerController.h"
#include "AI/URRacingDriverComponent.h"
#include "Environment/URSkyEnvironment.h"
#include "Core/URProfileSubsystem.h"
#include "Core/URStunts.h"
#include "Core/URUpgrades.h"
#include "Vehicles/URVehicleCatalog.h"
#include "UI/URHUD.h"
#include "UltimateRacingV2Pawn.h"
#include "UltimateRacingV2.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "UObject/ConstructorHelpers.h"

AURFreeRoamGameMode::AURFreeRoamGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	HUDClass = AURHUD::StaticClass();

	static ConstructorHelpers::FClassFinder<APlayerController> VehicleController(TEXT("/Game/VehicleTemplate/Blueprints/BP_VehicleAdvPlayerController"));
	if (VehicleController.Succeeded())
	{
		PlayerControllerClass = VehicleController.Class;
	}
}

void AURFreeRoamGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	const TCHAR* CommandLine = FCommandLine::Get();
	bAutoTest = FParse::Param(CommandLine, TEXT("URAutoTest"));
	bPerfTour = bAutoTest && FParse::Param(CommandLine, TEXT("URPerfTour"));
	bStuntTest = bAutoTest && FParse::Param(CommandLine, TEXT("URStuntTest"));
	if (bStuntTest)
	{
		bAutoTest = false;
		NumTrafficCars = 0;
	}
	FString VehicleArg;
	if (FParse::Value(CommandLine, TEXT("URVehicle="), VehicleArg))
	{
		CommandLineVehicle = FName(*VehicleArg);
	}

	UWorld* World = GetWorld();
	WorldGen = AURFreeRoamWorld::Find(this);
	if (!WorldGen)
	{
		WorldGen = World->SpawnActor<AURFreeRoamWorld>(AURFreeRoamWorld::StaticClass(), FTransform::Identity);
	}

	AURSkyEnvironment* Sky = nullptr;
	for (TActorIterator<AURSkyEnvironment> It(World); It; ++It)
	{
		Sky = *It;
		break;
	}
	if (!Sky && !AURSkyEnvironment::WorldHasSky(this))
	{
		Sky = World->SpawnActor<AURSkyEnvironment>(AURSkyEnvironment::StaticClass(), FTransform::Identity);
	}
	if (Sky)
	{
		Sky->SetTimeOfDay(StartTimeOfDay);
		Sky->SetDayLengthMinutes(DayLengthMinutes);
	}
}

FName AURFreeRoamGameMode::ResolveVehicle() const
{
	if (!CommandLineVehicle.IsNone())
	{
		return CommandLineVehicle;
	}
	if (const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
	{
		return Profile->GetSelectedVehicle();
	}
	return UURVehicleCatalog::Get()->DefaultPlayerVehicle;
}

UClass* AURFreeRoamGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpecOrDefault(ResolveVehicle()))
	{
		if (UClass* PawnClass = Spec->PawnClass.LoadSynchronous())
		{
			return PawnClass;
		}
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

APawn* AURFreeRoamGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	UClass* PawnClass = GetDefaultPawnClassForController(NewPlayer);
	if (!PawnClass)
	{
		return nullptr;
	}
	APawn* Pawn = GetWorld()->SpawnActorDeferred<APawn>(PawnClass, SpawnTransform, nullptr, GetInstigator(), ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(Pawn))
	{
		if (const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpecOrDefault(ResolveVehicle()))
		{
			Vehicle->SetVehicleId(Spec->Id);
			if (const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
			{
				Vehicle->SetCustomization(Profile->GetCustomization(Spec->Id));
			}
		}
		Vehicle->SetDriverName(TEXT("You"));
	}
	if (Pawn)
	{
		Pawn->FinishSpawning(SpawnTransform);
	}
	return Pawn;
}

void AURFreeRoamGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer || !WorldGen)
	{
		Super::RestartPlayer(NewPlayer);
		return;
	}
	RestartPlayerAtTransform(NewPlayer, WorldGen->GetSpawnTransform());
}

void AURFreeRoamGameMode::StartPlay()
{
	Super::StartPlay();

	if (WorldGen)
	{
		UE_LOG(LogUltimateRacingV2, Log, TEXT("FreeRoam: started, vehicle '%s', %d coins to find"), *ResolveVehicle().ToString(), WorldGen->GetNumCoinsRemaining());
	}

	AURAmbientLife::Ensure(this);
	SpawnTraffic();
}

void AURFreeRoamGameMode::SpawnTraffic()
{
	AURRaceTrack* Highway = WorldGen ? WorldGen->GetHighway() : nullptr;
	if (!Highway || Highway->GetTrackLength() <= 0.0f || NumTrafficCars <= 0)
	{
		return;
	}

	// road cars only (street / sports / off-road classes look like everyday traffic)
	const UURVehicleCatalog* Catalog = UURVehicleCatalog::Get();
	TArray<const FURVehicleSpec*> Pool;
	for (const EURVehicleClass Class : { EURVehicleClass::Street, EURVehicleClass::Sports, EURVehicleClass::OffRoad })
	{
		Pool.Append(Catalog->GetVehiclesOfClass(Class));
	}
	if (Pool.Num() == 0)
	{
		return;
	}

	UWorld* World = GetWorld();
	FRandomStream Random(31337);
	const float LaneOffset = 550.0f;
	int32 Spawned = 0;
	for (int32 Index = 0; Index < NumTrafficCars; ++Index)
	{
		const FURVehicleSpec* Spec = Pool[Random.RandRange(0, Pool.Num() - 1)];
		UClass* PawnClass = Spec->PawnClass.LoadSynchronous();
		if (!PawnClass)
		{
			continue;
		}

		const float Distance = Highway->GetTrackLength() * (Index + Random.FRandRange(0.1f, 0.6f)) / NumTrafficCars;
		const float Lane = (Index % 2 == 0) ? LaneOffset : -LaneOffset;
		const FVector Location = Highway->GetLocationAtDistance(Distance) + Highway->GetRightAtDistance(Distance) * Lane + FVector(0, 0, 80.0f);
		const FTransform Transform(Highway->GetDirectionAtDistance(Distance).Rotation(), Location);

		AUltimateRacingV2Pawn* Car = World->SpawnActorDeferred<AUltimateRacingV2Pawn>(PawnClass, Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Car)
		{
			continue;
		}
		Car->SetVehicleId(Spec->Id);
		Car->SetCustomization(FURUpgrades::MakeRandomLivery(Random, false));
		Car->SetDriverName(TEXT("Traffic"));
		Car->FinishSpawning(Transform);

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AURAIRacerController* Controller = World->SpawnActor<AURAIRacerController>(AURAIRacerController::StaticClass(), Transform, Params);
		Controller->SetDriverProfile(TEXT("Traffic"), 0.55f, Lane);
		Controller->Possess(Car);
		if (UURRacingDriverComponent* Driver = Controller->GetDriver())
		{
			Driver->bTraffic = true;
			Driver->MaxSpeedKmh = Random.FRandRange(75.0f, 115.0f);
		}
		++Spawned;
	}
	UE_LOG(LogUltimateRacingV2, Log, TEXT("FreeRoam: %d traffic cars on the highway"), Spawned);
}

void AURFreeRoamGameMode::CheckMilestones()
{
	UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this);
	if (!Profile || !WorldGen)
	{
		return;
	}

	// exploration milestones (paid once each)
	static const int32 CoinMilestones[] = { 10, 25 };
	for (int32 Count : CoinMilestones)
	{
		if (Profile->GetNumWorldCoinsCollected() >= Count)
		{
			Profile->CompleteChallenge(FName(*FString::Printf(TEXT("Coins_%d"), Count)), Count * 100);
		}
	}
	if (WorldGen->GetNumCoinsTotal() > 0 && WorldGen->GetNumCoinsRemaining() == 0)
	{
		Profile->CompleteChallenge(TEXT("Coins_All"), AllCoinsBonus);
	}

	static const int32 DistanceMilestones[] = { 10, 50, 100 };
	for (int32 Km : DistanceMilestones)
	{
		if (Profile->GetDistanceDrivenKm() >= Km)
		{
			Profile->CompleteChallenge(FName(*FString::Printf(TEXT("Distance_%dkm"), Km)), Km * 50);
		}
	}
}

void AURFreeRoamGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	MilestoneTimer -= DeltaSeconds;
	if (MilestoneTimer <= 0.0f)
	{
		MilestoneTimer = 1.0f;
		CheckMilestones();
	}

	if (bAutoTest)
	{
		const float Previous = AutoTestTime;
		AutoTestTime += DeltaSeconds;
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		AUltimateRacingV2Pawn* Vehicle = PC ? Cast<AUltimateRacingV2Pawn>(PC->GetPawn()) : nullptr;
		UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this);

		// after the car has settled on the road, move it onto a coin and check it gets paid
		if (Previous < 4.0f && AutoTestTime >= 4.0f && Vehicle && WorldGen && Profile)
		{
			AutoTestCoinsBefore = Profile->GetCoins();
			AutoTestRemainingBefore = WorldGen->GetNumCoinsRemaining();
			AutoTestSpawnZ = Vehicle->GetActorLocation().Z;
			FVector CoinLocation;
			if (WorldGen->GetAnyCoinLocation(CoinLocation))
			{
				Vehicle->TeleportVehicle(FTransform(Vehicle->GetActorRotation(), CoinLocation + FVector(0, 0, 20.0f)));
			}
		}

		if (AutoTestTime > 8.0f)
		{
			bAutoTest = false;
			const bool bSettled = AutoTestSpawnZ > -50.0f && AutoTestSpawnZ < 200.0f;	// resting on the road, not fallen through
			const bool bCollected = Profile && WorldGen && Profile->GetCoins() > AutoTestCoinsBefore && WorldGen->GetNumCoinsRemaining() == AutoTestRemainingBefore - 1;
			const bool bOk = WorldGen && Vehicle && WorldGen->GetNumCoinsTotal() > 0 && bSettled && bCollected;
			UE_LOG(LogUltimateRacingV2, Display, TEXT("URAutoTest: %s (free roam: pawn %s settled z=%.0f, coins in world %d -> %d of %d, balance %d -> %d)"),
				bOk ? TEXT("PASS") : TEXT("FAIL"), Vehicle ? *Vehicle->GetName() : TEXT("none"), AutoTestSpawnZ,
				AutoTestRemainingBefore, WorldGen ? WorldGen->GetNumCoinsRemaining() : 0, WorldGen ? WorldGen->GetNumCoinsTotal() : 0,
				AutoTestCoinsBefore, Profile ? Profile->GetCoins() : 0);
			GLog->Flush();
			if (!bPerfTour)
			{
				FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
			}
		}
	}
	else if (bPerfTour)
	{
		TickPerfTour(DeltaSeconds);
	}
	else if (bStuntTest)
	{
		TickStuntTest(DeltaSeconds);
	}
}

namespace URStuntTest
{
	enum class EAirInput : uint8 { None, FrontFlip, BarrelRoll };
	struct FRun
	{
		const TCHAR* Name;
		AURFreeRoamWorld::EStuntFeature Feature;
		float RunUp;		// cm before the feature
		float SpeedKmh;		// launch speed
		EAirInput Air;
		bool bMustBeClean;	// no input runs should land on the wheels (arcade auto-level)
		bool bNeedTrick;	// input runs must score the trick
	};
	using EF = AURFreeRoamWorld::EStuntFeature;
	static const FRun Runs[] = {
		{ TEXT("small kicker"),   EF::SmallKicker,   3000.0f,  80.0f, EAirInput::None,       true,  false },
		{ TEXT("medium kicker"),  EF::MediumKicker,  3000.0f,  95.0f, EAirInput::None,       true,  false },
		{ TEXT("big kicker"),     EF::BigKicker,     3000.0f, 110.0f, EAirInput::None,       true,  false },
		{ TEXT("mega jump"),      EF::MegaJump,      3000.0f, 125.0f, EAirInput::None,       true,  false },
		{ TEXT("mega jump flip"), EF::MegaJump,      3000.0f, 125.0f, EAirInput::FrontFlip,  false, true  },
		{ TEXT("barrel roll"),    EF::BarrelRoll,    3000.0f, 100.0f, EAirInput::None,       false, false },
		{ TEXT("big kicker roll"),EF::BigKicker,     3000.0f, 110.0f, EAirInput::BarrelRoll, false, true  },
		{ TEXT("quarter pipe"),   EF::QuarterPipe,   3000.0f,  90.0f, EAirInput::None,       false, false },
		{ TEXT("rollercoaster"),  EF::Rollercoaster, 3000.0f, 100.0f, EAirInput::None,       false, false },
		{ TEXT("hump road"),      EF::HumpRoad,      3000.0f, 130.0f, EAirInput::None,       false, false },
	};
	static constexpr int32 NumRuns = UE_ARRAY_COUNT(Runs);
	static constexpr float RunSeconds = 12.0f;
}

void AURFreeRoamGameMode::TickStuntTest(float DeltaSeconds)
{
	using namespace URStuntTest;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AUltimateRacingV2Pawn* Vehicle = PC ? Cast<AUltimateRacingV2Pawn>(PC->GetPawn()) : nullptr;
	if (!Vehicle || !WorldGen)
	{
		return;
	}
	if (!StuntHandle.IsValid())
	{
		StuntHandle = Vehicle->OnTrickLanded.AddLambda([this](const FURTrickResult& Result)
		{
			// hops right after the scripted launch (the car is dropped a few cm) are not the feature
			if (StuntRun < 0 || StuntRunTime < 1.6f)
			{
				return;
			}
			bStuntLanded = true;
			StuntLastScore = Result.Score;
			bStuntLastCrashed = Result.bCrashed;
			StuntLastAir = Result.AirTime;
			StuntLastTricks = Result.Flips + Result.Rolls + Result.Spins;
		});
	}

	StuntRunTime += DeltaSeconds;
	const float Speed = Vehicle->GetVelocity().Size();

	// run -1: settle, then nitro check on the flat lot (2 s of boost must add speed and drain the tank)
	if (StuntRun < 0)
	{
		if (StuntRunTime < 3.0f)
		{
			return;
		}
		if (StuntBoostChecks == 0)
		{
			const FTransform Start = WorldGen->GetStuntRunUp(EF::MegaJump, 12000.0f);
			Vehicle->TeleportVehicle(Start);
			Vehicle->GetMesh()->SetPhysicsLinearVelocity(Start.GetRotation().GetForwardVector() * (60.0f / 0.036f));
			Vehicle->DoThrottle(1.0f);
			Vehicle->AddBoost(1.0f);
			StuntBoostChecks = 1;
			StuntRunTime = 3.0f;
			return;
		}
		if (StuntBoostChecks == 1 && StuntRunTime >= 3.6f)
		{
			StuntBoostStartSpeed = Speed;
			StuntBoostStartAmount = Vehicle->GetBoostAmount();
			Vehicle->SetPlayerBoost(true);
			StuntBoostChecks = 2;
			return;
		}
		if (StuntBoostChecks == 2 && StuntRunTime >= 5.6f)
		{
			const bool bWasBoosting = Vehicle->IsBoosting();
			Vehicle->SetPlayerBoost(false);
			const float Gain = (Speed - StuntBoostStartSpeed) * 0.036f;
			const bool bOk = bWasBoosting && Vehicle->GetBoostAmount() < StuntBoostStartAmount - 0.3f && Gain > 10.0f;
			StuntPasses += bOk ? 1 : 0;
			StuntReport += FString::Printf(TEXT("\n  nitro: %s (%.0f -> %.0f km/h in 2 s, tank %.2f -> %.2f)"), bOk ? TEXT("PASS") : TEXT("FAIL"),
				StuntBoostStartSpeed * 0.036f, Speed * 0.036f, StuntBoostStartAmount, Vehicle->GetBoostAmount());
			StuntRun = 0;
			StuntRunTime = 0.0f;
			bStuntLanded = false;
			bStuntWasAirborne = false;
			Vehicle->DoThrottle(0.0f);
			Vehicle->TeleportVehicle(WorldGen->GetStuntRunUp(Runs[0].Feature, Runs[0].RunUp));
		}
		return;
	}

	if (StuntRun >= NumRuns)
	{
		return;
	}
	const FRun& Run = Runs[StuntRun];

	// 0.5 s after the teleport: launch at the run speed, hold the throttle
	if (StuntRunTime - DeltaSeconds < 0.5f && StuntRunTime >= 0.5f)
	{
		const FTransform Start = WorldGen->GetStuntRunUp(Run.Feature, Run.RunUp);
		Vehicle->TeleportVehicle(Start);
		Vehicle->GetMesh()->SetPhysicsLinearVelocity(Start.GetRotation().GetForwardVector() * (Run.SpeedKmh / 0.036f));
		Vehicle->DoThrottle(1.0f);
		Vehicle->DoSteering(0.0f);
		Vehicle->DoHandbrakeStop();
		bStuntLanded = false;
		bStuntWasAirborne = false;
	}

	// -URShots: pictures of the run-up (crowd), the flight and the landing
	if (FParse::Param(FCommandLine::Get(), TEXT("URShots")))
	{
		for (const float ShotTime : { 1.2f, 2.2f, 3.0f })
		{
			if (StuntRunTime - DeltaSeconds < ShotTime && StuntRunTime >= ShotTime && (StuntRun == 0 || StuntRun == 2 || StuntRun == 4 || StuntRun == 7))
			{
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("URShots/stunt_%d_%.0f.png"), StuntRun, ShotTime * 10.0f), true, false);
			}
		}
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("URStuntTrace")) && FMath::FloorToInt(StuntRunTime * 5.0f) != FMath::FloorToInt((StuntRunTime - DeltaSeconds) * 5.0f))
	{
		const FVector L = Vehicle->GetActorLocation();
		const FRotator R = Vehicle->GetActorRotation();
		UE_LOG(LogUltimateRacingV2, Display, TEXT("StuntTrace %s t=%.1f pos=(%.0f,%.0f,%.0f) v=%.0f km/h rot(p%.0f y%.0f r%.0f) air=%d airrot=%s thr=%.1f"),
			Run.Name, StuntRunTime, L.X, L.Y, L.Z, Speed * 0.036f, R.Pitch, R.Yaw, R.Roll, Vehicle->IsAirborne() ? 1 : 0,
			*Vehicle->GetAirRotationDegrees().ToCompactString(), 0.0f);
	}

	// scripted air input: flip / roll until most of a turn is done, then let go so auto-level can catch the landing
	if (Vehicle->IsAirborne() && StuntRunTime > 1.2f)
	{
		bStuntWasAirborne = true;
		const FVector Rot = Vehicle->GetAirRotationDegrees();
		if (Run.Air == EAirInput::FrontFlip)
		{
			Vehicle->DoThrottle(FMath::Abs(Rot.Y) < 270.0f ? 1.0f : 0.0f);
		}
		else if (Run.Air == EAirInput::BarrelRoll)
		{
			const bool bRolling = FMath::Abs(Rot.X) < 270.0f;
			Vehicle->DoThrottle(0.0f);
			Vehicle->DoSteering(bRolling ? 1.0f : 0.0f);
			if (bRolling) { Vehicle->DoHandbrakeStart(); } else { Vehicle->DoHandbrakeStop(); }
		}
		else
		{
			Vehicle->DoThrottle(0.0f);
		}
	}
	else
	{
		Vehicle->DoThrottle(1.0f);
		Vehicle->DoSteering(0.0f);
		Vehicle->DoHandbrakeStop();
	}

	const bool bTimeout = StuntRunTime >= RunSeconds;
	if (!(bStuntLanded && StuntRunTime > 1.0f) && !bTimeout)
	{
		return;
	}

	bool bOk = bStuntLanded && StuntLastAir >= 0.5f;
	if (Run.bMustBeClean)
	{
		bOk = bOk && !bStuntLastCrashed;
	}
	if (Run.bNeedTrick)
	{
		bOk = bOk && !bStuntLastCrashed && StuntLastTricks > 0;
	}
	StuntPasses += bOk ? 1 : 0;
	StuntReport += FString::Printf(TEXT("\n  %s: %s (%s, air %.2f s, tricks %d, %d pts%s)"), Run.Name, bOk ? TEXT("PASS") : TEXT("FAIL"),
		bStuntLanded ? TEXT("landed") : (bStuntWasAirborne ? TEXT("never landed") : TEXT("never took off")),
		StuntLastAir, StuntLastTricks, StuntLastScore, bStuntLastCrashed ? TEXT(", crashed") : TEXT(""));

	Vehicle->DoThrottle(0.0f);
	Vehicle->DoSteering(0.0f);
	Vehicle->DoHandbrakeStop();
	StuntLastAir = 0.0f;
	StuntLastTricks = 0;
	StuntLastScore = 0;
	bStuntLastCrashed = false;
	++StuntRun;
	StuntRunTime = 0.0f;
	if (StuntRun < NumRuns)
	{
		Vehicle->TeleportVehicle(WorldGen->GetStuntRunUp(Runs[StuntRun].Feature, Runs[StuntRun].RunUp));
		return;
	}

	const int32 Total = NumRuns + 1;
	UE_LOG(LogUltimateRacingV2, Display, TEXT("URAutoTest: %s (stunt park: %d/%d checks, total tricks %d)%s"),
		StuntPasses == Total ? TEXT("PASS") : TEXT("FAIL"), StuntPasses, Total, Vehicle->GetTotalTricks(), *StuntReport);
	GLog->Flush();
	FPlatformMisc::RequestExitWithStatus(false, StuntPasses == Total ? 0 : 1);
}

void AURFreeRoamGameMode::TickPerfTour(float DeltaSeconds)
{
	static constexpr float StopSeconds = 8.0f;
	PerfTourTime += DeltaSeconds;
	Perf.Sample();

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AUltimateRacingV2Pawn* Vehicle = PC ? Cast<AUltimateRacingV2Pawn>(PC->GetPawn()) : nullptr;
	if (!Vehicle || !WorldGen)
	{
		return;
	}

	// viewpoints: city street, downtown looking along the avenue, city edge looking in, ring highway, countryside
	const FTransform Spawn = WorldGen->GetSpawnTransform();
	const float City = WorldGen->GetCityHalfSize();
	struct FStop { FVector Location; float Yaw; };
	const FStop Stops[] = {
		{ Spawn.GetLocation(), Spawn.Rotator().Yaw },
		{ Spawn.GetLocation(), Spawn.Rotator().Yaw + 90.0f },
		{ FVector(City * 0.95f, Spawn.GetLocation().Y, 0.0f), 180.0f },
		{ FVector(90000.0f, 0.0f, 0.0f), 90.0f },
		{ FVector(150000.0f, 150000.0f, 0.0f), -135.0f },
	};
	const int32 NumStops = UE_ARRAY_COUNT(Stops);

	const float PreviousTime = PerfTourTime - DeltaSeconds;
	const int32 Stop = FMath::FloorToInt(PerfTourTime / StopSeconds);

	// visual check: one screenshot per stop once the camera and streaming have settled
	const float ShotTime = Stop * StopSeconds + 5.0f;
	if (Stop < NumStops && PreviousTime < ShotTime && PerfTourTime >= ShotTime && FParse::Param(FCommandLine::Get(), TEXT("URShots")))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("URShots/freeroam_%d.png"), Stop), true, false);
	}
	if (Stop >= NumStops)
	{
		bPerfTour = false;
		UE_LOG(LogUltimateRacingV2, Display, TEXT("%s"), *Perf.Summarize(TEXT("free roam tour")));
		GLog->Flush();
		FPlatformMisc::RequestExitWithStatus(false, 0);
		return;
	}
	if (Stop != PerfTourStop)
	{
		if (PerfTourStop >= 0)
		{
			// per-stop summary (warm-up trimming does not apply to short stops)
			UE_LOG(LogUltimateRacingV2, Display, TEXT("URPerfTour: stop %d done"), PerfTourStop);
		}
		PerfTourStop = Stop;
		FVector Location = Stops[Stop].Location;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(URPerfTour), false, Vehicle);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Location + FVector(0, 0, 50000.0f), Location - FVector(0, 0, 50000.0f), ECC_Visibility, Params))
		{
			Location.Z = Hit.ImpactPoint.Z;
		}
		Vehicle->TeleportVehicle(FTransform(FRotator(0.0f, Stops[Stop].Yaw, 0.0f), Location + FVector(0, 0, 60.0f)));
		UE_LOG(LogUltimateRacingV2, Display, TEXT("URPerfTour: stop %d at %s"), Stop, *Location.ToCompactString());
	}
}
