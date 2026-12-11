// Ultimate Racing V2 - player progression: coins, owned vehicles, records, challenges, collectibles.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "Core/URTypes.h"
#include "Core/URUpgrades.h"
#include "URProfileSubsystem.generated.h"

/** Best results on one track */
USTRUCT(BlueprintType)
struct FURTrackRecord
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Records") float BestLap = 0.0f;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Records") FName BestLapVehicle;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Records") int32 BestPosition = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Records") int32 Starts = 0;
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Records") int32 Wins = 0;
};

UCLASS()
class UURProfileSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	UPROPERTY(SaveGame) int32 Version = 1;
	UPROPERTY(SaveGame) int32 Coins = 0;
	UPROPERTY(SaveGame) int32 LifetimeCoinsEarned = 0;
	UPROPERTY(SaveGame) TArray<FName> OwnedVehicles;
	UPROPERTY(SaveGame) FName SelectedVehicle;
	UPROPERTY(SaveGame) TMap<FName, FURVehicleCustomization> Customization;
	UPROPERTY(SaveGame) TMap<FString, FURTrackRecord> TrackRecords;
	UPROPERTY(SaveGame) int32 RacesStarted = 0;
	UPROPERTY(SaveGame) int32 RacesFinished = 0;
	UPROPERTY(SaveGame) int32 RacesWon = 0;
	UPROPERTY(SaveGame) TArray<FName> CompletedChallenges;
	UPROPERTY(SaveGame) TArray<FName> CollectedWorldCoins;
	UPROPERTY(SaveGame) float DistanceDrivenKm = 0.0f;
	/** Career events and missions: best stars (1..3) per event id */
	UPROPERTY(SaveGame) TMap<FName, int32> CareerStars;
};

/** What a career event / mission run achieved (filled in by the profile) */
struct FURCareerRunResult
{
	FName EventId;
	int32 Stars = 0;
	int32 PreviousBest = 0;
	int32 Bonus = 0;
	FString Achieved;
	/** A new chapter became available with this run */
	FString UnlockedChapter;
};

UENUM(BlueprintType)
enum class EURPurchaseResult : uint8
{
	Success,
	AlreadyOwned,
	NotEnoughCoins,
	UnknownVehicle
};

/** A race result as seen by the local player (sent by the server) */
USTRUCT(BlueprintType)
struct FURRaceResultReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Race") FString TrackName;
	UPROPERTY(BlueprintReadOnly, Category = "Race") FName VehicleId;
	UPROPERTY(BlueprintReadOnly, Category = "Race") int32 Position = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Race") int32 NumRacers = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Race") int32 Laps = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Race") int32 Difficulty = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Race") float BestLap = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Race") float RaceTime = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Race") bool bFinished = false;
	/** EURRaceMode as an integer (0 circuit, 1 time trial, 2 drift, 3 elimination) */
	UPROPERTY(BlueprintReadOnly, Category = "Race") int32 Mode = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Race") int32 DriftScore = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Race") float TrapSpeedKmh = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Race") float SpeedTrapTotal = 0.0f;
	UPROPERTY(BlueprintReadOnly, Category = "Race") float TimeLeft = 0.0f;
	/** Set when the race was a career event or mission */
	UPROPERTY(BlueprintReadOnly, Category = "Race") FName CareerEvent;
};

/** What the player earned for a race (filled in by the profile) */
USTRUCT(BlueprintType)
struct FURRaceRewardSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Reward") int32 RaceCoins = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Reward") int32 PositionBonus = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Reward") int32 RecordBonus = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Reward") int32 MilestoneBonus = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Reward") bool bNewLapRecord = false;
	UPROPERTY(BlueprintReadOnly, Category = "Reward") FString MilestoneText;

	int32 Total() const { return RaceCoins + PositionBonus + RecordBonus + MilestoneBonus; }
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnURCoinsChanged, int32 /*NewBalance*/, int32 /*Delta*/);
DECLARE_MULTICAST_DELEGATE(FOnURProfileChanged);

/**
 *  Local player's progression. Loaded at startup and saved to disk after every change,
 *  so progress survives restarts. Automated test runs (-URAutoTest) use a fresh in-memory profile.
 */
UCLASS()
class UURProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	static constexpr const TCHAR* SlotName = TEXT("URProfile");

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UURProfileSubsystem* Get(const UObject* WorldContext);

	// ---- coins ----
	int32 GetCoins() const { return Profile->Coins; }
	bool CanAfford(int32 Price) const { return Price <= Profile->Coins; }
	void AddCoins(int32 Amount, const TCHAR* Reason);
	bool SpendCoins(int32 Amount, const TCHAR* Reason);

	// ---- vehicles ----
	bool OwnsVehicle(FName VehicleId) const { return Profile->OwnedVehicles.Contains(VehicleId); }
	const TArray<FName>& GetOwnedVehicles() const { return Profile->OwnedVehicles; }
	EURPurchaseResult PurchaseVehicle(FName VehicleId);
	bool SelectVehicle(FName VehicleId);
	FName GetSelectedVehicle() const { return Profile->SelectedVehicle; }

	FURVehicleCustomization GetCustomization(FName VehicleId) const;
	void SetCustomization(FName VehicleId, const FURVehicleCustomization& Customization);
	/** Buys the next level of an upgrade for an owned car (AlreadyOwned = already at max level) */
	EURPurchaseResult PurchaseUpgrade(FName VehicleId, EURUpgradeType Type);
	/** Repaints an owned car (AlreadyOwned = it already has this paint) */
	EURPurchaseResult PurchasePaint(FName VehicleId, const FLinearColor& Color, int32 Finish);
	/** Fits rims from the rim palette; 0 = factory (free) */
	EURPurchaseResult PurchaseRims(FName VehicleId, int32 RimStyle);
	/** Fits a rear spoiler; 0 = remove (free) */
	EURPurchaseResult PurchaseSpoiler(FName VehicleId, int32 SpoilerStyle);

	// ---- races & progression ----
	/** Records a finished (or abandoned) race, pays the reward and milestone bonuses, returns the breakdown */
	FURRaceRewardSummary ApplyRaceResult(const FURRaceResultReport& Report);
	const FURTrackRecord* FindTrackRecord(const FString& TrackName) const { return Profile->TrackRecords.Find(TrackName); }
	int32 GetRacesWon() const { return Profile->RacesWon; }
	int32 GetRacesFinished() const { return Profile->RacesFinished; }

	// ---- career & missions ----
	int32 GetCareerStars(FName EventId) const { const int32* Stars = Profile->CareerStars.Find(EventId); return Stars ? *Stars : 0; }
	/** Stars over all career chapters (missions not included) */
	int32 GetTotalCareerStars() const;
	int32 GetTotalMissionStars() const;
	bool IsChapterUnlocked(int32 ChapterIndex) const;
	/** Judges a career / mission run from the race report, keeps the best stars, pays the improvement */
	FURCareerRunResult ApplyCareerResult(const FURRaceResultReport& Report);

	bool IsChallengeComplete(FName ChallengeId) const { return Profile->CompletedChallenges.Contains(ChallengeId); }
	/** Marks a challenge complete and pays its reward once; false if it was already complete */
	bool CompleteChallenge(FName ChallengeId, int32 Reward);

	// ---- world collectibles ----
	bool IsWorldCoinCollected(FName CoinId) const { return Profile->CollectedWorldCoins.Contains(CoinId); }
	/** Pays the coin once; false if it was already collected */
	bool CollectWorldCoin(FName CoinId, int32 Value);
	int32 GetNumWorldCoinsCollected() const { return Profile->CollectedWorldCoins.Num(); }

	void AddDistanceDriven(float Km);
	float GetDistanceDrivenKm() const { return Profile->DistanceDrivenKm; }

	/** Wipes progress back to a new profile (settings menu) */
	void ResetProfile();

	void SetPersistenceEnabled(bool bEnabled) { bPersist = bEnabled; }
	void Save();

	FOnURCoinsChanged OnCoinsChanged;
	FOnURProfileChanged OnProfileChanged;

private:

	void CreateNewProfile();
	void ValidateProfile();

	UPROPERTY()
	TObjectPtr<UURProfileSaveGame> Profile;

	bool bPersist = true;
	float PendingDistanceKm = 0.0f;
};
