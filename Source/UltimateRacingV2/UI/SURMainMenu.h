// Ultimate Racing V2 - main menu: play, free roam, multiplayer, garage, dealership, settings.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Core/URTypes.h"
#include "Race/URRaceTypes.h"

class SButton;
class SVerticalBox;
class SEditableTextBox;
class SURSettingsPanel;
class APlayerController;
struct FURVehicleSpec;

class SURMainMenu : public SCompoundWidget
{
public:

	enum class EScreen : uint8 { Main, Race, FreeRoam, Multiplayer, Garage, Dealership, Settings, Customize, Career, Missions, Count };

	SLATE_BEGIN_ARGS(SURMainMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, PlayerController)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }

	void ShowScreen(EScreen Screen);
	/** Puts keyboard/gamepad focus on the current screen's first button */
	void FocusCurrentScreen();

	/** Opens the customize screen for an owned car */
	void OpenCustomize(FName VehicleId) { CustomizeVehicle = VehicleId; ShowScreen(EScreen::Customize); }
	/** Test hook: career screen on a chapter */
	void OpenCareer(int32 Chapter) { CareerChapter = Chapter; SelectedCareerEvent = NAME_None; ShowScreen(EScreen::Career); }
	/** Test hook: moves the paint pickers (palette index, finish, rims) and previews */
	void SetPendingAppearance(int32 Paint, int32 Finish, int32 Rims, int32 Spoiler = 0) { PendingPaint = Paint; PendingFinish = Finish; PendingRims = Rims; PendingSpoiler = Spoiler; UpdatePaintPreview(); }

private:

	TSharedRef<SWidget> BuildMain();
	TSharedRef<SWidget> BuildRace();
	TSharedRef<SWidget> BuildFreeRoam();
	TSharedRef<SWidget> BuildMultiplayer();
	TSharedRef<SWidget> BuildGarage();
	TSharedRef<SWidget> BuildDealership();
	TSharedRef<SWidget> BuildCustomize();
	/** Career (chapters of events) or missions: event list on the left, details + start on the right */
	TSharedRef<SWidget> BuildEventBrowser(bool bMissions);
	void RebuildEventList(bool bMissions);
	const struct FURCareerEvent* GetSelectedEvent(bool bMissions) const;
	/** Car the selected event will put the player in */
	FName GetEventCar(const struct FURCareerEvent& Event) const;
	bool IsEventLocked(bool bMissions) const;
	TSharedRef<SWidget> BuildUpgradeRow(int32 TypeIndex);
	void UpdatePaintPreview();
	FURVehicleCustomization GetPendingAppearance() const;
	TSharedRef<SWidget> BuildVehicleDetails(TFunction<FName()> GetVehicle);
	TSharedRef<SWidget> BuildConfirmDialog();
	TSharedRef<SWidget> ScreenTitle(const FText& Title, const FText& Subtitle);
	TSharedRef<SWidget> BackButton();

	void RebuildGarageList();
	void RebuildDealershipList();
	void PreviewVehicle(FName VehicleId);
	void GoBack();

	const FURVehicleSpec* FindSpec(FName Id) const;
	class UURProfileSubsystem* GetProfile() const;
	UWorld* GetWorld() const;

	TWeakObjectPtr<APlayerController> PlayerController;
	EScreen CurrentScreen = EScreen::Main;
	TSharedPtr<SWidget> FirstFocus[static_cast<int32>(EScreen::Count)];

	// race / host options
	int32 RaceLaps = 3;
	int32 RaceOpponents = 5;
	EURAIDifficulty RaceDifficulty = EURAIDifficulty::Medium;
	EURRaceMode RaceMode = EURRaceMode::Circuit;
	int32 RaceTrack = 0;

	// garage / dealership
	TSharedPtr<SVerticalBox> GarageList;
	TSharedPtr<SVerticalBox> DealershipList;
	FName GarageHighlighted;
	FName DealerHighlighted;
	int32 DealerClassFilter = -1;	// -1 = all classes
	FText DealerMessage;
	bool bConfirmVisible = false;
	TSharedPtr<SButton> ConfirmButton;

	// customize
	FName CustomizeVehicle;
	int32 PendingPaint = -1;	// palette index, -1 = factory
	int32 PendingFinish = 0;
	int32 PendingRims = 0;
	int32 PendingSpoiler = 0;
	FText CustomizeMessage;

	// career & missions
	int32 CareerChapter = 0;
	FName SelectedCareerEvent;
	FName SelectedMission;
	TSharedPtr<SVerticalBox> CareerList;
	TSharedPtr<SVerticalBox> MissionList;

	// multiplayer
	TSharedPtr<SEditableTextBox> AddressBox;
	FText MultiplayerMessage;

	TSharedPtr<SURSettingsPanel> SettingsPanel;
};
