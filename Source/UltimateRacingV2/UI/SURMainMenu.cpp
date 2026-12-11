// Ultimate Racing V2 - main menu: play, free roam, multiplayer, garage, dealership, settings.

#include "UI/SURMainMenu.h"
#include "UI/URUIStyle.h"
#include "UI/SURSettingsPanel.h"
#include "Core/URProfileSubsystem.h"
#include "Core/URUpgrades.h"
#include "Core/URGameFlow.h"
#include "Core/URCareer.h"
#include "Vehicles/URVehicleCatalog.h"
#include "FrontEnd/URShowroom.h"
#include "Race/URRaceTrack.h"
#include "GameFramework/PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Input/SEditableTextBox.h"

#define LOCTEXT_NAMESPACE "URMainMenu"

namespace
{
	FText ClassName(EURVehicleClass Class)
	{
		return StaticEnum<EURVehicleClass>()->GetDisplayNameTextByValue(static_cast<int64>(Class));
	}

	FText DifficultyName(EURAIDifficulty Difficulty)
	{
		return StaticEnum<EURAIDifficulty>()->GetDisplayNameTextByValue(static_cast<int64>(Difficulty));
	}

	FText DrivetrainName(EURDrivetrain Drivetrain)
	{
		switch (Drivetrain)
		{
		case EURDrivetrain::FWD: return LOCTEXT("FWD", "FWD");
		case EURDrivetrain::AWD: return LOCTEXT("AWD", "AWD");
		default:                 return LOCTEXT("RWD", "RWD");
		}
	}
}

void SURMainMenu::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;

	if (const UURProfileSubsystem* Profile = GetProfile())
	{
		GarageHighlighted = Profile->GetSelectedVehicle();
	}

	SAssignNew(SettingsPanel, SURSettingsPanel)
		.WorldContext(PlayerController.Get())
		.OnBack(FSimpleDelegate::CreateLambda([this]() { ShowScreen(EScreen::Main); }));

	ChildSlot
	[
		SNew(SOverlay)

		// screens (left side; the showroom car fills the right side)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(90, 60, 0, 60))
		[
			SNew(SWidgetSwitcher)
			.WidgetIndex_Lambda([this]() { return static_cast<int32>(CurrentScreen); })
			+ SWidgetSwitcher::Slot() [ BuildMain() ]
			+ SWidgetSwitcher::Slot() [ BuildRace() ]
			+ SWidgetSwitcher::Slot() [ BuildFreeRoam() ]
			+ SWidgetSwitcher::Slot() [ BuildMultiplayer() ]
			+ SWidgetSwitcher::Slot() [ BuildGarage() ]
			+ SWidgetSwitcher::Slot() [ BuildDealership() ]
			+ SWidgetSwitcher::Slot() [ SettingsPanel.ToSharedRef() ]
			+ SWidgetSwitcher::Slot() [ BuildCustomize() ]
			+ SWidgetSwitcher::Slot() [ BuildEventBrowser(false) ]
			+ SWidgetSwitcher::Slot() [ BuildEventBrowser(true) ]
		]

		// coin balance
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FMargin(0, 40, 60, 0))
		[
			URUI::MakePanel(
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
				[
					SNew(SBox).WidthOverride(18.0f).HeightOverride(18.0f)
					[
						SNew(SBorder).BorderImage(URUI::Panel()).BorderBackgroundColor(URUI::Gold())
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(URUI::Font(24, TEXT("Bold"))).ColorAndOpacity(URUI::Gold())
					.Text_Lambda([this]() { const UURProfileSubsystem* P = GetProfile(); return P ? URUI::Coins(P->GetCoins()) : FText::GetEmpty(); })
				], FMargin(22, 12))
		]

		// controls hint
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 60, 36))
		[
			SNew(STextBlock).Font(URUI::Font(15)).ColorAndOpacity(URUI::MutedText())
			.Text(LOCTEXT("Hint", "ENTER / (A)  SELECT      ESC / (B)  BACK      ARROWS / D-PAD  NAVIGATE"))
		]

		// purchase confirmation
		+ SOverlay::Slot().HAlign(HAlign_Fill).VAlign(VAlign_Fill)
		[
			SNew(SBorder)
			.BorderImage(URUI::Solid())
			.BorderBackgroundColor(FLinearColor(0, 0, 0, 0.6f))
			.Visibility_Lambda([this]() { return bConfirmVisible ? EVisibility::Visible : EVisibility::Collapsed; })
			.HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				BuildConfirmDialog()
			]
		]
	];

	PreviewVehicle(GarageHighlighted);
}

UWorld* SURMainMenu::GetWorld() const
{
	return PlayerController.IsValid() ? PlayerController->GetWorld() : nullptr;
}

UURProfileSubsystem* SURMainMenu::GetProfile() const
{
	return UURProfileSubsystem::Get(PlayerController.Get());
}

const FURVehicleSpec* SURMainMenu::FindSpec(FName Id) const
{
	return UURVehicleCatalog::Get()->FindSpec(Id);
}

void SURMainMenu::PreviewVehicle(FName VehicleId)
{
	if (AURShowroom* Showroom = AURShowroom::Find(PlayerController.Get()))
	{
		Showroom->ShowVehicle(VehicleId);
	}
}

void SURMainMenu::ShowScreen(EScreen Screen)
{
	// leaving the paint shop drops the unbought preview
	if (CurrentScreen == EScreen::Customize && Screen != EScreen::Customize)
	{
		if (AURShowroom* Showroom = AURShowroom::Find(PlayerController.Get()))
		{
			Showroom->ClearPreviewCustomization();
		}
	}

	CurrentScreen = Screen;
	bConfirmVisible = false;

	switch (Screen)
	{
	case EScreen::Customize:
		if (const UURProfileSubsystem* Profile = GetProfile())
		{
			// start the paint pickers on what the car has now
			const FURVehicleCustomization Custom = Profile->GetCustomization(CustomizeVehicle);
			PendingPaint = -1;
			const TConstArrayView<FURPaintOption> Palette = FURUpgrades::GetPaintPalette();
			for (int32 i = 0; i < Palette.Num(); ++i)
			{
				if (Palette[i].Color.Equals(Custom.PaintColor, 0.002f))
				{
					PendingPaint = i;
				}
			}
			PendingFinish = Custom.PaintFinish;
			PendingRims = Custom.RimStyle;
			PendingSpoiler = Custom.SpoilerStyle;
		}
		CustomizeMessage = FText::GetEmpty();
		PreviewVehicle(CustomizeVehicle);
		break;
	case EScreen::Garage:
		if (const UURProfileSubsystem* Profile = GetProfile())
		{
			GarageHighlighted = Profile->GetSelectedVehicle();
		}
		RebuildGarageList();
		PreviewVehicle(GarageHighlighted);
		break;
	case EScreen::Dealership:
		DealerMessage = FText::GetEmpty();
		RebuildDealershipList();
		PreviewVehicle(DealerHighlighted);
		break;
	case EScreen::Settings:
		SettingsPanel->Refresh();
		break;
	case EScreen::Career:
	case EScreen::Missions:
	{
		const bool bMissions = Screen == EScreen::Missions;
		if (!bMissions && SelectedCareerEvent.IsNone())
		{
			// open on the furthest unlocked chapter, on its first event without 3 stars
			const UURProfileSubsystem* Profile = GetProfile();
			const TArray<FURCareerChapter>& Chapters = FURCareer::GetChapters();
			if (CareerChapter < 0 || CareerChapter >= Chapters.Num())
			{
				CareerChapter = 0;
				for (int32 Index = 0; Index < Chapters.Num(); ++Index)
				{
					if (Profile && Profile->IsChapterUnlocked(Index))
					{
						CareerChapter = Index;
					}
				}
			}
			for (const FURCareerEvent& Event : Chapters[CareerChapter].Events)
			{
				if (!Profile || Profile->GetCareerStars(Event.Id) < 3)
				{
					SelectedCareerEvent = Event.Id;
					break;
				}
			}
			if (SelectedCareerEvent.IsNone())
			{
				SelectedCareerEvent = Chapters[CareerChapter].Events[0].Id;
			}
		}
		if (bMissions && SelectedMission.IsNone())
		{
			SelectedMission = FURCareer::GetMissions()[0].Id;
		}
		RebuildEventList(bMissions);
		if (const FURCareerEvent* Event = GetSelectedEvent(bMissions))
		{
			PreviewVehicle(GetEventCar(*Event));
		}
		break;
	}
	case EScreen::Main:
		if (const UURProfileSubsystem* Profile = GetProfile())
		{
			PreviewVehicle(Profile->GetSelectedVehicle());
		}
		break;
	default:
		break;
	}

	FocusCurrentScreen();
}

void SURMainMenu::FocusCurrentScreen()
{
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}
	TSharedPtr<SWidget> Target = FirstFocus[static_cast<int32>(CurrentScreen)];
	if (!Target.IsValid())
	{
		Target = SharedThis(this);
	}
	FSlateApplication::Get().SetAllUserFocus(Target, EFocusCause::SetDirectly);
}

void SURMainMenu::GoBack()
{
	if (bConfirmVisible)
	{
		bConfirmVisible = false;
		FocusCurrentScreen();
		return;
	}
	if (CurrentScreen == EScreen::Customize)
	{
		ShowScreen(EScreen::Garage);
		GarageHighlighted = CustomizeVehicle;
		PreviewVehicle(CustomizeVehicle);
		return;
	}
	if (CurrentScreen != EScreen::Main)
	{
		ShowScreen(EScreen::Main);
	}
}

FReply SURMainMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::BackSpace)
	{
		// backspace edits the address box; only treat it as "back" elsewhere
		if (Key == EKeys::BackSpace && AddressBox.IsValid() && AddressBox->HasKeyboardFocus())
		{
			return FReply::Unhandled();
		}
		GoBack();
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

TSharedRef<SWidget> SURMainMenu::ScreenTitle(const FText& Title, const FText& Subtitle)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text(Title).Font(URUI::Title(40)).ColorAndOpacity(URUI::TextColor())
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 18)
		[
			SNew(STextBlock).Text(Subtitle).Font(URUI::Font(16)).ColorAndOpacity(URUI::MutedText()).AutoWrapText(true)
		];
}

TSharedRef<SWidget> SURMainMenu::BackButton()
{
	return URUI::MakeButton(LOCTEXT("Back", "BACK"), FOnClicked::CreateLambda([this]() { GoBack(); return FReply::Handled(); }), true, 20, 200.0f);
}

// ---------------------------------------------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------------------------------------------

TSharedRef<SWidget> SURMainMenu::BuildMain()
{
	TSharedPtr<SButton> PlayButton;

	auto Item = [this](const FText& Label, EScreen Target)
	{
		return URUI::MakeButton(Label, FOnClicked::CreateLambda([this, Target]() { ShowScreen(Target); return FReply::Handled(); }), true, 24, 420.0f);
	};

	TSharedRef<SWidget> Menu =
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("GameTitle", "ULTIMATE RACING")).Font(URUI::Title(64)).ColorAndOpacity(URUI::TextColor())
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(4, 0, 0, 36)
		[
			SNew(STextBlock).Text(LOCTEXT("GameSubtitle", "V2")).Font(URUI::Title(30)).ColorAndOpacity(URUI::Accent())
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			URUI::MakeButton(
				TAttribute<FText>::CreateLambda([this]()
				{
					const UURProfileSubsystem* Profile = GetProfile();
					return FText::Format(LOCTEXT("CareerButton", "CAREER   {0}/{1} ★"), FText::AsNumber(Profile ? Profile->GetTotalCareerStars() : 0), FText::AsNumber(FURCareer::GetMaxCareerStars()));
				}),
				FOnClicked::CreateLambda([this]() { CareerChapter = -1; SelectedCareerEvent = NAME_None; ShowScreen(EScreen::Career); return FReply::Handled(); }), true, 30, 420.0f, &PlayButton)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			URUI::MakeButton(
				TAttribute<FText>::CreateLambda([this]()
				{
					const UURProfileSubsystem* Profile = GetProfile();
					return FText::Format(LOCTEXT("MissionsButton", "MISSIONS   {0}/{1} ★"), FText::AsNumber(Profile ? Profile->GetTotalMissionStars() : 0), FText::AsNumber(FURCareer::GetMaxMissionStars()));
				}),
				FOnClicked::CreateLambda([this]() { ShowScreen(EScreen::Missions); return FReply::Handled(); }), true, 24, 420.0f)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
		[
			URUI::MakeButton(LOCTEXT("QuickRace", "QUICK RACE"), FOnClicked::CreateLambda([this]() { ShowScreen(EScreen::Race); return FReply::Handled(); }), true, 24, 420.0f)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Item(LOCTEXT("FreeRoam", "FREE ROAM"), EScreen::FreeRoam) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Item(LOCTEXT("Multiplayer", "MULTIPLAYER"), EScreen::Multiplayer) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Item(LOCTEXT("Garage", "GARAGE"), EScreen::Garage) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Item(LOCTEXT("Dealership", "DEALERSHIP"), EScreen::Dealership) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Item(LOCTEXT("Settings", "SETTINGS"), EScreen::Settings) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 30)
		[
			URUI::MakeButton(LOCTEXT("Quit", "QUIT"), FOnClicked::CreateLambda([this]()
			{
				FURGameFlow::QuitGame(PlayerController.Get());
				return FReply::Handled();
			}), true, 24, 420.0f)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Font(URUI::Font(17)).ColorAndOpacity(URUI::MutedText())
			.Text_Lambda([this]()
			{
				const UURProfileSubsystem* Profile = GetProfile();
				const FURVehicleSpec* Spec = Profile ? FindSpec(Profile->GetSelectedVehicle()) : nullptr;
				return Spec ? FText::Format(LOCTEXT("CurrentCar", "CAR: {0}  ({1})"), FText::FromString(Spec->DisplayName), ClassName(Spec->VehicleClass)) : FText::GetEmpty();
			})
		];

	FirstFocus[static_cast<int32>(EScreen::Main)] = PlayButton;
	return Menu;
}

// ---------------------------------------------------------------------------------------------------------------
// Race setup
// ---------------------------------------------------------------------------------------------------------------

TSharedRef<SWidget> SURMainMenu::BuildRace()
{
	TSharedPtr<SButton> StartButton;

	TSharedRef<SWidget> Screen = URUI::MakePanel(
		SNew(SBox).WidthOverride(760.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				ScreenTitle(LOCTEXT("RaceTitle", "QUICK RACE"), LOCTEXT("RaceSub", "Any event on any circuit: circuit race, time trial, drift, elimination, sprint, drag, speed trap (camera speeds win) or checkpoint rush (beat the clock). Coins for finishing, podiums, records and scores. A championship runs 3 rounds over all circuits."))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				URUI::MakeCycler(LOCTEXT("Mode", "Event"),
					TAttribute<FText>::CreateLambda([this]() { return StaticEnum<EURRaceMode>()->GetDisplayNameTextByValue(static_cast<int64>(RaceMode)); }),
					[this](int32 Dir)
					{
						const int32 NumModes = StaticEnum<EURRaceMode>()->NumEnums() - 1;	// minus the hidden _MAX entry
						RaceMode = static_cast<EURRaceMode>((static_cast<int32>(RaceMode) + Dir + NumModes) % NumModes);
					})
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				URUI::MakeCycler(LOCTEXT("Track", "Circuit"),
					TAttribute<FText>::CreateLambda([this]()
					{
						return FText::FromString(AURRaceTrack::GetPresetLayoutName(RaceMode == EURRaceMode::Drag ? AURRaceTrack::DragStripLayout : RaceTrack));
					}),
					[this](int32 Dir) { RaceTrack = (RaceTrack + Dir + AURRaceTrack::GetNumPresetLayouts()) % AURRaceTrack::GetNumPresetLayouts(); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				URUI::MakeCycler(LOCTEXT("Laps", "Laps"),
					TAttribute<FText>::CreateLambda([this]()
					{
						return RaceMode == EURRaceMode::Sprint || RaceMode == EURRaceMode::Drag ? LOCTEXT("NoLaps", "- (one run)") : FText::AsNumber(RaceLaps);
					}),
					[this](int32 Dir) { RaceLaps = FMath::Clamp(RaceLaps + Dir, 1, 10); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				URUI::MakeCycler(LOCTEXT("Opponents", "AI opponents"),
					TAttribute<FText>::CreateLambda([this]() { return FText::AsNumber(RaceOpponents); }),
					[this](int32 Dir) { RaceOpponents = FMath::Clamp(RaceOpponents + Dir, 0, 11); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				URUI::MakeCycler(LOCTEXT("Difficulty", "Difficulty"),
					TAttribute<FText>::CreateLambda([this]() { return DifficultyName(RaceDifficulty); }),
					[this](int32 Dir) { RaceDifficulty = static_cast<EURAIDifficulty>(FMath::Clamp(static_cast<int32>(RaceDifficulty) + Dir, 0, 3)); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 16)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Font(URUI::Font(18)).ColorAndOpacity(URUI::TextColor())
					.Text_Lambda([this]()
					{
						const UURProfileSubsystem* Profile = GetProfile();
						const FURVehicleSpec* Spec = Profile ? FindSpec(Profile->GetSelectedVehicle()) : nullptr;
						return Spec ? FText::Format(LOCTEXT("RaceCar", "Your car: {0}"), FText::FromString(Spec->DisplayName)) : FText::GetEmpty();
					})
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					URUI::MakeButton(LOCTEXT("ChangeCar", "CHANGE CAR"), FOnClicked::CreateLambda([this]() { ShowScreen(EScreen::Garage); return FReply::Handled(); }), true, 18)
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)
				[
					URUI::MakeButton(LOCTEXT("StartRace", "START EVENT"), FOnClicked::CreateLambda([this]()
					{
						FURGameFlow::StartRace(PlayerController.Get(), RaceLaps, RaceOpponents, RaceDifficulty, RaceMode, RaceTrack);
						return FReply::Handled();
					}), true, 24, 260.0f, &StartButton)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)
				[
					URUI::MakeButton(LOCTEXT("StartChampionship", "CHAMPIONSHIP"), FOnClicked::CreateLambda([this]()
					{
						FURGameFlow::StartChampionship(PlayerController.Get(), RaceLaps, RaceOpponents, RaceDifficulty);
						return FReply::Handled();
					}), true, 24, 240.0f)
				]
				+ SHorizontalBox::Slot().AutoWidth() [ BackButton() ]
			]
		]);

	FirstFocus[static_cast<int32>(EScreen::Race)] = StartButton;
	return Screen;
}

// ---------------------------------------------------------------------------------------------------------------
// Free roam
// ---------------------------------------------------------------------------------------------------------------

TSharedRef<SWidget> SURMainMenu::BuildFreeRoam()
{
	TSharedPtr<SButton> StartButton;

	TSharedRef<SWidget> Screen = URUI::MakePanel(
		SNew(SBox).WidthOverride(760.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				ScreenTitle(LOCTEXT("FreeTitle", "FREE ROAM"), LOCTEXT("FreeSub", "Drive the city district and the ring highway at your own pace. Find coins hidden around the map; each one is worth 250 coins and stays collected."))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 20)
			[
				SNew(STextBlock).Font(URUI::Font(18)).ColorAndOpacity(URUI::Gold())
				.Text_Lambda([this]()
				{
					const UURProfileSubsystem* Profile = GetProfile();
					return Profile ? FText::Format(LOCTEXT("CoinsFound", "World coins found: {0}"), FText::AsNumber(Profile->GetNumWorldCoinsCollected())) : FText::GetEmpty();
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)
				[
					URUI::MakeButton(LOCTEXT("StartFree", "START FREE ROAM"), FOnClicked::CreateLambda([this]()
					{
						FURGameFlow::StartFreeRoam(PlayerController.Get());
						return FReply::Handled();
					}), true, 24, 340.0f, &StartButton)
				]
				+ SHorizontalBox::Slot().AutoWidth() [ BackButton() ]
			]
		]);

	FirstFocus[static_cast<int32>(EScreen::FreeRoam)] = StartButton;
	return Screen;
}

// ---------------------------------------------------------------------------------------------------------------
// Multiplayer
// ---------------------------------------------------------------------------------------------------------------

TSharedRef<SWidget> SURMainMenu::BuildMultiplayer()
{
	TSharedPtr<SButton> HostButton;

	TSharedRef<SWidget> Screen = URUI::MakePanel(
		SNew(SBox).WidthOverride(760.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				ScreenTitle(LOCTEXT("MPTitle", "MULTIPLAYER"), LOCTEXT("MPSub", "Direct-connect racing over LAN or the internet (port 7777). The host's computer runs the race; checkpoints and results are validated by the host."))
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(STextBlock).Text(LOCTEXT("HostHeader", "HOST A RACE")).Font(URUI::Font(18, TEXT("Bold"))).ColorAndOpacity(URUI::Accent())
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				URUI::MakeCycler(LOCTEXT("MPLaps", "Laps"),
					TAttribute<FText>::CreateLambda([this]() { return FText::AsNumber(RaceLaps); }),
					[this](int32 Dir) { RaceLaps = FMath::Clamp(RaceLaps + Dir, 1, 10); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				URUI::MakeCycler(LOCTEXT("MPAI", "AI opponents"),
					TAttribute<FText>::CreateLambda([this]() { return FText::AsNumber(RaceOpponents); }),
					[this](int32 Dir) { RaceOpponents = FMath::Clamp(RaceOpponents + Dir, 0, 11); })
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 20).HAlign(HAlign_Left)
			[
				URUI::MakeButton(LOCTEXT("Host", "HOST RACE"), FOnClicked::CreateLambda([this]()
				{
					FURGameFlow::HostRace(PlayerController.Get(), RaceLaps, RaceOpponents, RaceDifficulty, RaceMode, RaceTrack);
					return FReply::Handled();
				}), true, 22, 300.0f, &HostButton)
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(STextBlock).Text(LOCTEXT("JoinHeader", "JOIN A RACE")).Font(URUI::Font(18, TEXT("Bold"))).ColorAndOpacity(URUI::Accent())
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0, 0, 12, 0).VAlign(VAlign_Center)
				[
					SAssignNew(AddressBox, SEditableTextBox)
					.Font(URUI::Font(20))
					.HintText(LOCTEXT("AddressHint", "Host IP address, e.g. 192.168.1.20"))
					.Text(FText::FromString(TEXT("127.0.0.1")))
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					URUI::MakeButton(LOCTEXT("Join", "JOIN"), FOnClicked::CreateLambda([this]()
					{
						const FString Address = AddressBox.IsValid() ? AddressBox->GetText().ToString() : FString();
						MultiplayerMessage = FURGameFlow::JoinRace(PlayerController.Get(), Address)
							? FText::Format(LOCTEXT("Joining", "Connecting to {0}..."), FText::FromString(Address))
							: LOCTEXT("BadAddress", "Enter a valid IP address or host name.");
						return FReply::Handled();
					}), true, 22, 160.0f)
				]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 16)
			[
				SNew(STextBlock).Font(URUI::Font(16)).ColorAndOpacity(URUI::MutedText()).Text_Lambda([this]() { return MultiplayerMessage; })
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left) [ BackButton() ]
		]);

	FirstFocus[static_cast<int32>(EScreen::Multiplayer)] = HostButton;
	return Screen;
}

// ---------------------------------------------------------------------------------------------------------------
// Vehicle details (garage + dealership)
// ---------------------------------------------------------------------------------------------------------------

TSharedRef<SWidget> SURMainMenu::BuildVehicleDetails(TFunction<FName()> GetVehicle)
{
	auto Spec = [this, GetVehicle]() { return FindSpec(GetVehicle()); };
	auto Rating = [Spec](float (FURVehicleSpec::*Getter)() const)
	{
		return TAttribute<float>::CreateLambda([Spec, Getter]() { const FURVehicleSpec* S = Spec(); return S ? (S->*Getter)() : 0.0f; });
	};
	auto Fact = [Spec](TFunction<FText(const FURVehicleSpec&)> Format)
	{
		return SNew(STextBlock).Font(URUI::Font(16)).ColorAndOpacity(URUI::TextColor())
			.Text_Lambda([Spec, Format]() { const FURVehicleSpec* S = Spec(); return S ? Format(*S) : FText::GetEmpty(); });
	};

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Font(URUI::Title(32)).ColorAndOpacity(URUI::TextColor())
			.Text_Lambda([Spec]() { const FURVehicleSpec* S = Spec(); return S ? FText::FromString(S->DisplayName) : FText::GetEmpty(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(STextBlock).Font(URUI::Font(16)).ColorAndOpacity(URUI::Accent())
			.Text_Lambda([Spec]()
			{
				const FURVehicleSpec* S = Spec();
				return S ? FText::Format(LOCTEXT("ClassLine", "{0}  /  {1}"), FText::FromString(S->Manufacturer.ToUpper()), ClassName(S->VehicleClass)) : FText::GetEmpty();
			})
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6) [ URUI::MakeStatBar(LOCTEXT("Speed", "Top speed"), Rating(&FURVehicleSpec::GetSpeedRating)) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6) [ URUI::MakeStatBar(LOCTEXT("Accel", "Acceleration"), Rating(&FURVehicleSpec::GetAccelerationRating)) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6) [ URUI::MakeStatBar(LOCTEXT("Handling", "Handling"), Rating(&FURVehicleSpec::GetHandlingRating)) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14) [ URUI::MakeStatBar(LOCTEXT("Braking", "Braking"), Rating(&FURVehicleSpec::GetBrakingRating)) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			Fact([](const FURVehicleSpec& S) { return FText::Format(LOCTEXT("F1", "Top speed {0} km/h    Torque {1} Nm    {2} rpm"), FText::AsNumber(FMath::RoundToInt(S.TopSpeedKmh)), FText::AsNumber(FMath::RoundToInt(S.MaxTorqueNm)), FText::AsNumber(FMath::RoundToInt(S.MaxRPM))); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4)
		[
			Fact([](const FURVehicleSpec& S) { return FText::Format(LOCTEXT("F2", "Weight {0} kg    {1}    {2}-speed{3}"), FText::AsNumber(FMath::RoundToInt(S.MassKg)), DrivetrainName(S.Drivetrain), FText::AsNumber(S.GearRatios.Num()), S.bTurbo ? LOCTEXT("Turbo", "    Turbo") : FText::GetEmpty()); })
		];
}

// ---------------------------------------------------------------------------------------------------------------
// Garage
// ---------------------------------------------------------------------------------------------------------------

TSharedRef<SWidget> SURMainMenu::BuildGarage()
{
	return URUI::MakePanel(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 24, 0)
		[
			SNew(SBox).WidthOverride(340.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					ScreenTitle(LOCTEXT("GarageTitle", "GARAGE"), LOCTEXT("GarageSub", "Your cars"))
				]
				+ SVerticalBox::Slot().FillHeight(1.0f)
				[
					SNew(SBox).HeightOverride(520.0f)
					[
						SNew(SScrollBox) + SScrollBox::Slot() [ SAssignNew(GarageList, SVerticalBox) ]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0) [ BackButton() ]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(560.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildVehicleDetails([this]() { return GarageHighlighted; })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 24, 0, 0).HAlign(HAlign_Left)
				[
					URUI::MakeButton(
						TAttribute<FText>::CreateLambda([this]()
						{
							const UURProfileSubsystem* Profile = GetProfile();
							return Profile && Profile->GetSelectedVehicle() == GarageHighlighted ? LOCTEXT("Selected", "SELECTED") : LOCTEXT("Select", "DRIVE THIS CAR");
						}),
						FOnClicked::CreateLambda([this]()
						{
							if (UURProfileSubsystem* Profile = GetProfile())
							{
								Profile->SelectVehicle(GarageHighlighted);
								RebuildGarageList();
							}
							return FReply::Handled();
						}),
						TAttribute<bool>::CreateLambda([this]() { const UURProfileSubsystem* Profile = GetProfile(); return Profile && Profile->GetSelectedVehicle() != GarageHighlighted; }),
						22, 300.0f)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0).HAlign(HAlign_Left)
				[
					URUI::MakeButton(LOCTEXT("Customize", "CUSTOMIZE / UPGRADE"),
						FOnClicked::CreateLambda([this]()
						{
							CustomizeVehicle = GarageHighlighted;
							ShowScreen(EScreen::Customize);
							return FReply::Handled();
						}),
						TAttribute<bool>::CreateLambda([this]() { const UURProfileSubsystem* Profile = GetProfile(); return Profile && Profile->OwnsVehicle(GarageHighlighted); }),
						22, 300.0f)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)
				[
					SNew(STextBlock).Font(URUI::Font(16)).ColorAndOpacity(URUI::Accent())
					.Text_Lambda([this]()
					{
						const UURProfileSubsystem* Profile = GetProfile();
						const FURVehicleSpec* Spec = FindSpec(GarageHighlighted);
						if (!Profile || !Spec)
						{
							return FText::GetEmpty();
						}
						const FURVehicleCustomization Custom = Profile->GetCustomization(GarageHighlighted);
						int32 Levels = 0;
						for (int32 i = 0; i < FURUpgrades::NumTypes; ++i)
						{
							Levels += FURUpgrades::GetLevel(Custom, static_cast<EURUpgradeType>(i));
						}
						return FText::Format(LOCTEXT("GaragePI", "PERFORMANCE INDEX {0}    UPGRADES {1}/{2}"),
							FText::AsNumber(FURUpgrades::GetPerformanceIndex(FURUpgrades::ApplyToSpec(*Spec, Custom))), FText::AsNumber(Levels), FText::AsNumber(FURUpgrades::NumTypes * FURUpgrades::MaxLevel));
					})
				]
			]
		]);
}

void SURMainMenu::RebuildGarageList()
{
	if (!GarageList.IsValid())
	{
		return;
	}
	GarageList->ClearChildren();

	const UURProfileSubsystem* Profile = GetProfile();
	if (!Profile)
	{
		return;
	}

	TSharedPtr<SButton> First;
	for (const FURVehicleSpec& Spec : UURVehicleCatalog::Get()->Vehicles)
	{
		if (!Profile->OwnsVehicle(Spec.Id))
		{
			continue;
		}
		const FName Id = Spec.Id;
		const bool bSelected = Profile->GetSelectedVehicle() == Id;
		TSharedPtr<SButton> Button;
		GarageList->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			URUI::MakeButton(FText::FromString(bSelected ? Spec.DisplayName + TEXT("  *") : Spec.DisplayName),
				FOnClicked::CreateLambda([this, Id]()
				{
					GarageHighlighted = Id;
					PreviewVehicle(Id);
					return FReply::Handled();
				}), true, 18, 320.0f, &Button)
		];
		if (!First.IsValid() || bSelected)
		{
			First = Button;
		}
	}
	FirstFocus[static_cast<int32>(EScreen::Garage)] = First;
}

// ---------------------------------------------------------------------------------------------------------------
// Dealership
// ---------------------------------------------------------------------------------------------------------------

TSharedRef<SWidget> SURMainMenu::BuildDealership()
{
	return URUI::MakePanel(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 24, 0)
		[
			SNew(SBox).WidthOverride(400.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					ScreenTitle(LOCTEXT("DealerTitle", "DEALERSHIP"), LOCTEXT("DealerSub", "Preview and buy new cars"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
				[
					URUI::MakeCycler(LOCTEXT("Class", "Class"),
						TAttribute<FText>::CreateLambda([this]() { return DealerClassFilter < 0 ? LOCTEXT("AllClasses", "All") : ClassName(static_cast<EURVehicleClass>(DealerClassFilter)); }),
						[this](int32 Dir)
						{
							const int32 NumClasses = static_cast<int32>(EURVehicleClass::OffRoad) + 1;
							DealerClassFilter = ((DealerClassFilter + 1 + Dir) % (NumClasses + 1) + (NumClasses + 1)) % (NumClasses + 1) - 1;
							RebuildDealershipList();
						})
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(460.0f)
					[
						SNew(SScrollBox) + SScrollBox::Slot() [ SAssignNew(DealershipList, SVerticalBox) ]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0) [ BackButton() ]
			]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(560.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					BuildVehicleDetails([this]() { return DealerHighlighted; })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 18, 0, 0)
				[
					SNew(STextBlock).Font(URUI::Font(26, TEXT("Bold"))).ColorAndOpacity(URUI::Gold())
					.Text_Lambda([this]()
					{
						const FURVehicleSpec* Spec = FindSpec(DealerHighlighted);
						const UURProfileSubsystem* Profile = GetProfile();
						if (!Spec || !Profile)
						{
							return FText::GetEmpty();
						}
						return Profile->OwnsVehicle(Spec->Id) ? LOCTEXT("Owned", "OWNED") : URUI::Coins(Spec->Price);
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0).HAlign(HAlign_Left)
				[
					URUI::MakeButton(LOCTEXT("Buy", "BUY"),
						FOnClicked::CreateLambda([this]()
						{
							bConfirmVisible = true;
							if (ConfirmButton.IsValid())
							{
								FSlateApplication::Get().SetAllUserFocus(ConfirmButton, EFocusCause::SetDirectly);
							}
							return FReply::Handled();
						}),
						TAttribute<bool>::CreateLambda([this]()
						{
							const FURVehicleSpec* Spec = FindSpec(DealerHighlighted);
							const UURProfileSubsystem* Profile = GetProfile();
							return Spec && Profile && !Profile->OwnsVehicle(Spec->Id) && Profile->CanAfford(Spec->Price);
						}),
						22, 300.0f)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
				[
					SNew(STextBlock).Font(URUI::Font(16)).AutoWrapText(true)
					.ColorAndOpacity(URUI::MutedText())
					.Text_Lambda([this]()
					{
						if (!DealerMessage.IsEmpty())
						{
							return DealerMessage;
						}
						const FURVehicleSpec* Spec = FindSpec(DealerHighlighted);
						const UURProfileSubsystem* Profile = GetProfile();
						if (Spec && Profile && !Profile->OwnsVehicle(Spec->Id) && !Profile->CanAfford(Spec->Price))
						{
							return FText::Format(LOCTEXT("NeedMore", "You need {0} more coins. Win races and find coins in free roam."), FText::AsNumber(Spec->Price - Profile->GetCoins()));
						}
						return FText::GetEmpty();
					})
				]
			]
		]);
}

void SURMainMenu::RebuildDealershipList()
{
	if (!DealershipList.IsValid())
	{
		return;
	}
	DealershipList->ClearChildren();

	const UURProfileSubsystem* Profile = GetProfile();
	TSharedPtr<SButton> First;
	bool bHighlightVisible = false;

	for (const FURVehicleSpec& Spec : UURVehicleCatalog::Get()->Vehicles)
	{
		if (DealerClassFilter >= 0 && static_cast<int32>(Spec.VehicleClass) != DealerClassFilter)
		{
			continue;
		}
		const FName Id = Spec.Id;
		const bool bOwned = Profile && Profile->OwnsVehicle(Id);
		const FText Label = FText::Format(LOCTEXT("DealerRow", "{0}   {1}"), FText::FromString(Spec.DisplayName),
			bOwned ? LOCTEXT("RowOwned", "[OWNED]") : FText::Format(LOCTEXT("RowPrice", "{0}"), FText::AsNumber(Spec.Price)));

		TSharedPtr<SButton> Button;
		DealershipList->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			URUI::MakeButton(Label, FOnClicked::CreateLambda([this, Id]()
			{
				DealerHighlighted = Id;
				DealerMessage = FText::GetEmpty();
				PreviewVehicle(Id);
				return FReply::Handled();
			}), true, 17, 380.0f, &Button)
		];
		if (!First.IsValid())
		{
			First = Button;
			if (!bHighlightVisible && DealerHighlighted.IsNone())
			{
				DealerHighlighted = Id;
			}
		}
		bHighlightVisible |= (Id == DealerHighlighted);
	}

	// keep the details panel on a car that is in the filtered list
	if (!bHighlightVisible)
	{
		for (const FURVehicleSpec& Spec : UURVehicleCatalog::Get()->Vehicles)
		{
			if (DealerClassFilter < 0 || static_cast<int32>(Spec.VehicleClass) == DealerClassFilter)
			{
				DealerHighlighted = Spec.Id;
				PreviewVehicle(Spec.Id);
				break;
			}
		}
	}
	FirstFocus[static_cast<int32>(EScreen::Dealership)] = First;
}

TSharedRef<SWidget> SURMainMenu::BuildConfirmDialog()
{
	return URUI::MakePanel(
		SNew(SBox).WidthOverride(620.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
			[
				SNew(STextBlock).Text(LOCTEXT("ConfirmTitle", "CONFIRM PURCHASE")).Font(URUI::Title(30)).ColorAndOpacity(URUI::TextColor())
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 24)
			[
				SNew(STextBlock).Font(URUI::Font(18)).ColorAndOpacity(URUI::TextColor()).AutoWrapText(true)
				.Text_Lambda([this]()
				{
					const FURVehicleSpec* Spec = FindSpec(DealerHighlighted);
					const UURProfileSubsystem* Profile = GetProfile();
					if (!Spec || !Profile)
					{
						return FText::GetEmpty();
					}
					return FText::Format(LOCTEXT("ConfirmText", "Buy the {0} for {1} coins?\nBalance after purchase: {2} coins."),
						FText::FromString(Spec->DisplayName), FText::AsNumber(Spec->Price), FText::AsNumber(Profile->GetCoins() - Spec->Price));
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)
				[
					URUI::MakeButton(LOCTEXT("ConfirmBuy", "BUY"), FOnClicked::CreateLambda([this]()
					{
						bConfirmVisible = false;
						if (UURProfileSubsystem* Profile = GetProfile())
						{
							const FURVehicleSpec* Spec = FindSpec(DealerHighlighted);
							switch (Profile->PurchaseVehicle(DealerHighlighted))
							{
							case EURPurchaseResult::Success:
								DealerMessage = FText::Format(LOCTEXT("Bought", "The {0} is now in your garage."), FText::FromString(Spec ? Spec->DisplayName : FString()));
								break;
							case EURPurchaseResult::AlreadyOwned:
								DealerMessage = LOCTEXT("AlreadyOwned", "You already own this car.");
								break;
							case EURPurchaseResult::NotEnoughCoins:
								DealerMessage = LOCTEXT("NotEnough", "Not enough coins.");
								break;
							default:
								DealerMessage = LOCTEXT("Unknown", "This car is not available.");
								break;
							}
						}
						RebuildDealershipList();
						FocusCurrentScreen();
						return FReply::Handled();
					}), true, 22, 220.0f, &ConfirmButton)
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					URUI::MakeButton(LOCTEXT("Cancel", "CANCEL"), FOnClicked::CreateLambda([this]()
					{
						bConfirmVisible = false;
						FocusCurrentScreen();
						return FReply::Handled();
					}), true, 22, 220.0f)
				]
			]
		]);
}

// ---------------------------------------------------------------------------------------------------------------
// Customize: performance upgrades + paint shop
// ---------------------------------------------------------------------------------------------------------------

FURVehicleCustomization SURMainMenu::GetPendingAppearance() const
{
	FURVehicleCustomization Custom;
	if (const UURProfileSubsystem* Profile = GetProfile())
	{
		Custom = Profile->GetCustomization(CustomizeVehicle);
	}
	const TConstArrayView<FURPaintOption> Palette = FURUpgrades::GetPaintPalette();
	Custom.PaintColor = Palette.IsValidIndex(PendingPaint) ? Palette[PendingPaint].Color : FLinearColor::Black;
	Custom.PaintFinish = PendingFinish;
	Custom.RimStyle = PendingRims;
	Custom.SpoilerStyle = PendingSpoiler;
	return Custom;
}

void SURMainMenu::UpdatePaintPreview()
{
	if (AURShowroom* Showroom = AURShowroom::Find(PlayerController.Get()))
	{
		Showroom->SetPreviewCustomization(GetPendingAppearance());
	}
}

TSharedRef<SWidget> SURMainMenu::BuildUpgradeRow(int32 TypeIndex)
{
	const EURUpgradeType Type = static_cast<EURUpgradeType>(TypeIndex);

	auto CurrentLevel = [this, Type]()
	{
		const UURProfileSubsystem* Profile = GetProfile();
		return Profile ? FURUpgrades::GetLevel(Profile->GetCustomization(CustomizeVehicle), Type) : 0;
	};
	auto NextCost = [this, Type, CurrentLevel]()
	{
		const FURVehicleSpec* Spec = FindSpec(CustomizeVehicle);
		const int32 Next = CurrentLevel() + 1;
		return Spec && Next <= FURUpgrades::MaxLevel ? FURUpgrades::GetUpgradeCost(*Spec, Type, Next) : 0;
	};

	// level pips
	TSharedRef<SHorizontalBox> Pips = SNew(SHorizontalBox);
	for (int32 Pip = 1; Pip <= FURUpgrades::MaxLevel; ++Pip)
	{
		Pips->AddSlot().AutoWidth().Padding(0, 0, 5, 0).VAlign(VAlign_Center)
		[
			SNew(SBox).WidthOverride(26.0f).HeightOverride(8.0f)
			[
				SNew(SBorder).BorderImage(URUI::Solid())
				.BorderBackgroundColor_Lambda([CurrentLevel, Pip]() { return CurrentLevel() >= Pip ? FSlateColor(URUI::Accent()) : FSlateColor(FLinearColor(1, 1, 1, 0.1f)); })
			]
		];
	}

	return SNew(SBorder)
		.BorderImage(URUI::Panel())
		.BorderBackgroundColor(URUI::RowColor())
		.Padding(FMargin(16, 8))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 14, 0)
					[
						SNew(STextBlock).Font(URUI::Font(18, TEXT("Bold"))).ColorAndOpacity(URUI::TextColor())
						.Text(FText::FromString(FURUpgrades::GetTypeName(Type)))
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0) [ Pips ]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
					[
						SNew(STextBlock).Font(URUI::Font(15)).ColorAndOpacity(URUI::Accent())
						.Text_Lambda([CurrentLevel]() { return FText::FromString(FString(FURUpgrades::GetLevelName(CurrentLevel())).ToUpper()); })
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 0)
				[
					SNew(STextBlock).Font(URUI::Font(13)).ColorAndOpacity(URUI::MutedText())
					.Text(FText::FromString(FURUpgrades::DescribeEffect(Type)))
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)
			[
				URUI::MakeButton(
					TAttribute<FText>::CreateLambda([CurrentLevel, NextCost]()
					{
						return CurrentLevel() >= FURUpgrades::MaxLevel ? LOCTEXT("MaxLevel", "MAXED") : FText::Format(LOCTEXT("UpgradeFor", "BUY  {0}"), FText::AsNumber(NextCost()));
					}),
					FOnClicked::CreateLambda([this, Type]()
					{
						if (UURProfileSubsystem* Profile = GetProfile())
						{
							const EURPurchaseResult Result = Profile->PurchaseUpgrade(CustomizeVehicle, Type);
							CustomizeMessage = Result == EURPurchaseResult::Success
								? FText::Format(LOCTEXT("Upgraded", "{0} upgraded to {1}"), FText::FromString(FURUpgrades::GetTypeName(Type)),
									FText::FromString(FURUpgrades::GetLevelName(FURUpgrades::GetLevel(Profile->GetCustomization(CustomizeVehicle), Type))))
								: (Result == EURPurchaseResult::NotEnoughCoins ? LOCTEXT("UpNoCoins", "Not enough coins") : LOCTEXT("UpMax", "Already at the highest level"));
						}
						return FReply::Handled();
					}),
					TAttribute<bool>::CreateLambda([this, CurrentLevel, NextCost]()
					{
						const UURProfileSubsystem* Profile = GetProfile();
						return Profile && CurrentLevel() < FURUpgrades::MaxLevel && Profile->CanAfford(NextCost());
					}),
					16, 150.0f)
			]
		];
}

TSharedRef<SWidget> SURMainMenu::BuildCustomize()
{
	// stats of the car as it is now (with bought upgrades)
	auto UpgradedSpec = [this]() -> TOptional<FURVehicleSpec>
	{
		const FURVehicleSpec* Spec = FindSpec(CustomizeVehicle);
		const UURProfileSubsystem* Profile = GetProfile();
		if (!Spec || !Profile)
		{
			return TOptional<FURVehicleSpec>();
		}
		return FURUpgrades::ApplyToSpec(*Spec, Profile->GetCustomization(CustomizeVehicle));
	};
	auto Rating = [UpgradedSpec](float (FURVehicleSpec::*Getter)() const)
	{
		return TAttribute<float>::CreateLambda([UpgradedSpec, Getter]() { const TOptional<FURVehicleSpec> S = UpgradedSpec(); return S.IsSet() ? (S.GetValue().*Getter)() : 0.0f; });
	};

	TSharedRef<SVerticalBox> Upgrades = SNew(SVerticalBox);
	for (int32 i = 0; i < FURUpgrades::NumTypes; ++i)
	{
		Upgrades->AddSlot().AutoHeight().Padding(0, 0, 0, 6) [ BuildUpgradeRow(i) ];
	}

	auto Step = [](int32& Value, int32 Dir, int32 Min, int32 Max)
	{
		Value = Value + Dir > Max ? Min : (Value + Dir < Min ? Max : Value + Dir);
	};

	TSharedPtr<SButton> FirstButton;
	TSharedRef<SWidget> Panel = URUI::MakePanel(
		SNew(SHorizontalBox)
		// upgrades
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 28, 0)
		[
			SNew(SBox).WidthOverride(600.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).Font(URUI::Title(40)).ColorAndOpacity(URUI::TextColor()).Text(LOCTEXT("CustomizeTitle", "CUSTOMIZE"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 2, 0, 14)
				[
					SNew(STextBlock).Font(URUI::Font(18)).ColorAndOpacity(URUI::Accent())
					.Text_Lambda([this, UpgradedSpec]()
					{
						const FURVehicleSpec* Spec = FindSpec(CustomizeVehicle);
						const TOptional<FURVehicleSpec> Up = UpgradedSpec();
						return Spec && Up.IsSet()
							? FText::Format(LOCTEXT("CustomizeSub", "{0}    PI {1}"), FText::FromString(Spec->DisplayName), FText::AsNumber(FURUpgrades::GetPerformanceIndex(Up.GetValue())))
							: FText::GetEmpty();
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
				[
					SNew(STextBlock).Font(URUI::Font(16, TEXT("Bold"))).ColorAndOpacity(URUI::MutedText()).Text(LOCTEXT("PerfHeader", "PERFORMANCE"))
				]
				+ SVerticalBox::Slot().AutoHeight() [ Upgrades ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 4) [ URUI::MakeStatBar(LOCTEXT("CSpeed", "Top speed"), Rating(&FURVehicleSpec::GetSpeedRating)) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4) [ URUI::MakeStatBar(LOCTEXT("CAccel", "Acceleration"), Rating(&FURVehicleSpec::GetAccelerationRating)) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4) [ URUI::MakeStatBar(LOCTEXT("CHandling", "Handling"), Rating(&FURVehicleSpec::GetHandlingRating)) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 4) [ URUI::MakeStatBar(LOCTEXT("CBraking", "Braking"), Rating(&FURVehicleSpec::GetBrakingRating)) ]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
				[
					SNew(STextBlock).Font(URUI::Font(15)).ColorAndOpacity(URUI::TextColor())
					.Text_Lambda([UpgradedSpec]()
					{
						const TOptional<FURVehicleSpec> S = UpgradedSpec();
						return S.IsSet() ? FText::Format(LOCTEXT("CFacts", "{0} km/h    {1} Nm    {2} kg    shift {3} s"),
							FText::AsNumber(FMath::RoundToInt(S->TopSpeedKmh)), FText::AsNumber(FMath::RoundToInt(S->MaxTorqueNm)), FText::AsNumber(FMath::RoundToInt(S->MassKg)),
							FText::AsNumber(FMath::RoundToInt(S->ShiftTime * 100.0f) / 100.0f)) : FText::GetEmpty();
					})
				]
			]
		]
		// appearance
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(440.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 62, 0, 8)
				[
					SNew(STextBlock).Font(URUI::Font(16, TEXT("Bold"))).ColorAndOpacity(URUI::MutedText()).Text(LOCTEXT("PaintHeader", "PAINT SHOP  (preview on the car)"))
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					URUI::MakeCycler(LOCTEXT("Colour", "Colour"),
						TAttribute<FText>::CreateLambda([this]()
						{
							const TConstArrayView<FURPaintOption> Palette = FURUpgrades::GetPaintPalette();
							return Palette.IsValidIndex(PendingPaint) ? FText::FromString(Palette[PendingPaint].Name) : LOCTEXT("Factory", "Factory");
						}),
						[this, Step](int32 Dir) { Step(PendingPaint, Dir, -1, FURUpgrades::GetPaintPalette().Num() - 1); UpdatePaintPreview(); }, true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					URUI::MakeCycler(LOCTEXT("Finish", "Finish"),
						TAttribute<FText>::CreateLambda([this]() { return FText::FromString(FURUpgrades::GetFinishName(PendingFinish)); }),
						[this, Step](int32 Dir) { Step(PendingFinish, Dir, 0, FURUpgrades::NumFinishes - 1); UpdatePaintPreview(); }, true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10).HAlign(HAlign_Left)
				[
					URUI::MakeButton(
						TAttribute<FText>::CreateLambda([this]()
						{
							return PendingPaint < 0 ? LOCTEXT("PaintFactory", "RESTORE FACTORY PAINT  (FREE)") : FText::Format(LOCTEXT("PaintBuy", "APPLY PAINT  {0}"), FText::AsNumber(FURUpgrades::PaintCost));
						}),
						FOnClicked::CreateLambda([this]()
						{
							if (UURProfileSubsystem* Profile = GetProfile())
							{
								const FURVehicleCustomization Pending = GetPendingAppearance();
								const EURPurchaseResult Result = Profile->PurchasePaint(CustomizeVehicle, Pending.PaintColor, Pending.PaintFinish);
								CustomizeMessage = Result == EURPurchaseResult::Success ? LOCTEXT("Painted", "New paint applied")
									: (Result == EURPurchaseResult::NotEnoughCoins ? LOCTEXT("PaintNoCoins", "Not enough coins") : LOCTEXT("PaintSame", "The car already has this paint"));
								UpdatePaintPreview();
							}
							return FReply::Handled();
						}), true, 17, 360.0f, &FirstButton)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					URUI::MakeCycler(LOCTEXT("Rims", "Rims"),
						TAttribute<FText>::CreateLambda([this]() { return FText::FromString(FURUpgrades::GetRimPalette()[FMath::Clamp(PendingRims, 0, FURUpgrades::GetRimPalette().Num() - 1)].Name); }),
						[this, Step](int32 Dir) { Step(PendingRims, Dir, 0, FURUpgrades::GetRimPalette().Num() - 1); UpdatePaintPreview(); }, true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14).HAlign(HAlign_Left)
				[
					URUI::MakeButton(
						TAttribute<FText>::CreateLambda([this]()
						{
							return PendingRims == 0 ? LOCTEXT("RimsFactory", "FIT FACTORY RIMS  (FREE)") : FText::Format(LOCTEXT("RimsBuy", "FIT RIMS  {0}"), FText::AsNumber(FURUpgrades::RimCost));
						}),
						FOnClicked::CreateLambda([this]()
						{
							if (UURProfileSubsystem* Profile = GetProfile())
							{
								const EURPurchaseResult Result = Profile->PurchaseRims(CustomizeVehicle, PendingRims);
								CustomizeMessage = Result == EURPurchaseResult::Success ? LOCTEXT("RimsFitted", "Rims fitted")
									: (Result == EURPurchaseResult::NotEnoughCoins ? LOCTEXT("RimsNoCoins", "Not enough coins") : LOCTEXT("RimsSame", "These rims are already fitted"));
								UpdatePaintPreview();
							}
							return FReply::Handled();
						}), true, 17, 360.0f)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 6)
				[
					URUI::MakeCycler(LOCTEXT("Spoiler", "Aero"),
						TAttribute<FText>::CreateLambda([this]() { return FText::FromString(FURUpgrades::GetSpoilerName(PendingSpoiler)); }),
						[this, Step](int32 Dir) { Step(PendingSpoiler, Dir, 0, FURUpgrades::NumSpoilers - 1); UpdatePaintPreview(); }, true)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14).HAlign(HAlign_Left)
				[
					URUI::MakeButton(
						TAttribute<FText>::CreateLambda([this]()
						{
							return PendingSpoiler == 0 ? LOCTEXT("SpoilerRemove", "REMOVE AERO  (FREE)") : FText::Format(LOCTEXT("SpoilerBuy", "FIT AERO  {0}"), FText::AsNumber(FURUpgrades::SpoilerCost));
						}),
						FOnClicked::CreateLambda([this]()
						{
							if (UURProfileSubsystem* Profile = GetProfile())
							{
								const EURPurchaseResult Result = Profile->PurchaseSpoiler(CustomizeVehicle, PendingSpoiler);
								CustomizeMessage = Result == EURPurchaseResult::Success ? LOCTEXT("SpoilerFitted", "Aero parts fitted")
									: (Result == EURPurchaseResult::NotEnoughCoins ? LOCTEXT("SpoilerNoCoins", "Not enough coins") : LOCTEXT("SpoilerSame", "These aero parts are already fitted"));
								UpdatePaintPreview();
							}
							return FReply::Handled();
						}), true, 17, 360.0f)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
				[
					SNew(STextBlock).Font(URUI::Font(17, TEXT("Bold"))).ColorAndOpacity(URUI::Gold()).AutoWrapText(true)
					.Text_Lambda([this]() { return CustomizeMessage; })
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
				[
					SNew(STextBlock).Font(URUI::Font(13)).ColorAndOpacity(URUI::MutedText()).AutoWrapText(true)
					.Text(LOCTEXT("BodyNote", "Paint, rims and carbon aero parts are cosmetic and show in multiplayer too."))
				]
				+ SVerticalBox::Slot().AutoHeight() [ BackButton() ]
			]
		]);

	FirstFocus[static_cast<int32>(EScreen::Customize)] = FirstButton;
	return Panel;
}

// ---------------------------------------------------------------------------------------------------------------
// Career & missions
// ---------------------------------------------------------------------------------------------------------------

namespace
{
	FString TrackLabel(const FURCareerEvent& Event)
	{
		return AURRaceTrack::GetPresetLayoutName(Event.Mode == EURRaceMode::Drag ? AURRaceTrack::DragStripLayout : Event.Track);
	}

	FString EventSummary(const FURCareerEvent& Event)
	{
		const FString Mode = StaticEnum<EURRaceMode>()->GetDisplayNameTextByValue(static_cast<int64>(Event.Mode)).ToString();
		FString Text = FString::Printf(TEXT("%s  -  %s"), *Mode, *TrackLabel(Event));
		const bool bLaps = !FURRaceRules::IsPointToPoint(Event.Mode);
		if (bLaps)
		{
			Text += FString::Printf(TEXT("  -  %d lap%s"), Event.Laps, Event.Laps == 1 ? TEXT("") : TEXT("s"));
		}
		if (Event.Opponents > 0 && Event.Mode != EURRaceMode::TimeTrial && Event.Mode != EURRaceMode::Drift && Event.Mode != EURRaceMode::Checkpoint)
		{
			Text += FString::Printf(TEXT("  -  %d rival%s (%s)"), Event.Opponents, Event.Opponents == 1 ? TEXT("") : TEXT("s"),
				*StaticEnum<EURAIDifficulty>()->GetDisplayNameTextByValue(static_cast<int64>(Event.Difficulty)).ToString());
		}
		return Text;
	}
}

const FURCareerEvent* SURMainMenu::GetSelectedEvent(bool bMissions) const
{
	return FURCareer::FindEvent(bMissions ? SelectedMission : SelectedCareerEvent);
}

FName SURMainMenu::GetEventCar(const FURCareerEvent& Event) const
{
	const UURProfileSubsystem* Profile = GetProfile();
	const FURVehicleSpec* Own = Profile ? FindSpec(Profile->GetSelectedVehicle()) : nullptr;
	return (!Event.bFixedCar && Own && Own->VehicleClass == Event.CarClass) ? Own->Id : Event.LoanerCar;
}

bool SURMainMenu::IsEventLocked(bool bMissions) const
{
	if (bMissions)
	{
		return false;
	}
	const UURProfileSubsystem* Profile = GetProfile();
	return !Profile || !Profile->IsChapterUnlocked(CareerChapter);
}

void SURMainMenu::RebuildEventList(bool bMissions)
{
	const TSharedPtr<SVerticalBox> List = bMissions ? MissionList : CareerList;
	if (!List.IsValid())
	{
		return;
	}
	List->ClearChildren();

	const UURProfileSubsystem* Profile = GetProfile();
	const TArray<FURCareerEvent>& Events = bMissions ? FURCareer::GetMissions() : FURCareer::GetChapters()[FMath::Clamp(CareerChapter, 0, FURCareer::GetChapters().Num() - 1)].Events;
	const bool bLocked = IsEventLocked(bMissions);

	TSharedPtr<SButton> First;
	for (const FURCareerEvent& Event : Events)
	{
		const FName Id = Event.Id;
		const int32 Stars = Profile ? Profile->GetCareerStars(Id) : 0;
		TSharedPtr<SButton> Button;
		List->AddSlot().AutoHeight().Padding(0, 0, 0, 5)
		[
			SAssignNew(Button, SButton)
			.ButtonStyle(&URUI::ButtonStyle())
			.ContentPadding(FMargin(14, 7))
			.OnClicked_Lambda([this, Id, bMissions]()
			{
				(bMissions ? SelectedMission : SelectedCareerEvent) = Id;
				if (const FURCareerEvent* Picked = FURCareer::FindEvent(Id))
				{
					PreviewVehicle(GetEventCar(*Picked));
				}
				return FReply::Handled();
			})
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(FText::FromString(Event.Name)).Font(URUI::Font(17, TEXT("Bold")))
						.ColorAndOpacity_Lambda([this, Id, bMissions, bLocked]()
						{
							if (bLocked)
							{
								return FSlateColor(URUI::MutedText());
							}
							return (bMissions ? SelectedMission : SelectedCareerEvent) == Id ? FSlateColor(URUI::Accent()) : FSlateColor(URUI::TextColor());
						})
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(FText::FromString(EventSummary(Event))).Font(URUI::Font(12)).ColorAndOpacity(URUI::MutedText()).AutoWrapText(true)
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(10, 0, 0, 0)
				[
					SNew(STextBlock).Text(FText::FromString(bLocked ? FString(TEXT("LOCKED")) : FURCareer::StarsText(Stars)))
					.Font(URUI::Font(bLocked ? 13 : 20, TEXT("Bold"))).ColorAndOpacity(bLocked ? URUI::MutedText() : URUI::Gold())
				]
			]
		];
		if (!First.IsValid() || Id == (bMissions ? SelectedMission : SelectedCareerEvent))
		{
			First = Button;
		}
	}
	FirstFocus[static_cast<int32>(bMissions ? EScreen::Missions : EScreen::Career)] = First;
}

TSharedRef<SWidget> SURMainMenu::BuildEventBrowser(bool bMissions)
{
	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	Left->AddSlot().AutoHeight()
	[
		ScreenTitle(bMissions ? LOCTEXT("MissionsTitle", "MISSIONS") : LOCTEXT("CareerTitle", "CAREER"),
			bMissions ? LOCTEXT("MissionsSub", "One goal each, in a set car. Earn up to three stars per mission.")
					  : LOCTEXT("CareerSub", "Five chapters from street cars to hypercars. Stars unlock the next chapter; coins are paid for every new star."))
	];

	if (!bMissions)
	{
		Left->AddSlot().AutoHeight().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("Chapter", "Chapter"),
				TAttribute<FText>::CreateLambda([this]() { return FText::FromString(FURCareer::GetChapters()[FMath::Clamp(CareerChapter, 0, FURCareer::GetChapters().Num() - 1)].Name); }),
				[this](int32 Dir)
				{
					const int32 Num = FURCareer::GetChapters().Num();
					CareerChapter = (FMath::Clamp(CareerChapter, 0, Num - 1) + Dir + Num) % Num;
					SelectedCareerEvent = FURCareer::GetChapters()[CareerChapter].Events[0].Id;
					RebuildEventList(false);
					PreviewVehicle(GetEventCar(FURCareer::GetChapters()[CareerChapter].Events[0]));
				}, true)
		];
		Left->AddSlot().AutoHeight().Padding(2, 0, 0, 10)
		[
			SNew(STextBlock).Font(URUI::Font(14)).AutoWrapText(true)
			.ColorAndOpacity_Lambda([this]() { return IsEventLocked(false) ? FSlateColor(URUI::Accent()) : FSlateColor(URUI::MutedText()); })
			.Text_Lambda([this]()
			{
				const UURProfileSubsystem* Profile = GetProfile();
				const FURCareerChapter& Chapter = FURCareer::GetChapters()[FMath::Clamp(CareerChapter, 0, FURCareer::GetChapters().Num() - 1)];
				const int32 Have = Profile ? Profile->GetTotalCareerStars() : 0;
				if (IsEventLocked(false))
				{
					return FText::Format(LOCTEXT("ChapterLocked", "LOCKED  -  needs {0} career stars (you have {1})"), FText::AsNumber(Chapter.StarsToUnlock), FText::AsNumber(Have));
				}
				return FText::FromString(Chapter.Blurb);
			})
		];
	}

	Left->AddSlot().AutoHeight()
	[
		SNew(SBox).MaxDesiredHeight(bMissions ? 560.0f : 430.0f)
		[
			SNew(SScrollBox)
			+ SScrollBox::Slot()
			[
				SAssignNew(bMissions ? MissionList : CareerList, SVerticalBox)
			]
		]
	];

	// details of the selected event
	auto Selected = [this, bMissions]() { return GetSelectedEvent(bMissions); };
	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 4)
		[
			SNew(STextBlock).Font(URUI::Title(30)).ColorAndOpacity(URUI::TextColor()).AutoWrapText(true)
			.Text_Lambda([Selected]() { const FURCareerEvent* E = Selected(); return E ? FText::FromString(E->Name.ToUpper()) : FText::GetEmpty(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 10)
		[
			SNew(STextBlock).Font(URUI::Font(14)).ColorAndOpacity(URUI::Accent()).AutoWrapText(true)
			.Text_Lambda([Selected]() { const FURCareerEvent* E = Selected(); return E ? FText::FromString(EventSummary(*E)) : FText::GetEmpty(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(STextBlock).Font(URUI::Font(16)).ColorAndOpacity(URUI::TextColor()).AutoWrapText(true)
			.Text_Lambda([Selected]() { const FURCareerEvent* E = Selected(); return E ? FText::FromString(E->Brief) : FText::GetEmpty(); })
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 14)
		[
			SNew(STextBlock).Font(URUI::Font(15)).ColorAndOpacity(URUI::MutedText()).AutoWrapText(true)
			.Text_Lambda([this, Selected]()
			{
				const FURCareerEvent* E = Selected();
				if (!E)
				{
					return FText::GetEmpty();
				}
				const FName Car = GetEventCar(*E);
				const FURVehicleSpec* Spec = FindSpec(Car);
				const FString Name = Spec ? Spec->DisplayName : Car.ToString();
				const FText ClassText = StaticEnum<EURVehicleClass>()->GetDisplayNameTextByValue(static_cast<int64>(E->CarClass));
				if (E->bFixedCar)
				{
					return FText::Format(LOCTEXT("FixedCar", "Car: {0} (set for this mission)"), FText::FromString(Name));
				}
				const UURProfileSubsystem* Profile = GetProfile();
				if (Profile && Car == Profile->GetSelectedVehicle())
				{
					return FText::Format(LOCTEXT("OwnCar", "Car: your {0} ({1} class)"), FText::FromString(Name), ClassText);
				}
				return FText::Format(LOCTEXT("LoanCar", "Car: loaned {0}. Select one of your own {1} cars in the garage to drive it here instead."), FText::FromString(Name), ClassText);
			})
		];

	// the three star targets
	for (int32 Star = 0; Star < 3; ++Star)
	{
		Right->AddSlot().AutoHeight().Padding(0, 0, 0, 4)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(70.0f)
				[
					SNew(STextBlock).Font(URUI::Font(17, TEXT("Bold"))).ColorAndOpacity(URUI::Gold())
					.Text(FText::FromString(FURCareer::StarsText(Star + 1).Left(Star + 1)))
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(STextBlock).Font(URUI::Font(16)).AutoWrapText(true)
				.ColorAndOpacity_Lambda([this, Selected, Star]()
				{
					const FURCareerEvent* E = Selected();
					const UURProfileSubsystem* Profile = GetProfile();
					const bool bEarned = E && Profile && Profile->GetCareerStars(E->Id) > Star;
					return bEarned ? FSlateColor(URUI::Gold()) : FSlateColor(URUI::TextColor());
				})
				.Text_Lambda([Selected, Star]()
				{
					const FURCareerEvent* E = Selected();
					return E ? FText::FromString(FURCareer::DescribeThreshold(*E, Star)) : FText::GetEmpty();
				})
			]
		];
	}

	TSharedPtr<SButton> StartButton;
	Right->AddSlot().AutoHeight().Padding(0, 12, 0, 16)
	[
		SNew(STextBlock).Font(URUI::Font(15, TEXT("Bold"))).ColorAndOpacity(URUI::Gold()).AutoWrapText(true)
		.Text_Lambda([this, Selected]()
		{
			const FURCareerEvent* E = Selected();
			const UURProfileSubsystem* Profile = GetProfile();
			if (!E)
			{
				return FText::GetEmpty();
			}
			const int32 Stars = Profile ? Profile->GetCareerStars(E->Id) : 0;
			if (Stars >= 3)
			{
				return LOCTEXT("AllStars", "All three stars earned");
			}
			return FText::Format(LOCTEXT("StarRewards", "Rewards: {0} / {1} / {2} coins for 1 / 2 / 3 stars"),
				FText::AsNumber(FURCareer::RewardForStars(*E, 1)), FText::AsNumber(FURCareer::RewardForStars(*E, 2)), FText::AsNumber(FURCareer::RewardForStars(*E, 3)));
		})
	];
	Right->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 12, 0)
		[
			URUI::MakeButton(LOCTEXT("StartEvent", "START"), FOnClicked::CreateLambda([this, bMissions]()
			{
				if (const FURCareerEvent* E = GetSelectedEvent(bMissions))
				{
					if (!IsEventLocked(bMissions))
					{
						FURGameFlow::StartCareerEvent(PlayerController.Get(), *E);
					}
				}
				return FReply::Handled();
			}), TAttribute<bool>::CreateLambda([this, bMissions]() { return !IsEventLocked(bMissions); }), 24, 200.0f, &StartButton)
		]
		+ SHorizontalBox::Slot().AutoWidth() [ BackButton() ]
	];

	return URUI::MakePanel(
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 26, 0)
		[
			SNew(SBox).WidthOverride(470.0f) [ Left ]
		]
		+ SHorizontalBox::Slot().AutoWidth()
		[
			SNew(SBox).WidthOverride(400.0f) [ Right ]
		]);
}

#undef LOCTEXT_NAMESPACE
