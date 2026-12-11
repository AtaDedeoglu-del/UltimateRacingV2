// Ultimate Racing V2 - driving & race HUD (Canvas-based, resolution independent).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "URHUD.generated.h"

class AUltimateRacingV2Pawn;
class AURRaceGameState;
class AURRaceTrack;
class UFont;

/**
 *  Speedometer & RPM gauge, gear, transmission/assist status, race panel (position, lap, timers),
 *  countdown, minimap with racer positions, wrong-way warning, notifications, results and help overlay.
 */
UCLASS()
class AURHUD : public AHUD
{
	GENERATED_BODY()

public:

	AURHUD();

	virtual void DrawHUD() override;

	/** Short message in the centre of the screen */
	void ShowNotification(const FString& Message, float Duration = 2.0f);

	void ToggleHelp() { bShowHelp = !bShowHelp; }

protected:

	virtual void BeginPlay() override;

private:

	void DrawSpeedometer(const AUltimateRacingV2Pawn* Vehicle);
	void DrawDrivingStatus(const AUltimateRacingV2Pawn* Vehicle);
	void DrawRacePanel(const AURRaceGameState* RaceState, const AUltimateRacingV2Pawn* Vehicle);
	static FString GetModeLabel(const AURRaceGameState* RaceState);
	void DrawCountdown(const AURRaceGameState* RaceState);
	void DrawMinimap(const AURRaceGameState* RaceState, const AUltimateRacingV2Pawn* Vehicle);
	void DrawWrongWay(const AUltimateRacingV2Pawn* Vehicle);
	/** Position + name tags floating above rival cars */
	void DrawNameplates(const AURRaceGameState* RaceState, const AUltimateRacingV2Pawn* Vehicle);
	void DrawResults(const AURRaceGameState* RaceState);
	void DrawNotification();
	void DrawHelp();
	/** On-screen touch buttons (after the first touch) */
	void DrawTouchControls();
	bool IsTouchLayout() const;
	void DrawCoins();
	void HandleCoinsChanged(int32 NewBalance, int32 Delta);

	void DrawArc(const FVector2D& Centre, float Radius, float StartDeg, float EndDeg, float Thickness, const FLinearColor& Color, int32 Segments);
	void DrawPanel(float X, float Y, float W, float H, float Alpha = 0.55f);
	/** Five-point star (career ratings) */
	void DrawStar(const FVector2D& Centre, float Radius, const FLinearColor& Color, bool bFilled);
	/** Speed-trap camera / checkpoint clock read-outs in the middle of the screen */
	void DrawModeEvents(const AURRaceGameState* RaceState, const AUltimateRacingV2Pawn* Vehicle);
	/** Career block on the results screen; returns its height */
	float DrawCareerResult(const AURRaceGameState* RaceState, float X, float Y, bool bMeasureOnly);
	void DrawTextAligned(const FString& Text, const FLinearColor& Color, float X, float Y, UFont* Font, float Scale, float HAlign = 0.0f, float VAlign = 0.0f);

	void BindVehicle(AUltimateRacingV2Pawn* Vehicle);

	/** Live air time + trick popup after landing; free roam pays coins for stunts */
	void DrawStunts(const AUltimateRacingV2Pawn* Vehicle);
	void HandleTrickLanded(const struct FURTrickResult& Result);
	FDelegateHandle TrickHandle;
	FString TrickText;
	int32 TrickScore = 0;
	int32 TrickCoins = 0;
	bool bTrickCrash = false;
	float TrickEndTime = 0.0f;
	int32 SessionStuntScore = 0;
	int32 SessionBestStunt = 0;

	UPROPERTY()
	TObjectPtr<UFont> SmallFont;

	UPROPERTY()
	TObjectPtr<UFont> MediumFont;

	UPROPERTY()
	TObjectPtr<UFont> LargeFont;

	TWeakObjectPtr<AUltimateRacingV2Pawn> BoundVehicle;
	FDelegateHandle NotificationHandle;

	TWeakObjectPtr<AURRaceTrack> CachedTrack;

	FString NotificationText;
	float NotificationEndTime = 0.0f;

	bool bShowHelp = false;
	float HelpHintEndTime = 0.0f;

	/** UI scale relative to 1080p */
	float UIScale = 1.0f;

	/** "+250" style popup next to the coin balance */
	int32 CoinPopupAmount = 0;
	float CoinPopupEndTime = 0.0f;
	FDelegateHandle CoinsHandle;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
};
