// Ultimate Racing V2 - circuit race game mode (offline AI racing; server-authoritative for multiplayer).

#include "Race/URRaceGameMode.h"
#include "Race/URRaceGameState.h"
#include "Race/URRaceTrack.h"
#include "AI/URAIRacerController.h"
#include "AI/URRacingDriverComponent.h"
#include "Environment/URSkyEnvironment.h"
#include "World/URAmbientLife.h"
#include "UI/URHUD.h"
#include "Vehicles/URVehicleCatalog.h"
#include "UltimateRacingV2Pawn.h"
#include "UltimateRacingV2.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/PlatformMisc.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "Core/URProfileSubsystem.h"
#include "Core/URChampionshipSubsystem.h"
#include "Core/UREconomy.h"
#include "Core/URGameFlow.h"
#include "Core/URUpgrades.h"
#include "Core/URCareer.h"
#include "UltimateRacingV2PlayerController.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "RHI.h"
#include "AudioMixerBlueprintLibrary.h"

AURRaceGameMode::AURRaceGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	GameStateClass = AURRaceGameState::StaticClass();
	HUDClass = AURHUD::StaticClass();

	// the template Blueprint controller carries the input mapping contexts
	static ConstructorHelpers::FClassFinder<APlayerController> VehicleController(TEXT("/Game/VehicleTemplate/Blueprints/BP_VehicleAdvPlayerController"));
	if (VehicleController.Succeeded())
	{
		PlayerControllerClass = VehicleController.Class;
	}

	AIDriverNames = { TEXT("Mara Voss"), TEXT("Kenji Arata"), TEXT("Lena Brook"), TEXT("Dario Sol"),
		TEXT("Ivo Halden"), TEXT("Sana Reyes"), TEXT("Tobias Rhee"), TEXT("Nadia Quill"), TEXT("Elio Marsh"), TEXT("Freya Lund"),
		TEXT("Rafa Ortiz"), TEXT("Juno Park"), TEXT("Milo Strand"), TEXT("Ayla Demir"), TEXT("Cass Moreau"), TEXT("Theo Lindqvist"),
		TEXT("Zara Okoye"), TEXT("Nico Varga"), TEXT("Imani Cole"), TEXT("Pavel Novak") };
}

void AURRaceGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// race options from the travel URL (set by the menus), e.g. ?URLaps=3?URAI=5?URDifficulty=Hard
	if (UGameplayStatics::HasOption(Options, TEXT("URLaps")))
	{
		NumLaps = UGameplayStatics::GetIntOption(Options, TEXT("URLaps"), NumLaps);
	}
	if (UGameplayStatics::HasOption(Options, TEXT("URAI")))
	{
		NumAIOpponents = UGameplayStatics::GetIntOption(Options, TEXT("URAI"), NumAIOpponents);
	}
	const FString UrlDifficulty = UGameplayStatics::ParseOption(Options, TEXT("URDifficulty"));
	if (!UrlDifficulty.IsEmpty())
	{
		const int64 Value = StaticEnum<EURAIDifficulty>()->GetValueByNameString(UrlDifficulty);
		if (Value != INDEX_NONE)
		{
			Difficulty = static_cast<EURAIDifficulty>(Value);
		}
	}

	// command line overrides (automated tests)
	const TCHAR* CommandLine = FCommandLine::Get();
	FParse::Value(CommandLine, TEXT("URLaps="), NumLaps);
	FParse::Value(CommandLine, TEXT("URAI="), NumAIOpponents);

	FString VehicleArg;
	if (FParse::Value(CommandLine, TEXT("URVehicle="), VehicleArg))
	{
		CommandLineVehicle = FName(*VehicleArg);
	}

	FString DifficultyArg;
	if (FParse::Value(CommandLine, TEXT("URDifficulty="), DifficultyArg))
	{
		const int64 Value = StaticEnum<EURAIDifficulty>()->GetValueByNameString(DifficultyArg);
		if (Value != INDEX_NONE)
		{
			Difficulty = static_cast<EURAIDifficulty>(Value);
		}
	}

	bAutopilot = FParse::Param(CommandLine, TEXT("URAutopilot"));
	bAutoTest = FParse::Param(CommandLine, TEXT("URAutoTest"));

	// mode and circuit (URL from the menus, command line for tests)
	FString ModeArg = UGameplayStatics::ParseOption(Options, TEXT("URMode"));
	FParse::Value(CommandLine, TEXT("URMode="), ModeArg);
	if (!ModeArg.IsEmpty())
	{
		const int64 Value = StaticEnum<EURRaceMode>()->GetValueByNameString(ModeArg);
		if (Value != INDEX_NONE)
		{
			RaceMode = static_cast<EURRaceMode>(Value);
		}
	}
	if (UGameplayStatics::HasOption(Options, TEXT("URTrack")))
	{
		TrackLayout = UGameplayStatics::GetIntOption(Options, TEXT("URTrack"), TrackLayout);
	}
	FParse::Value(CommandLine, TEXT("URTrack="), TrackLayout);

	// championship rounds are offline only and come from the championship subsystem
	const UURChampionshipSubsystem* Championship = UURChampionshipSubsystem::Get(this);
	bChampionship = UGameplayStatics::HasOption(Options, TEXT("URChamp")) && Championship && Championship->IsActive() && GetNetMode() == NM_Standalone;

	// test hook: -URChampionship starts a 3-round championship from the command line (this map load is round 1)
	if (!bChampionship && Championship && !Championship->IsActive() && FParse::Param(CommandLine, TEXT("URChampionship")) && GetNetMode() == NM_Standalone)
	{
		UURChampionshipSubsystem* MutableChampionship = UURChampionshipSubsystem::Get(this);
		MutableChampionship->Start(3, NumLaps, FMath::Max(NumAIOpponents, 1), static_cast<int32>(Difficulty));
		RaceMode = EURRaceMode::Circuit;
		TrackLayout = MutableChampionship->GetTrackForRound(1);
		bChampionship = true;
	}

	// career event / mission: the event decides everything (offline only)
	{
		FString CareerArg = UGameplayStatics::ParseOption(Options, TEXT("URCareer"));
		FParse::Value(CommandLine, TEXT("URCareer="), CareerArg);
		const FURCareerEvent* Event = CareerArg.IsEmpty() ? nullptr : FURCareer::FindEvent(FName(*CareerArg));
		if (Event && GetNetMode() == NM_Standalone && !bChampionship)
		{
			CareerEventId = Event->Id;
			RaceMode = Event->Mode;
			TrackLayout = Event->Track;
			NumLaps = Event->Laps;
			NumAIOpponents = Event->Opponents;
			Difficulty = Event->Difficulty;

			// the player's own car if it fits the event's class, otherwise the event's loaner
			CareerVehicle = Event->LoanerCar;
			const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this);
			const FURVehicleSpec* Own = Profile ? UURVehicleCatalog::Get()->FindSpec(Profile->GetSelectedVehicle()) : nullptr;
			if (!Event->bFixedCar && Own && Own->VehicleClass == Event->CarClass)
			{
				CareerVehicle = Own->Id;
			}
			UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: career event %s '%s', car %s"), *CareerEventId.ToString(), *Event->Name, *CareerVehicle.ToString());
		}
		else if (!CareerArg.IsEmpty())
		{
			UE_LOG(LogUltimateRacingV2, Warning, TEXT("Race: career event '%s' not found or not offline, running a normal race"), *CareerArg);
		}
	}

	switch (RaceMode)
	{
	case EURRaceMode::TimeTrial:
	case EURRaceMode::Drift:
	case EURRaceMode::Checkpoint:
		NumAIOpponents = 0;		// solo events
		break;
	case EURRaceMode::Elimination:
		NumAIOpponents = FMath::Max(NumAIOpponents, 3);
		NumLaps = FMath::Max(NumLaps, NumAIOpponents);	// one knock-out per lap, the last lap decides the winner
		break;
	case EURRaceMode::Sprint:
		NumLaps = 1;	// distance is fixed by the layout, laps do not apply
		break;
	case EURRaceMode::Drag:
		NumLaps = 1;
		NumAIOpponents = FMath::Min(NumAIOpponents, 3);	// four lanes
		TrackLayout = AURRaceTrack::DragStripLayout;
		break;
	default:
		break;
	}

	NumLaps = FMath::Clamp(NumLaps, 1, 50);
	NumAIOpponents = FMath::Clamp(NumAIOpponents, 0, 11);
	PlayerGridSlot = RaceMode == EURRaceMode::Drag ? 0 : NumAIOpponents / 2;

	EnsureTrackAndSky();
	if (Track && TrackLayout >= 0 && (TrackLayout < AURRaceTrack::GetNumPresetLayouts() || TrackLayout == AURRaceTrack::DragStripLayout))
	{
		Track->ApplyPresetLayout(TrackLayout);
	}
	else
	{
		TrackLayout = -1;
	}
	if (Track)
	{
		Track->SetSideBySideGrid(RaceMode == EURRaceMode::Drag);
		BuildPointToPointGates();
	}

	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: %d laps, %d AI (%s), player vehicle '%s'%s%s"),
		NumLaps, NumAIOpponents, *StaticEnum<EURAIDifficulty>()->GetNameStringByValue(static_cast<int64>(Difficulty)),
		*ResolvePlayerVehicleId().ToString(), bAutopilot ? TEXT(", autopilot") : TEXT(""), bAutoTest ? TEXT(", autotest") : TEXT(""));
}

void AURRaceGameMode::EnsureTrackAndSky()
{
	UWorld* World = GetWorld();

	Track = AURRaceTrack::FindTrack(this);
	if (!Track)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Track = World->SpawnActor<AURRaceTrack>(AURRaceTrack::StaticClass(), FTransform::Identity, Params);
		UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: no track in the level, spawned the default circuit"));
	}

	if (Track && Track->GetTrackLength() <= 0.0f)
	{
		Track->BuildTrack();
	}

	if (!AURSkyEnvironment::WorldHasSky(this))
	{
		World->SpawnActor<AURSkyEnvironment>(AURSkyEnvironment::StaticClass(), FTransform::Identity);
	}

	// crowds, flags, balloons and birds (cosmetic, not on dedicated servers)
	AURAmbientLife::Ensure(this);
}

void AURRaceGameMode::BuildPointToPointGates()
{
	RaceGates.Reset();
	RaceDistance = 0.0f;
	if (!FURRaceRules::IsPointToPoint(RaceMode) || !Track || Track->GetTrackLength() <= 0.0f)
	{
		return;
	}

	// sprint: from the grid round to the far side of the circuit (1.5 laps); drag: a quarter mile from the line
	RaceDistance = RaceMode == EURRaceMode::Drag ? 40234.0f : Track->GetTrackLength() * 1.5f;

	auto AddGate = [this](float Distance)
	{
		FURCheckpoint& Gate = RaceGates.AddDefaulted_GetRef();
		Gate.Distance = Track->WrapDistance(Distance);
		Gate.Location = Track->GetLocationAtDistance(Distance);
		Gate.Forward = Track->GetDirectionAtDistance(Distance);
		Gate.Right = Track->GetRightAtDistance(Distance);
		Gate.HalfWidth = Track->GetCorridorHalfWidth();
	};

	// intermediate gates stop shortcuts and keep positions right; the last gate is the finish
	const float Spacing = 20000.0f;
	for (float Distance = Spacing; Distance < RaceDistance - Spacing * 0.5f; Distance += Spacing)
	{
		AddGate(Distance);
	}
	AddGate(RaceDistance);

	Track->AddFinishGantry(RaceDistance);
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: %s over %.0f m with %d gates"),
		*StaticEnum<EURRaceMode>()->GetNameStringByValue(static_cast<int64>(RaceMode)), RaceDistance / 100.0f, RaceGates.Num());
}

AURRaceGameState* AURRaceGameMode::GetRaceState() const
{
	return GetGameState<AURRaceGameState>();
}

FName AURRaceGameMode::ResolvePlayerVehicleId() const
{
	if (!CareerVehicle.IsNone() && UURVehicleCatalog::Get()->FindSpec(CareerVehicle))
	{
		return CareerVehicle;
	}
	if (!CommandLineVehicle.IsNone())
	{
		return CommandLineVehicle;
	}
	// the local player's garage selection (host / offline)
	if (const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
	{
		if (!Profile->GetSelectedVehicle().IsNone())
		{
			return Profile->GetSelectedVehicle();
		}
	}
	if (!PlayerVehicleId.IsNone())
	{
		return PlayerVehicleId;
	}
	return UURVehicleCatalog::Get()->DefaultPlayerVehicle;
}

FName AURRaceGameMode::ResolveVehicleFor(const AController* Controller) const
{
	if (CommandLineVehicle.IsNone() && Controller)
	{
		// remote players send their garage selection in the join URL (?URCar=<Id>)
		if (const FName* Requested = RequestedVehicles.Find(Controller))
		{
			if (UURVehicleCatalog::Get()->FindSpec(*Requested))
			{
				return *Requested;
			}
		}
	}
	return ResolvePlayerVehicleId();
}

FString AURRaceGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
	const FString Result = Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);

	const FString Car = UGameplayStatics::ParseOption(Options, TEXT("URCar"));
	if (!Car.IsEmpty() && NewPlayerController && !NewPlayerController->IsLocalController())
	{
		RequestedVehicles.Add(NewPlayerController, FName(*Car));
		FURVehicleCustomization Custom;
		if (FURUpgrades::FromOptionString(UGameplayStatics::ParseOption(Options, TEXT("URMod")), Custom))
		{
			RequestedCustomization.Add(NewPlayerController, Custom);
		}
	}
	return Result;
}

FURVehicleCustomization AURRaceGameMode::ResolveCustomizationFor(const AController* Controller, FName VehicleId) const
{
	// remote players: what they sent when joining (only if it is for the car they are driving)
	if (Controller && !Controller->IsLocalController())
	{
		const FName* Requested = RequestedVehicles.Find(Controller);
		const FURVehicleCustomization* Custom = RequestedCustomization.Find(Controller);
		return (Requested && Custom && *Requested == VehicleId) ? *Custom : FURVehicleCustomization();
	}
	// local player: the profile
	if (const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
	{
		return Profile->GetCustomization(VehicleId);
	}
	return FURVehicleCustomization();
}

UClass* AURRaceGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpecOrDefault(ResolveVehicleFor(InController)))
	{
		if (UClass* PawnClass = Spec->PawnClass.LoadSynchronous())
		{
			return PawnClass;
		}
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

APawn* AURRaceGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	UClass* PawnClass = GetDefaultPawnClassForController(NewPlayer);
	if (!PawnClass)
	{
		return nullptr;
	}

	APawn* Pawn = GetWorld()->SpawnActorDeferred<APawn>(PawnClass, SpawnTransform, nullptr, GetInstigator(), ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Pawn)
	{
		return nullptr;
	}

	if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(Pawn))
	{
		if (const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpecOrDefault(ResolveVehicleFor(NewPlayer)))
		{
			Vehicle->SetVehicleId(Spec->Id);
			Vehicle->SetCustomization(ResolveCustomizationFor(NewPlayer, Spec->Id));
		}
		const APlayerState* PS = NewPlayer ? NewPlayer->GetPlayerState<APlayerState>() : nullptr;
		// offline the default player name is the computer name, so show "You" instead
		const bool bOnline = GetNetMode() != NM_Standalone;
		Vehicle->SetDriverName(bOnline && PS && !PS->GetPlayerName().IsEmpty() ? PS->GetPlayerName() : TEXT("You"));
	}

	Pawn->FinishSpawning(SpawnTransform);
	return Pawn;
}

void AURRaceGameMode::RestartPlayer(AController* NewPlayer)
{
	if (!NewPlayer || NewPlayer->IsPendingKillPending())
	{
		return;
	}

	if (!Track)
	{
		Super::RestartPlayer(NewPlayer);
		return;
	}

	// humans fill the player slot first, then any free slot
	int32 Slot = PlayerGridSlot;
	while (UsedGridSlots.Contains(Slot))
	{
		++Slot;
	}
	UsedGridSlots.Add(Slot);

	RestartPlayerAtTransform(NewPlayer, Track->GetGridTransform(Slot));

	AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(NewPlayer->GetPawn());
	if (!Vehicle)
	{
		return;
	}

	if (bAutopilot)
	{
		UURRacingDriverComponent* Driver = NewObject<UURRacingDriverComponent>(Vehicle, TEXT("Autopilot"));
		Driver->Skill = 0.85f;
		if (RaceMode == EURRaceMode::Drag)
		{
			const FVector Grid = Track->GetGridTransform(Slot).GetLocation();
			Driver->PreferredLateralOffset = Track->GetLateralOffset(Grid, Track->GetDistanceAtLocation(Grid));
			Driver->bHoldLane = true;
		}
		Driver->RegisterComponent();
	}

	const AURRaceGameState* RaceState = GetRaceState();
	if (!RaceState || RaceState->Phase == EURRacePhase::Waiting || RaceState->Phase == EURRacePhase::Countdown)
	{
		RegisterRacer(Vehicle, true, Vehicle->GetDriverDisplayName());
		Vehicle->SetInputLocked(true);
	}
}

void AURRaceGameMode::RegisterRacer(AUltimateRacingV2Pawn* Vehicle, bool bIsPlayer, const FString& Name)
{
	AURRaceGameState* RaceState = GetRaceState();
	if (!RaceState || !Vehicle || RaceState->FindRacer(Vehicle))
	{
		return;
	}

	FURRacerState& Racer = RaceState->Racers.AddDefaulted_GetRef();
	Racer.Vehicle = Vehicle;
	Racer.DisplayName = Name;
	Racer.VehicleId = Vehicle->GetVehicleId();
	Racer.bIsPlayer = bIsPlayer;
	Racer.Position = RaceState->Racers.Num();
}

float AURRaceGameMode::GetSkillForDifficulty(int32 Index) const
{
	float Base = 0.72f;
	switch (Difficulty)
	{
	case EURAIDifficulty::Easy:   Base = 0.55f; break;
	case EURAIDifficulty::Medium: Base = 0.72f; break;
	case EURAIDifficulty::Hard:   Base = 0.86f; break;
	case EURAIDifficulty::Expert: Base = 0.96f; break;
	}
	// spread the field a little so the AI do not drive as a train
	static const float Spread[] = { 0.04f, -0.03f, 0.0f, 0.05f, -0.05f, 0.02f, -0.01f, 0.03f, -0.04f, 0.01f, -0.02f };
	return FMath::Clamp(Base + Spread[Index % UE_ARRAY_COUNT(Spread)], 0.3f, 1.0f);
}

void AURRaceGameMode::SpawnAIOpponents()
{
	if (!Track || NumAIOpponents <= 0)
	{
		return;
	}

	const UURVehicleCatalog* Catalog = UURVehicleCatalog::Get();
	const FURVehicleSpec* PlayerSpec = Catalog->FindSpecOrDefault(ResolvePlayerVehicleId());
	if (!PlayerSpec)
	{
		UE_LOG(LogUltimateRacingV2, Warning, TEXT("Race: vehicle catalog is empty, no AI opponents spawned"));
		return;
	}

	// Every race draws a fresh random field: rival cars of the player's class, shuffled so no two rivals share a model
	// (and none drives the player's model) while the class has enough cars, each with its own random livery.
	// -URSeed=N makes the draw repeatable for tests.
	int32 Seed = static_cast<int32>(FDateTime::Now().GetTicks() & 0x7fffffff);
	FParse::Value(FCommandLine::Get(), TEXT("URSeed="), Seed);
	FRandomStream Random(Seed);

	TArray<const FURVehicleSpec*> Pool = Catalog->GetVehiclesOfClass(PlayerSpec->VehicleClass);
	if (Pool.Num() > NumAIOpponents)
	{
		Pool.Remove(PlayerSpec);
	}
	if (Pool.Num() == 0)
	{
		Pool.Add(PlayerSpec);
	}
	for (int32 Index = Pool.Num() - 1; Index > 0; --Index)
	{
		Pool.Swap(Index, Random.RandRange(0, Index));
	}
	TArray<FString> Names = AIDriverNames;
	for (int32 Index = Names.Num() - 1; Index > 0; --Index)
	{
		Names.Swap(Index, Random.RandRange(0, Index));
	}

	TArray<FLinearColor> UsedPaints;
	UWorld* World = GetWorld();
	int32 Slot = 0;
	for (int32 Index = 0; Index < NumAIOpponents; ++Index)
	{
		while (UsedGridSlots.Contains(Slot))
		{
			++Slot;
		}

		const FURVehicleSpec* Spec = Pool[Index % Pool.Num()];
		UClass* PawnClass = Spec->PawnClass.LoadSynchronous();
		if (!PawnClass)
		{
			UE_LOG(LogUltimateRacingV2, Warning, TEXT("Race: could not load pawn class for '%s'"), *Spec->Id.ToString());
			continue;
		}

		const FTransform GridTransform = Track->GetGridTransform(Slot);
		AUltimateRacingV2Pawn* Vehicle = World->SpawnActorDeferred<AUltimateRacingV2Pawn>(PawnClass, GridTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Vehicle)
		{
			continue;
		}
		UsedGridSlots.Add(Slot);

		const FString Name = Names.Num() > 0 ? Names[Index % Names.Num()] : FString::Printf(TEXT("AI %d"), Index + 1);
		Vehicle->SetVehicleId(Spec->Id);
		// stock performance (the AI is tuned for stock cars), but every rival gets its own random look
		// no two rivals in the same colour: redraw while the paint is close to one already on the grid
		FURVehicleCustomization Livery = FURUpgrades::MakeRandomLivery(Random);
		for (int32 Try = 0; Try < 12 && UsedPaints.ContainsByPredicate([&Livery](const FLinearColor& Used)
			{ return FLinearColor::Dist(Used, Livery.PaintColor) < 0.12f; }); ++Try)
		{
			Livery = FURUpgrades::MakeRandomLivery(Random);
		}
		UsedPaints.Add(Livery.PaintColor);
		Vehicle->SetCustomization(Livery);
		UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: rival %d '%s' drives %s (paint %s, finish %d, rims %d, aero %d)"),
			Index + 1, *Name, *Spec->DisplayName, *Livery.PaintColor.ToFColor(true).ToHex(), Livery.PaintFinish, Livery.RimStyle, Livery.SpoilerStyle);
		Vehicle->SetDriverName(Name);
		Vehicle->FinishSpawning(GridTransform);

		FActorSpawnParameters ControllerParams;
		ControllerParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AURAIRacerController* Controller = World->SpawnActor<AURAIRacerController>(AURAIRacerController::StaticClass(), GridTransform, ControllerParams);
		// drag: each car keeps the lane it starts in; otherwise each AI gets its own line
		const float LineOffset = RaceMode == EURRaceMode::Drag
			? Track->GetLateralOffset(GridTransform.GetLocation(), Track->GetDistanceAtLocation(GridTransform.GetLocation()))
			: ((Index % 3) - 1) * 150.0f;
		Controller->SetDriverProfile(Name, GetSkillForDifficulty(Index), LineOffset);
		Controller->Possess(Vehicle);
		if (UURRacingDriverComponent* Driver = Controller->GetDriver())
		{
			// every rival has a character: some attack and defend hard, some are smooth, some make the odd mistake
			FRandomStream Personality(GetTypeHash(Name) + 17);
			Driver->Aggression = Personality.FRandRange(0.2f, 0.95f);
			Driver->Consistency = Personality.FRandRange(0.7f, 0.97f);
			Driver->bHoldLane = RaceMode == EURRaceMode::Drag;
		}

		RegisterRacer(Vehicle, false, Name);
	}
}

void AURRaceGameMode::StartPlay()
{
	Super::StartPlay();

	AURRaceGameState* RaceState = GetRaceState();
	if (!RaceState)
	{
		UE_LOG(LogUltimateRacingV2, Error, TEXT("Race: game state is not an AURRaceGameState"));
		return;
	}

	const float Now = static_cast<float>(RaceState->GetServerWorldTimeSeconds());
	StartPlayTime = Now;

	RaceState->TotalLaps = NumLaps;
	RaceState->TrackName = Track ? Track->GetTrackName() : FString();
	RaceState->Mode = RaceMode;
	RaceState->TrackLayout = TrackLayout;
	RaceState->RaceDistance = RaceDistance;
	RaceState->bSideBySideGrid = RaceMode == EURRaceMode::Drag;
	RaceState->FinishLocation = RaceGates.Num() > 0 ? RaceGates.Last().Location : FVector::ZeroVector;
	RaceState->CareerEventId = CareerEventId;
	if (bChampionship)
	{
		const UURChampionshipSubsystem* Championship = UURChampionshipSubsystem::Get(this);
		RaceState->ChampionshipRound = Championship->GetCurrentRound();
		RaceState->ChampionshipRounds = Championship->GetNumRounds();
	}

	SpawnAIOpponents();

	RaceState->Phase = EURRacePhase::Countdown;
	RaceState->CountdownEndTime = Now + PreCountdownDelay + CountdownSeconds;
	LockAllVehicles(true);

	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: %s, %.0f m, %d checkpoints, %d racers on the grid"),
		*RaceState->TrackName, Track ? Track->GetTrackLength() / 100.0f : 0.0f, Track ? Track->GetCheckpoints().Num() : 0, RaceState->Racers.Num());
}

void AURRaceGameMode::LockAllVehicles(bool bLocked)
{
	if (const AURRaceGameState* RaceState = GetRaceState())
	{
		for (const FURRacerState& Racer : RaceState->Racers)
		{
			if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(Racer.Vehicle))
			{
				Vehicle->SetInputLocked(bLocked);
			}
		}
	}
}

void AURRaceGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AURRaceGameState* RaceState = GetRaceState();
	if (!RaceState || !Track)
	{
		return;
	}

	const float Now = static_cast<float>(RaceState->GetServerWorldTimeSeconds());

	// -URShots: screenshots during the race for visual checks
	if (bAutoTest && FParse::Param(FCommandLine::Get(), TEXT("URShots")))
	{
		static const float ShotTimes[] = { 3.0f, 9.0f, 16.0f, 26.0f, 40.0f };
		const float Elapsed = Now - StartPlayTime;
		for (int32 Shot = 0; Shot < UE_ARRAY_COUNT(ShotTimes); ++Shot)
		{
			if (Elapsed >= ShotTimes[Shot] && Elapsed - DeltaSeconds < ShotTimes[Shot])
			{
				FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("URShots/race_%d.png"), Shot), true, false);
			}
		}
	}

	// -URSoundTest: record what the player hears (engines, tyres, wind) to Saved/URSound/race.wav
	if (FParse::Param(FCommandLine::Get(), TEXT("URSoundTest")) && RaceState->Phase == EURRacePhase::Racing)
	{
		const float RaceTime = Now - RaceState->RaceStartTime;
		if (SoundTestStage == 0 && RaceTime > 1.0f)
		{
			UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 12.0f);
			SoundTestStage = 1;
			UE_LOG(LogUltimateRacingV2, Display, TEXT("URSoundTest: recording started"));
		}
		else if (SoundTestStage == 1 && RaceTime > 13.0f)
		{
			UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("race"), FPaths::ProjectSavedDir() / TEXT("URSound"));
			SoundTestStage = 2;
			UE_LOG(LogUltimateRacingV2, Display, TEXT("URSoundTest: recording saved to %s"), *(FPaths::ProjectSavedDir() / TEXT("URSound/race.wav")));
		}
	}

	switch (RaceState->Phase)
	{
	case EURRacePhase::Countdown:
		if (Now >= RaceState->CountdownEndTime)
		{
			BeginRacing(Now);
		}
		break;

	case EURRacePhase::Racing:
		UpdateRacers(Now);
		if (bAutoTest)
		{
			Perf.Sample();
		}
		break;

	case EURRacePhase::Finished:
		if (bAutoTest && !bAutoTestReported && Now - RaceState->RaceEndTime > 2.0f)
		{
			const UURChampionshipSubsystem* Championship = UURChampionshipSubsystem::Get(this);
			if (bChampionship && Championship && Championship->IsActive() && !Championship->IsComplete())
			{
				// the autotest drives the whole championship: travel to the next round
				bAutoTestReported = true;
				UE_LOG(LogUltimateRacingV2, Display, TEXT("URAutoTest: championship round %d/%d done, next round"), Championship->GetRoundsRecorded(), Championship->GetNumRounds());
				RequestRestart(false);
			}
			else
			{
				if (bChampionship && Championship)
				{
					FString TableText;
					for (const FURChampionshipEntry& Entry : Championship->GetStandings())
					{
						TableText += FString::Printf(TEXT("%s %d, "), *Entry.Name, Entry.Points);
					}
					UE_LOG(LogUltimateRacingV2, Display, TEXT("URAutoTest: championship complete after %d rounds, player P%d bonus %d; standings: %s"),
						Championship->GetRoundsRecorded(), Championship->FinalPlayerPosition, Championship->FinalPlayerBonus, *TableText);
				}
				ReportAutoTestAndExit(false);
			}
		}
		break;

	default:
		break;
	}

	if (bAutoTest && !bAutoTestReported && Now - StartPlayTime > AutoTestTimeout)
	{
		ReportAutoTestAndExit(true);
	}
}

void AURRaceGameMode::BeginRacing(float Now)
{
	AURRaceGameState* RaceState = GetRaceState();
	RaceState->Phase = EURRacePhase::Racing;
	RaceState->RaceStartTime = Now;

	// checkpoint rush: the clock is sized from the gate spacing and the difficulty
	float StartClock = 0.0f;
	if (RaceMode == EURRaceMode::Checkpoint && Track && Track->GetCheckpoints().Num() > 0)
	{
		const float Spacing = Track->GetTrackLength() / Track->GetCheckpoints().Num();
		const float Pace = FURRaceRules::CheckpointPaceKmh(TrackLayout);
		CheckpointBonus = FURRaceRules::CheckpointBonusSeconds(Spacing, static_cast<int32>(Difficulty), Pace);
		StartClock = FURRaceRules::CheckpointStartSeconds(Spacing, static_cast<int32>(Difficulty), Pace);
		UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: checkpoint rush, %.1f s on the clock, +%.1f s per gate"), StartClock, CheckpointBonus);
	}

	for (FURRacerState& Racer : RaceState->Racers)
	{
		Racer.Lap = 1;
		Racer.LapStartTime = Now;
		Racer.NextCheckpoint = 0;
		Racer.bCrossedStart = false;
		Racer.bHasLastLocation = false;
		Racer.TimeLeft = StartClock;
	}

	LockAllVehicles(false);
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: GO!"));
}

void AURRaceGameMode::UpdateRacers(float Now)
{
	AURRaceGameState* RaceState = GetRaceState();
	const bool bPointToPoint = FURRaceRules::IsPointToPoint(RaceMode);
	const TArray<FURCheckpoint>& Checkpoints = bPointToPoint ? RaceGates : Track->GetCheckpoints();
	const int32 NumCheckpoints = Checkpoints.Num();
	if (NumCheckpoints == 0)
	{
		return;
	}

	const float DeltaSeconds = LastUpdateTime >= 0.0f ? FMath::Clamp(Now - LastUpdateTime, 0.0f, 0.25f) : 0.0f;
	LastUpdateTime = Now;

	for (FURRacerState& Racer : RaceState->Racers)
	{
		if (RaceMode == EURRaceMode::Drift && !Racer.bFinished && !Racer.bDNF)
		{
			UpdateDrift(Racer, DeltaSeconds);
		}
		const APawn* Vehicle = Racer.Vehicle;
		if (!IsValid(Vehicle))
		{
			if (!Racer.bFinished)
			{
				Racer.bDNF = true;
			}
			continue;
		}

		const FVector Location = Vehicle->GetActorLocation();

		if (bPointToPoint)
		{
			if (!Racer.bFinished && !Racer.bDNF && Racer.NextCheckpoint < NumCheckpoints)
			{
				if (Racer.bHasLastLocation && FURRaceRules::CrossedGate(Racer.LastLocation, Location, Checkpoints[Racer.NextCheckpoint]))
				{
					if (FURRaceRules::AdvancePointToPoint(Racer, NumCheckpoints, Now, RaceState->RaceStartTime))
					{
						if (const AUltimateRacingV2Pawn* Car = Cast<AUltimateRacingV2Pawn>(Vehicle))
						{
							Racer.TrapSpeedKmh = Car->GetSpeedKmh();
						}
						OnRacerFinished(Racer);
					}
				}
				if (!Racer.bFinished)
				{
					const int32 Next = Racer.NextCheckpoint;
					const float CarDistance = Track->GetDistanceAtLocation(Location);
					Racer.DistanceToNext = Track->WrapDistance(Checkpoints[Next].Distance - CarDistance);
					// gates are 200 m apart except the finish, which sits at RaceDistance
					const float GateRun = Next == NumCheckpoints - 1 ? RaceDistance : 20000.0f * (Next + 1);
					Racer.RemainingDistance = Racer.DistanceToNext + FMath::Max(0.0f, RaceDistance - GateRun);
				}
			}
			Racer.LastLocation = Location;
			Racer.bHasLastLocation = true;
			continue;
		}

		if (RaceMode == EURRaceMode::Checkpoint && !Racer.bFinished && !Racer.bDNF)
		{
			UpdateCheckpointClock(Racer, DeltaSeconds);
		}

		if (!Racer.bFinished && !Racer.bDNF)
		{
			if (Racer.bHasLastLocation && FURRaceRules::CrossedGate(Racer.LastLocation, Location, Checkpoints[Racer.NextCheckpoint]))
			{
				const int32 LapBefore = Racer.Lap;
				const int32 PassedBefore = Racer.CheckpointsPassed;
				const bool bLapDone = FURRaceRules::AdvanceCheckpoint(Racer, NumCheckpoints, RaceState->TotalLaps, Now, RaceState->RaceStartTime);
				// the first crossing of the start line (rolling off the grid) is not a camera / clock gate
				if (PassedBefore > 0 && Racer.CheckpointsPassed > PassedBefore)
				{
					OnGatePassed(Racer, Now);
				}
				if (bLapDone)
				{
					UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: %s completed lap %d in %s"), *Racer.DisplayName, LapBefore, *FURRaceRules::FormatTime(Racer.LastLap));
					if (Racer.bFinished)
					{
						if (RaceMode == EURRaceMode::Drift)
						{
							// bank the running chain at the flag
							Racer.DriftScore += Racer.DriftChain;
							Racer.DriftChain = 0;
							Racer.DriftChainExact = 0.0f;
						}
						OnRacerFinished(Racer);
					}
					// elimination: the first car to complete each lap triggers a knock-out (not on the final lap)
					if (RaceMode == EURRaceMode::Elimination && LapBefore > EliminationLapsDone && LapBefore < RaceState->TotalLaps)
					{
						EliminationLapsDone = LapBefore;
						EliminateLastPlace(LapBefore);
					}
				}
			}

			const float CarDistance = Track->GetDistanceAtLocation(Location);
			Racer.DistanceToNext = Track->WrapDistance(Checkpoints[Racer.NextCheckpoint].Distance - CarDistance);
		}

		Racer.LastLocation = Location;
		Racer.bHasLastLocation = true;
	}

	if (RaceMode == EURRaceMode::SpeedTrap)
	{
		FURRaceRules::AssignSpeedTrapPositions(RaceState->Racers);
	}
	else
	{
		FURRaceRules::AssignPositions(RaceState->Racers);
	}

	// finish conditions
	bool bAnyHuman = false;
	bool bAllHumansDone = true;
	bool bAllDone = true;
	for (const FURRacerState& Racer : RaceState->Racers)
	{
		const bool bDone = Racer.bFinished || Racer.bDNF;
		bAllDone &= bDone;
		if (Racer.bIsPlayer)
		{
			bAnyHuman = true;
			bAllHumansDone &= bDone;
		}
	}

	if (bAnyHuman && bAllHumansDone && LastHumanFinishTime < 0.0f)
	{
		LastHumanFinishTime = Now;
	}

	if (bAllDone || (LastHumanFinishTime >= 0.0f && Now - LastHumanFinishTime > FinishTimeout))
	{
		FinishRace(Now);
	}
}

void AURRaceGameMode::OnRacerFinished(FURRacerState& Racer)
{
	FString Extra;
	if (RaceMode == EURRaceMode::Drift)
	{
		Extra = FString::Printf(TEXT(", drift score %d"), Racer.DriftScore);
	}
	else if (RaceMode == EURRaceMode::Drag)
	{
		Extra = FString::Printf(TEXT(", trap speed %.1f km/h"), Racer.TrapSpeedKmh);
	}
	else if (RaceMode == EURRaceMode::SpeedTrap)
	{
		Extra = FString::Printf(TEXT(", camera total %.0f km/h"), Racer.SpeedTrapTotal);
	}
	else if (RaceMode == EURRaceMode::Checkpoint)
	{
		Extra = FString::Printf(TEXT(", %.1f s left"), Racer.TimeLeft);
	}
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: %s FINISHED, time %s, best lap %s%s"), *Racer.DisplayName,
		*FURRaceRules::FormatTime(Racer.FinishTime), *FURRaceRules::FormatTime(Racer.BestLap), *Extra);

	// speed trap: the order depends on everyone's camera total, so the result is sent when the race ends
	if (Racer.bIsPlayer && RaceMode != EURRaceMode::SpeedTrap)
	{
		// finishing order is final: everyone finished before this car is ahead of it
		int32 FinishPosition = 0;
		for (const FURRacerState& Other : GetRaceState()->Racers)
		{
			FinishPosition += Other.bFinished ? 1 : 0;
		}
		SendResultToPlayer(Racer, FinishPosition);
	}

	// slow cool-down lap driven by the AI
	if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(Racer.Vehicle))
	{
		UURRacingDriverComponent* Driver = Vehicle->FindComponentByClass<UURRacingDriverComponent>();
		if (!Driver)
		{
			Driver = NewObject<UURRacingDriverComponent>(Vehicle, TEXT("CoolDownDriver"));
			Driver->Skill = 0.6f;
			Driver->RegisterComponent();
		}
		Driver->bCoolDown = true;
	}
}

void AURRaceGameMode::FinishRace(float Now)
{
	AURRaceGameState* RaceState = GetRaceState();
	for (FURRacerState& Racer : RaceState->Racers)
	{
		if (!Racer.bFinished)
		{
			Racer.bDNF = true;
		}
	}
	if (RaceMode == EURRaceMode::SpeedTrap)
	{
		FURRaceRules::AssignSpeedTrapPositions(RaceState->Racers);
	}
	else
	{
		FURRaceRules::AssignPositions(RaceState->Racers);
	}

	// humans who did not finish still get their start recorded; speed trap results are only final now
	for (const FURRacerState& Racer : RaceState->Racers)
	{
		if (Racer.bIsPlayer && (!Racer.bFinished || RaceMode == EURRaceMode::SpeedTrap) && !Racer.bEliminated && !(RaceMode == EURRaceMode::Checkpoint && Racer.bDNF && Racer.TimeLeft <= 0.0f))
		{
			SendResultToPlayer(Racer, Racer.Position);
		}
	}

	RaceState->Phase = EURRacePhase::Finished;
	RaceState->RaceEndTime = Now;

	if (bChampionship)
	{
		RecordChampionshipRound();
	}

	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: results for %s"), *RaceState->TrackName);
	for (const FURRacerState* Racer : RaceState->GetStandings())
	{
		UE_LOG(LogUltimateRacingV2, Log, TEXT("  P%d  %-14s %-12s %s  best %s%s"), Racer->Position, *Racer->DisplayName, *Racer->VehicleId.ToString(),
			Racer->bDNF ? TEXT("DNF     ") : *FURRaceRules::FormatTime(Racer->FinishTime), *FURRaceRules::FormatTime(Racer->BestLap),
			Racer->bIsPlayer ? TEXT("  (player)") : TEXT(""));
	}
}

void AURRaceGameMode::SendResultToPlayer(const FURRacerState& Racer, int32 FinishPosition)
{
	const APawn* Vehicle = Racer.Vehicle;
	AUltimateRacingV2PlayerController* PC = Vehicle ? Cast<AUltimateRacingV2PlayerController>(Vehicle->GetController()) : nullptr;
	if (!PC)
	{
		return;
	}

	const AURRaceGameState* RaceState = GetRaceState();
	FURRaceResultReport Report;
	Report.TrackName = RaceState->TrackName;
	Report.VehicleId = Racer.VehicleId;
	Report.Position = FinishPosition;
	Report.NumRacers = RaceState->Racers.Num();
	// point-to-point events pay by distance: a sprint covers 1.5 laps, a drag run is priced separately by the profile
	Report.Laps = RaceMode == EURRaceMode::Sprint ? 2 : RaceState->TotalLaps;
	Report.Difficulty = static_cast<int32>(Difficulty);
	Report.BestLap = Racer.BestLap;
	Report.RaceTime = Racer.FinishTime;
	Report.bFinished = Racer.bFinished;
	Report.Mode = static_cast<int32>(RaceMode);
	Report.DriftScore = Racer.DriftScore;
	Report.TrapSpeedKmh = Racer.TrapSpeedKmh;
	Report.SpeedTrapTotal = Racer.SpeedTrapTotal;
	Report.TimeLeft = Racer.TimeLeft;
	Report.CareerEvent = CareerEventId;
	if (RaceMode != EURRaceMode::Circuit)
	{
		// separate records per event type on the same circuit
		Report.TrackName += FString::Printf(TEXT(" (%s)"), *StaticEnum<EURRaceMode>()->GetDisplayNameTextByValue(static_cast<int64>(RaceMode)).ToString());
	}
	PC->ClientReceiveRaceResult(Report);
}

void AURRaceGameMode::OnGatePassed(FURRacerState& Racer, float Now)
{
	if (RaceMode == EURRaceMode::SpeedTrap)
	{
		const AUltimateRacingV2Pawn* Car = Cast<AUltimateRacingV2Pawn>(Racer.Vehicle);
		Racer.LastCameraKmh = Car ? Car->GetSpeedKmh() : 0.0f;
		Racer.SpeedTrapTotal += Racer.LastCameraKmh;
		Racer.LastGateEventTime = Now;
	}
	else if (RaceMode == EURRaceMode::Checkpoint)
	{
		Racer.TimeLeft += CheckpointBonus;
		Racer.LastTimeBonus = CheckpointBonus;
		Racer.LastGateEventTime = Now;
	}
}

void AURRaceGameMode::UpdateCheckpointClock(FURRacerState& Racer, float DeltaSeconds)
{
	Racer.TimeLeft = FMath::Max(0.0f, Racer.TimeLeft - DeltaSeconds);
	if (Racer.TimeLeft > 0.0f)
	{
		return;
	}
	// out of time: the run is over
	Racer.bDNF = true;
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: %s ran out of time on lap %d"), *Racer.DisplayName, Racer.Lap);
	if (Racer.bIsPlayer)
	{
		SendResultToPlayer(Racer, Racer.Position);
	}
	if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(Racer.Vehicle))
	{
		UURRacingDriverComponent* Driver = Vehicle->FindComponentByClass<UURRacingDriverComponent>();
		if (!Driver)
		{
			Driver = NewObject<UURRacingDriverComponent>(Vehicle, TEXT("TimeUpDriver"));
			Driver->Skill = 0.5f;
			Driver->RegisterComponent();
		}
		Driver->bCoolDown = true;
	}
}

void AURRaceGameMode::UpdateDrift(FURRacerState& Racer, float DeltaSeconds)
{
	const AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(Racer.Vehicle);
	if (!Vehicle || DeltaSeconds <= 0.0f)
	{
		return;
	}

	const float PointsPerSecond = FURRaceRules::DriftPointsPerSecond(Vehicle->GetSlipAngleDeg(), Vehicle->GetSpeedKmh());
	if (PointsPerSecond > 0.0f)
	{
		Racer.DriftChainTime += DeltaSeconds;
		Racer.DriftIdleTime = 0.0f;
		Racer.DriftMultiplier = FURRaceRules::DriftMultiplier(Racer.DriftChainTime);
		Racer.DriftChainExact += PointsPerSecond * Racer.DriftMultiplier * DeltaSeconds;
		Racer.DriftChain = FMath::FloorToInt(Racer.DriftChainExact);
		return;
	}

	if (Racer.DriftChainExact <= 0.0f)
	{
		return;
	}

	// a hard hit loses the chain, otherwise it is banked after a short pause
	const bool bCrashed = Vehicle->GetSpeedKmh() < 15.0f;
	Racer.DriftIdleTime += DeltaSeconds;
	if (bCrashed || Racer.DriftIdleTime > 1.5f)
	{
		if (!bCrashed)
		{
			Racer.DriftScore += Racer.DriftChain;
		}
		Racer.DriftChain = 0;
		Racer.DriftChainExact = 0.0f;
		Racer.DriftChainTime = 0.0f;
		Racer.DriftMultiplier = 1.0f;
	}
}

void AURRaceGameMode::EliminateLastPlace(int32 CompletedLap)
{
	AURRaceGameState* RaceState = GetRaceState();
	FURRacerState* Last = nullptr;
	for (FURRacerState& Racer : RaceState->Racers)
	{
		if (!Racer.bFinished && !Racer.bDNF && (!Last || Racer.Position > Last->Position))
		{
			Last = &Racer;
		}
	}
	if (!Last)
	{
		return;
	}
	Last->bEliminated = true;
	Last->bDNF = true;
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Race: %s ELIMINATED after lap %d"), *Last->DisplayName, CompletedLap);

	if (Last->bIsPlayer)
	{
		SendResultToPlayer(*Last, Last->Position);
	}
	// knocked-out cars pull off and cruise
	if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(Last->Vehicle))
	{
		UURRacingDriverComponent* Driver = Vehicle->FindComponentByClass<UURRacingDriverComponent>();
		if (!Driver)
		{
			Driver = NewObject<UURRacingDriverComponent>(Vehicle, TEXT("EliminatedDriver"));
			Driver->Skill = 0.5f;
			Driver->RegisterComponent();
		}
		Driver->bCoolDown = true;
	}
}

void AURRaceGameMode::RecordChampionshipRound()
{
	UURChampionshipSubsystem* Championship = UURChampionshipSubsystem::Get(this);
	const AURRaceGameState* RaceState = GetRaceState();
	if (!Championship || !RaceState)
	{
		return;
	}

	TArray<FString> Order;
	TArray<bool> Finished;
	FString PlayerName;
	for (const FURRacerState* Racer : RaceState->GetStandings())
	{
		Order.Add(Racer->DisplayName);
		Finished.Add(Racer->bFinished);
		if (Racer->bIsPlayer)
		{
			PlayerName = Racer->DisplayName;
		}
	}
	Championship->RecordRound(Order, Finished);

	if (Championship->IsComplete() && !PlayerName.IsEmpty())
	{
		const int32 Position = Championship->GetPosition(PlayerName);
		const int32 Bonus = FUREconomy::GetChampionshipBonus(Position);
		Championship->FinalPlayerPosition = Position;
		Championship->FinalPlayerBonus = Bonus;
		if (Bonus > 0)
		{
			if (UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
			{
				Profile->AddCoins(Bonus, TEXT("championship"));
				Profile->CompleteChallenge(FName(*FString::Printf(TEXT("Championship_P%d"), Position)), 0);
			}
		}
		UE_LOG(LogUltimateRacingV2, Log, TEXT("Championship: complete, player P%d, bonus %d"), Position, Bonus);
	}
}

void AURRaceGameMode::Logout(AController* Exiting)
{
	RequestedVehicles.Remove(Exiting);

	if (AURRaceGameState* RaceState = GetRaceState())
	{
		if (const APawn* Vehicle = Exiting ? Exiting->GetPawn() : nullptr)
		{
			for (FURRacerState& Racer : RaceState->Racers)
			{
				if (Racer.Vehicle == Vehicle && !Racer.bFinished)
				{
					Racer.bDNF = true;
				}
			}
		}
	}
	Super::Logout(Exiting);
}

void AURRaceGameMode::RequestRestart(bool bForce)
{
	const AURRaceGameState* RaceState = GetRaceState();
	if (RaceState && (bForce || RaceState->Phase == EURRacePhase::Finished))
	{
		// championship: "race again" moves on to the next round, or back to the menu after the final
		UURChampionshipSubsystem* Championship = UURChampionshipSubsystem::Get(this);
		if (bChampionship && Championship && Championship->IsActive() && !bForce)
		{
			if (Championship->IsComplete())
			{
				Championship->Cancel();
				UGameplayStatics::OpenLevel(this, FName(FURGameFlow::MainMenuMap));
			}
			else
			{
				UGameplayStatics::OpenLevel(this, FName(FURGameFlow::RaceMap), true, Championship->GetNextRoundOptions());
			}
			return;
		}
		// AGameModeBase has no RestartGame(); reload the current map on the server.
		if (UWorld* World = GetWorld())
		{
			World->ServerTravel(TEXT("?Restart"), false);
		}
	}
}

void AURRaceGameMode::ReportAutoTestAndExit(bool bTimedOut)
{
	bAutoTestReported = true;

	bool bPlayerFinished = false;
	int32 TotalResets = 0;
	if (const AURRaceGameState* RaceState = GetRaceState())
	{
		for (const FURRacerState& Racer : RaceState->Racers)
		{
			if (Racer.bIsPlayer && Racer.bFinished)
			{
				bPlayerFinished = true;
			}
			if (const AActor* Vehicle = Racer.Vehicle)
			{
				if (const UURRacingDriverComponent* Driver = Vehicle->FindComponentByClass<UURRacingDriverComponent>())
				{
					TotalResets += Driver->GetResetCount();
				}
			}
		}
	}

	const bool bSuccess = !bTimedOut && bPlayerFinished;
	UE_LOG(LogUltimateRacingV2, Display, TEXT("URAutoTest: %s (timed out: %s, player finished: %s, AI resets: %d)"),
		bSuccess ? TEXT("PASS") : TEXT("FAIL"), bTimedOut ? TEXT("yes") : TEXT("no"), bPlayerFinished ? TEXT("yes") : TEXT("no"), TotalResets);

	UE_LOG(LogUltimateRacingV2, Display, TEXT("%s"), *Perf.Summarize(TEXT("race")));

	GLog->Flush();
	FPlatformMisc::RequestExitWithStatus(false, bSuccess ? 0 : 1);
}
