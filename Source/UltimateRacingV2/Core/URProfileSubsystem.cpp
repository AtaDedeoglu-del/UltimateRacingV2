// Ultimate Racing V2 - player progression: coins, owned vehicles, records, challenges, collectibles.

#include "Core/URProfileSubsystem.h"
#include "Core/UREconomy.h"
#include "Core/URCareer.h"
#include "Vehicles/URVehicleCatalog.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "UltimateRacingV2.h"

void UURProfileSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// automated runs use a fresh profile and never touch the player's save
	const TCHAR* CommandLine = FCommandLine::Get();
	if (FParse::Param(CommandLine, TEXT("URAutoTest")) || FParse::Param(CommandLine, TEXT("URMenuTest"))
		|| FParse::Param(CommandLine, TEXT("URMenuRace")) || FParse::Param(CommandLine, TEXT("URInputTest")))
	{
		bPersist = false;
		CreateNewProfile();
		return;
	}

	if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		Profile = Cast<UURProfileSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
		if (Profile)
		{
			UE_LOG(LogUltimateRacingV2, Log, TEXT("Profile loaded: %d coins, %d cars, %d wins"), Profile->Coins, Profile->OwnedVehicles.Num(), Profile->RacesWon);
		}
		else
		{
			UE_LOG(LogUltimateRacingV2, Warning, TEXT("Profile slot '%s' could not be read, starting a new profile"), SlotName);
		}
	}

	if (!Profile)
	{
		CreateNewProfile();
		Save();
	}
	ValidateProfile();
}

UURProfileSubsystem* UURProfileSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UURProfileSubsystem>() : nullptr;
}

void UURProfileSubsystem::CreateNewProfile()
{
	Profile = Cast<UURProfileSaveGame>(UGameplayStatics::CreateSaveGameObject(UURProfileSaveGame::StaticClass()));
	Profile->Coins = FUREconomy::StartingCoins;
	ValidateProfile();
	UE_LOG(LogUltimateRacingV2, Log, TEXT("New profile: %d coins, starter car '%s'"), Profile->Coins, *Profile->SelectedVehicle.ToString());
}

void UURProfileSubsystem::ValidateProfile()
{
	const UURVehicleCatalog* Catalog = UURVehicleCatalog::Get();

	// drop cars that no longer exist in the catalog
	Profile->OwnedVehicles.RemoveAll([Catalog](FName Id) { return Catalog->FindSpec(Id) == nullptr; });

	// free cars are always owned
	for (const FURVehicleSpec& Spec : Catalog->Vehicles)
	{
		if (Spec.Price <= 0 && Spec.IsValid())
		{
			Profile->OwnedVehicles.AddUnique(Spec.Id);
		}
	}

	if (!Profile->OwnedVehicles.Contains(Profile->SelectedVehicle))
	{
		Profile->SelectedVehicle = Profile->OwnedVehicles.Contains(Catalog->DefaultPlayerVehicle)
			? Catalog->DefaultPlayerVehicle
			: (Profile->OwnedVehicles.Num() > 0 ? Profile->OwnedVehicles[0] : NAME_None);
	}

	Profile->Coins = FMath::Max(0, Profile->Coins);
}

void UURProfileSubsystem::Save()
{
	if (!bPersist || !Profile)
	{
		return;
	}
	if (!UGameplayStatics::SaveGameToSlot(Profile, SlotName, 0))
	{
		UE_LOG(LogUltimateRacingV2, Warning, TEXT("Failed to save profile to slot '%s'"), SlotName);
	}
}

void UURProfileSubsystem::AddCoins(int32 Amount, const TCHAR* Reason)
{
	if (Amount <= 0)
	{
		return;
	}
	Profile->Coins = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Profile->Coins) + Amount, MAX_int32));
	Profile->LifetimeCoinsEarned = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Profile->LifetimeCoinsEarned) + Amount, MAX_int32));
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Coins +%d (%s) -> %d"), Amount, Reason, Profile->Coins);
	Save();
	OnCoinsChanged.Broadcast(Profile->Coins, Amount);
	OnProfileChanged.Broadcast();
}

bool UURProfileSubsystem::SpendCoins(int32 Amount, const TCHAR* Reason)
{
	if (Amount < 0 || Amount > Profile->Coins)
	{
		return false;
	}
	Profile->Coins -= Amount;
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Coins -%d (%s) -> %d"), Amount, Reason, Profile->Coins);
	Save();
	OnCoinsChanged.Broadcast(Profile->Coins, -Amount);
	OnProfileChanged.Broadcast();
	return true;
}

EURPurchaseResult UURProfileSubsystem::PurchaseVehicle(FName VehicleId)
{
	const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpec(VehicleId);
	if (!Spec || !Spec->IsValid())
	{
		return EURPurchaseResult::UnknownVehicle;
	}
	if (OwnsVehicle(VehicleId))
	{
		return EURPurchaseResult::AlreadyOwned;
	}
	if (!CanAfford(Spec->Price))
	{
		return EURPurchaseResult::NotEnoughCoins;
	}

	// ownership is recorded before the (single) save inside SpendCoins
	Profile->OwnedVehicles.Add(VehicleId);
	SpendCoins(Spec->Price, *FString::Printf(TEXT("bought %s"), *Spec->DisplayName));
	return EURPurchaseResult::Success;
}

bool UURProfileSubsystem::SelectVehicle(FName VehicleId)
{
	if (!OwnsVehicle(VehicleId))
	{
		return false;
	}
	Profile->SelectedVehicle = VehicleId;
	Save();
	OnProfileChanged.Broadcast();
	return true;
}

FURVehicleCustomization UURProfileSubsystem::GetCustomization(FName VehicleId) const
{
	const FURVehicleCustomization* Found = Profile->Customization.Find(VehicleId);
	return Found ? *Found : FURVehicleCustomization();
}

void UURProfileSubsystem::SetCustomization(FName VehicleId, const FURVehicleCustomization& Customization)
{
	FURVehicleCustomization Clean = Customization;
	FURUpgrades::Sanitize(Clean);
	Profile->Customization.Add(VehicleId, Clean);
	Save();
	OnProfileChanged.Broadcast();
}

EURPurchaseResult UURProfileSubsystem::PurchaseUpgrade(FName VehicleId, EURUpgradeType Type)
{
	const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpec(VehicleId);
	if (!Spec || !OwnsVehicle(VehicleId) || Type >= EURUpgradeType::Count)
	{
		return EURPurchaseResult::UnknownVehicle;
	}
	FURVehicleCustomization& Custom = Profile->Customization.FindOrAdd(VehicleId);
	const int32 Next = FURUpgrades::GetLevel(Custom, Type) + 1;
	if (Next > FURUpgrades::MaxLevel)
	{
		return EURPurchaseResult::AlreadyOwned;
	}
	const int32 Cost = FURUpgrades::GetUpgradeCost(*Spec, Type, Next);
	if (!CanAfford(Cost))
	{
		return EURPurchaseResult::NotEnoughCoins;
	}
	FURUpgrades::SetLevel(Custom, Type, Next);
	SpendCoins(Cost, *FString::Printf(TEXT("%s %s upgrade (%s) for %s"), FURUpgrades::GetTypeName(Type), FURUpgrades::GetLevelName(Next), *FString::FromInt(Next), *Spec->DisplayName));
	OnProfileChanged.Broadcast();
	return EURPurchaseResult::Success;
}

EURPurchaseResult UURProfileSubsystem::PurchasePaint(FName VehicleId, const FLinearColor& Color, int32 Finish)
{
	if (!OwnsVehicle(VehicleId))
	{
		return EURPurchaseResult::UnknownVehicle;
	}
	FURVehicleCustomization& Custom = Profile->Customization.FindOrAdd(VehicleId);
	if (Custom.PaintColor.Equals(Color, 0.001f) && Custom.PaintFinish == Finish)
	{
		return EURPurchaseResult::AlreadyOwned;
	}
	// going back to factory paint is free
	const int32 Cost = Color.Equals(FLinearColor::Black, 0.0001f) ? 0 : FURUpgrades::PaintCost;
	if (!CanAfford(Cost))
	{
		return EURPurchaseResult::NotEnoughCoins;
	}
	Custom.PaintColor = Color;
	Custom.PaintFinish = Finish;
	FURUpgrades::Sanitize(Custom);
	if (Cost > 0)
	{
		SpendCoins(Cost, TEXT("paint job"));
	}
	else
	{
		Save();
	}
	OnProfileChanged.Broadcast();
	return EURPurchaseResult::Success;
}

EURPurchaseResult UURProfileSubsystem::PurchaseRims(FName VehicleId, int32 RimStyle)
{
	if (!OwnsVehicle(VehicleId) || RimStyle < 0 || RimStyle >= FURUpgrades::GetRimPalette().Num())
	{
		return EURPurchaseResult::UnknownVehicle;
	}
	FURVehicleCustomization& Custom = Profile->Customization.FindOrAdd(VehicleId);
	if (Custom.RimStyle == RimStyle)
	{
		return EURPurchaseResult::AlreadyOwned;
	}
	// going back to factory rims is free
	const int32 Cost = RimStyle == 0 ? 0 : FURUpgrades::RimCost;
	if (!CanAfford(Cost))
	{
		return EURPurchaseResult::NotEnoughCoins;
	}
	Custom.RimStyle = RimStyle;
	if (Cost > 0)
	{
		SpendCoins(Cost, TEXT("rims"));
	}
	else
	{
		Save();
	}
	OnProfileChanged.Broadcast();
	return EURPurchaseResult::Success;
}

EURPurchaseResult UURProfileSubsystem::PurchaseSpoiler(FName VehicleId, int32 SpoilerStyle)
{
	if (!OwnsVehicle(VehicleId) || SpoilerStyle < 0 || SpoilerStyle >= FURUpgrades::NumSpoilers)
	{
		return EURPurchaseResult::UnknownVehicle;
	}
	FURVehicleCustomization& Custom = Profile->Customization.FindOrAdd(VehicleId);
	if (Custom.SpoilerStyle == SpoilerStyle)
	{
		return EURPurchaseResult::AlreadyOwned;
	}
	// taking the spoiler off is free
	const int32 Cost = SpoilerStyle == 0 ? 0 : FURUpgrades::SpoilerCost;
	if (!CanAfford(Cost))
	{
		return EURPurchaseResult::NotEnoughCoins;
	}
	Custom.SpoilerStyle = SpoilerStyle;
	if (Cost > 0)
	{
		SpendCoins(Cost, TEXT("spoiler"));
	}
	else
	{
		Save();
	}
	OnProfileChanged.Broadcast();
	return EURPurchaseResult::Success;
}

int32 UURProfileSubsystem::GetTotalCareerStars() const
{
	int32 Total = 0;
	for (const FURCareerChapter& Chapter : FURCareer::GetChapters())
	{
		for (const FURCareerEvent& Event : Chapter.Events)
		{
			Total += GetCareerStars(Event.Id);
		}
	}
	return Total;
}

int32 UURProfileSubsystem::GetTotalMissionStars() const
{
	int32 Total = 0;
	for (const FURCareerEvent& Event : FURCareer::GetMissions())
	{
		Total += GetCareerStars(Event.Id);
	}
	return Total;
}

bool UURProfileSubsystem::IsChapterUnlocked(int32 ChapterIndex) const
{
	const TArray<FURCareerChapter>& Chapters = FURCareer::GetChapters();
	return Chapters.IsValidIndex(ChapterIndex) && GetTotalCareerStars() >= Chapters[ChapterIndex].StarsToUnlock;
}

FURCareerRunResult UURProfileSubsystem::ApplyCareerResult(const FURRaceResultReport& Report)
{
	FURCareerRunResult Result;
	Result.EventId = Report.CareerEvent;
	const FURCareerEvent* Event = FURCareer::FindEvent(Report.CareerEvent);
	if (!Event)
	{
		return Result;
	}

	FURCareerOutcome Outcome;
	Outcome.bFinished = Report.bFinished;
	Outcome.Position = Report.Position;
	Outcome.RaceTime = Report.RaceTime;
	Outcome.BestLap = Report.BestLap;
	Outcome.DriftScore = Report.DriftScore;
	Outcome.TrapSpeedKmh = Report.TrapSpeedKmh;
	Outcome.SpeedTrapTotal = Report.SpeedTrapTotal;
	Outcome.TimeLeft = Report.TimeLeft;

	// which chapters were open before this run
	TArray<bool> WasUnlocked;
	for (int32 Index = 0; Index < FURCareer::GetChapters().Num(); ++Index)
	{
		WasUnlocked.Add(IsChapterUnlocked(Index));
	}

	Result.Stars = FURCareer::ComputeStars(*Event, Outcome);
	Result.PreviousBest = GetCareerStars(Event->Id);
	Result.Achieved = FURCareer::DescribeOutcome(*Event, Outcome);
	Result.Bonus = FURCareer::RewardForImprovement(*Event, Result.PreviousBest, Result.Stars);

	if (Result.Stars > Result.PreviousBest)
	{
		Profile->CareerStars.Add(Event->Id, Result.Stars);
		for (int32 Index = 0; Index < WasUnlocked.Num(); ++Index)
		{
			if (!WasUnlocked[Index] && IsChapterUnlocked(Index))
			{
				Result.UnlockedChapter = FURCareer::GetChapters()[Index].Name;
			}
		}
		if (Result.Bonus > 0)
		{
			AddCoins(Result.Bonus, TEXT("career"));	// saves
		}
		else
		{
			Save();
		}
		OnProfileChanged.Broadcast();
	}

	UE_LOG(LogUltimateRacingV2, Log, TEXT("Career: %s -> %s, %d star(s) (best before %d), bonus %d%s"), *Event->Id.ToString(), *Result.Achieved,
		Result.Stars, Result.PreviousBest, Result.Bonus, Result.UnlockedChapter.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(", unlocked %s"), *Result.UnlockedChapter));
	return Result;
}

FURRaceRewardSummary UURProfileSubsystem::ApplyRaceResult(const FURRaceResultReport& Report)
{
	FURRaceRewardSummary Summary;

	FURTrackRecord& Record = Profile->TrackRecords.FindOrAdd(Report.TrackName);
	Record.Starts++;
	Profile->RacesStarted++;

	if (Report.bFinished)
	{
		Profile->RacesFinished++;

		if (Report.BestLap > 0.0f && (Record.BestLap <= 0.0f || Report.BestLap < Record.BestLap))
		{
			// the very first lap on a track is not a "record" bonus, only an improvement is
			Summary.bNewLapRecord = Record.BestLap > 0.0f;
			Record.BestLap = Report.BestLap;
			Record.BestLapVehicle = Report.VehicleId;
		}
		if (Record.BestPosition == 0 || Report.Position < Record.BestPosition)
		{
			Record.BestPosition = Report.Position;
		}

		FURRaceRewardInput Input;
		Input.Position = Report.Position;
		Input.NumRacers = Report.NumRacers;
		Input.Laps = Report.Laps;
		Input.Difficulty = Report.Difficulty;
		Input.bNewLapRecord = Summary.bNewLapRecord;
		Input.bFinished = true;
		const FURRaceRewardBreakdown Breakdown = FUREconomy::ComputeRaceReward(Input);
		Summary.RaceCoins = Breakdown.Base;
		Summary.PositionBonus = Breakdown.PositionBonus;
		Summary.RecordBonus = Breakdown.RecordBonus;

		// drift events pay for the score instead of the finishing position
		if (Report.Mode == FUREconomy::DriftModeIndex)
		{
			Summary.RaceCoins = FUREconomy::ComputeDriftReward(Report.DriftScore);
			Summary.PositionBonus = 0;
		}
		else if (Report.Mode == FUREconomy::DragModeIndex)
		{
			const FURRaceRewardBreakdown Drag = FUREconomy::ComputeDragReward(Report.Position, Report.NumRacers, Report.Difficulty);
			Summary.RaceCoins = Drag.Base;
			Summary.PositionBonus = Drag.PositionBonus;
			// elapsed-time records improve by hundredths all the time: a smaller bonus than a lap record
			Summary.RecordBonus = Summary.bNewLapRecord ? 150 : 0;
		}

		if (Report.Position == 1 && Report.NumRacers > 1)
		{
			Record.Wins++;
			Profile->RacesWon++;
			Summary.MilestoneBonus = FUREconomy::GetWinMilestoneBonus(Profile->RacesWon);
			if (Summary.MilestoneBonus > 0)
			{
				Summary.MilestoneText = FString::Printf(TEXT("Milestone: %d race win%s"), Profile->RacesWon, Profile->RacesWon == 1 ? TEXT("") : TEXT("s"));
				Profile->CompletedChallenges.AddUnique(FName(*FString::Printf(TEXT("Wins_%d"), Profile->RacesWon)));
			}
		}
	}

	if (Summary.Total() > 0)
	{
		AddCoins(Summary.Total(), *FString::Printf(TEXT("race %s P%d"), *Report.TrackName, Report.Position)); // saves
	}
	else
	{
		Save();
		OnProfileChanged.Broadcast();
	}
	return Summary;
}

bool UURProfileSubsystem::CompleteChallenge(FName ChallengeId, int32 Reward)
{
	if (ChallengeId.IsNone() || IsChallengeComplete(ChallengeId))
	{
		return false;
	}
	Profile->CompletedChallenges.Add(ChallengeId);
	if (Reward > 0)
	{
		AddCoins(Reward, *FString::Printf(TEXT("challenge %s"), *ChallengeId.ToString()));
	}
	else
	{
		Save();
	}
	return true;
}

bool UURProfileSubsystem::CollectWorldCoin(FName CoinId, int32 Value)
{
	if (CoinId.IsNone() || IsWorldCoinCollected(CoinId))
	{
		return false;
	}
	Profile->CollectedWorldCoins.Add(CoinId);
	AddCoins(Value, TEXT("world coin"));
	return true;
}

void UURProfileSubsystem::AddDistanceDriven(float Km)
{
	if (Km <= 0.0f)
	{
		return;
	}
	Profile->DistanceDrivenKm += Km;

	// write distance to disk in 1 km steps rather than every frame
	PendingDistanceKm += Km;
	if (PendingDistanceKm >= 1.0f)
	{
		PendingDistanceKm = 0.0f;
		Save();
	}
}

void UURProfileSubsystem::ResetProfile()
{
	CreateNewProfile();
	Save();
	OnCoinsChanged.Broadcast(Profile->Coins, 0);
	OnProfileChanged.Broadcast();
}
