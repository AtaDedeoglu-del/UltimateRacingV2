// Ultimate Racing V2 - settings screen (graphics, audio, driving, profile).

#include "UI/SURSettingsPanel.h"
#include "UI/URUIStyle.h"
#include "Core/URProfileSubsystem.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Engine.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Layout/SScrollBox.h"

#define LOCTEXT_NAMESPACE "URSettings"

namespace
{
	const int32 FrameLimits[] = { 30, 60, 90, 120, 144, 160, 240, 0 };
	const EWindowMode::Type WindowModes[] = { EWindowMode::Fullscreen, EWindowMode::WindowedFullscreen, EWindowMode::Windowed };

	FText OnOff(bool b) { return b ? LOCTEXT("On", "On") : LOCTEXT("Off", "Off"); }
	FText Percent(float V) { return FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(V * 100.0f))); }
	int32 Wrap(int32 Value, int32 Count) { return Count > 0 ? ((Value % Count) + Count) % Count : 0; }
	float StepVolume(float V, int32 Dir) { return FMath::Clamp(FMath::RoundToFloat(V * 10.0f + Dir) / 10.0f, 0.0f, 1.0f); }
}

void SURSettingsPanel::Construct(const FArguments& InArgs)
{
	WorldContext = InArgs._WorldContext;
	OnBack = InArgs._OnBack;
	Refresh();

	ChildSlot
	[
		URUI::MakePanel(
			SNew(SBox).WidthOverride(980.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
				[
					SNew(STextBlock).Text(LOCTEXT("Title", "SETTINGS")).Font(URUI::Title(40)).ColorAndOpacity(URUI::TextColor())
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 16)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0) [ MakeTabButton(LOCTEXT("TabGraphics", "GRAPHICS"), 0) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0) [ MakeTabButton(LOCTEXT("TabAudio", "AUDIO"), 1) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0) [ MakeTabButton(LOCTEXT("TabDriving", "DRIVING"), 2) ]
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 8, 0) [ MakeTabButton(LOCTEXT("TabProfile", "PROFILE"), 3) ]
				]
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(SBox).HeightOverride(560.0f)
					[
						SNew(SWidgetSwitcher)
						.WidgetIndex_Lambda([this]() { return ActiveTab; })
						+ SWidgetSwitcher::Slot() [ BuildGraphicsTab() ]
						+ SWidgetSwitcher::Slot() [ BuildAudioTab() ]
						+ SWidgetSwitcher::Slot() [ BuildDrivingTab() ]
						+ SWidgetSwitcher::Slot() [ BuildProfileTab() ]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0).HAlign(HAlign_Left)
				[
					URUI::MakeButton(LOCTEXT("Back", "BACK"), FOnClicked::CreateLambda([this]()
					{
						OnBack.ExecuteIfBound();
						return FReply::Handled();
					}), true, 20, 200.0f)
				]
			])
	];
}

TSharedRef<SWidget> SURSettingsPanel::MakeTabButton(const FText& Label, int32 Index)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			URUI::MakeButton(Label, FOnClicked::CreateLambda([this, Index]()
			{
				ActiveTab = Index;
				bConfirmReset = false;
				return FReply::Handled();
			}), true, 18, 170.0f)
		]
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(SBox).HeightOverride(3.0f)
			[
				SNew(SBorder).BorderImage(URUI::Solid())
				.BorderBackgroundColor_Lambda([this, Index]() { return ActiveTab == Index ? FSlateColor(URUI::Accent()) : FSlateColor(FLinearColor::Transparent); })
			]
		];
}

void SURSettingsPanel::Refresh()
{
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Settings)
	{
		return;
	}

	const EURGraphicsPreset Current = UURSettingsSubsystem::GetGraphicsPreset();
	PendingPreset = Current == EURGraphicsPreset::Custom ? EURGraphicsPreset::High : Current;

	Resolutions.Reset();
	UKismetSystemLibrary::GetSupportedFullscreenResolutions(Resolutions);
	const FIntPoint CurrentRes = Settings->GetScreenResolution();
	Resolutions.AddUnique(CurrentRes);
	Resolutions.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X * A.Y < B.X * B.Y; });
	ResolutionIndex = FMath::Max(0, Resolutions.IndexOfByKey(CurrentRes));

	WindowModeIndex = 0;
	for (int32 i = 0; i < UE_ARRAY_COUNT(WindowModes); ++i)
	{
		if (WindowModes[i] == Settings->GetFullscreenMode())
		{
			WindowModeIndex = i;
		}
	}

	FrameLimitIndex = UE_ARRAY_COUNT(FrameLimits) - 1;
	for (int32 i = 0; i < UE_ARRAY_COUNT(FrameLimits); ++i)
	{
		if (FMath::IsNearlyEqual(static_cast<float>(FrameLimits[i]), Settings->GetFrameRateLimit()))
		{
			FrameLimitIndex = i;
		}
	}

	bVSync = Settings->IsVSyncEnabled();
	ResolutionScalePercent = FMath::Clamp(FMath::RoundToInt(Settings->GetResolutionScaleNormalized() * 100.0f / 5.0f) * 5, 50, 100);
	GraphicsStatus = FText::GetEmpty();
	bConfirmReset = false;
}

UURSettingsSubsystem* SURSettingsPanel::GetSettings() const
{
	return UURSettingsSubsystem::Get(WorldContext.Get());
}

void SURSettingsPanel::ModifyDriving(TFunctionRef<void(FURDrivingSettings&)> Change)
{
	if (UURSettingsSubsystem* Settings = GetSettings())
	{
		FURDrivingSettings Driving = Settings->GetDriving();
		Change(Driving);
		Settings->SetDriving(Driving);
	}
}

void SURSettingsPanel::ModifyAudio(TFunctionRef<void(FURAudioSettings&)> Change)
{
	if (UURSettingsSubsystem* Settings = GetSettings())
	{
		FURAudioSettings Audio = Settings->GetAudio();
		Change(Audio);
		Settings->SetAudio(Audio);
	}
}

void SURSettingsPanel::ApplyGraphics()
{
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Settings)
	{
		return;
	}

	Settings->SetOverallScalabilityLevel(static_cast<int32>(PendingPreset));
	if (Resolutions.IsValidIndex(ResolutionIndex))
	{
		Settings->SetScreenResolution(Resolutions[ResolutionIndex]);
	}
	Settings->SetFullscreenMode(WindowModes[WindowModeIndex]);
	Settings->SetFrameRateLimit(static_cast<float>(FrameLimits[FrameLimitIndex]));
	Settings->SetVSyncEnabled(bVSync);
	Settings->SetResolutionScaleNormalized(ResolutionScalePercent / 100.0f);
	Settings->ApplySettings(false);
	Settings->SaveSettings();

	GraphicsStatus = LOCTEXT("Applied", "Settings applied and saved.");
}

TSharedRef<SWidget> SURSettingsPanel::BuildGraphicsTab()
{
	return SNew(SScrollBox)
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("Quality", "Quality preset"),
				TAttribute<FText>::CreateLambda([this]() { return UURSettingsSubsystem::GetGraphicsPresetName(PendingPreset); }),
				[this](int32 Dir) { PendingPreset = static_cast<EURGraphicsPreset>(Wrap(static_cast<int32>(PendingPreset) + Dir, 5)); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("Resolution", "Resolution"),
				TAttribute<FText>::CreateLambda([this]()
				{
					return Resolutions.IsValidIndex(ResolutionIndex)
						? FText::FromString(FString::Printf(TEXT("%d x %d"), Resolutions[ResolutionIndex].X, Resolutions[ResolutionIndex].Y))
						: LOCTEXT("NoRes", "-");
				}),
				[this](int32 Dir) { ResolutionIndex = Wrap(ResolutionIndex + Dir, Resolutions.Num()); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("WindowMode", "Display mode"),
				TAttribute<FText>::CreateLambda([this]()
				{
					switch (WindowModes[WindowModeIndex])
					{
					case EWindowMode::Fullscreen:         return LOCTEXT("Fullscreen", "Fullscreen");
					case EWindowMode::WindowedFullscreen: return LOCTEXT("Borderless", "Borderless window");
					default:                              return LOCTEXT("Windowed", "Windowed");
					}
				}),
				[this](int32 Dir) { WindowModeIndex = Wrap(WindowModeIndex + Dir, UE_ARRAY_COUNT(WindowModes)); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("FrameLimit", "Frame rate limit"),
				TAttribute<FText>::CreateLambda([this]()
				{
					return FrameLimits[FrameLimitIndex] == 0 ? LOCTEXT("Unlimited", "Unlimited") : FText::FromString(FString::Printf(TEXT("%d FPS"), FrameLimits[FrameLimitIndex]));
				}),
				[this](int32 Dir) { FrameLimitIndex = Wrap(FrameLimitIndex + Dir, UE_ARRAY_COUNT(FrameLimits)); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("VSync", "VSync"),
				TAttribute<FText>::CreateLambda([this]() { return OnOff(bVSync); }),
				[this](int32) { bVSync = !bVSync; })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("ResScale", "Resolution scale"),
				TAttribute<FText>::CreateLambda([this]() { return FText::FromString(FString::Printf(TEXT("%d%%"), ResolutionScalePercent)); }),
				[this](int32 Dir) { ResolutionScalePercent = FMath::Clamp(ResolutionScalePercent + Dir * 5, 50, 100); })
		]
		+ SScrollBox::Slot().Padding(0, 10, 0, 0)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				URUI::MakeButton(LOCTEXT("Apply", "APPLY"), FOnClicked::CreateLambda([this]() { ApplyGraphics(); return FReply::Handled(); }), true, 20, 200.0f)
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).Padding(16, 0, 0, 0)
			[
				SNew(STextBlock).Font(URUI::Font(16)).ColorAndOpacity(URUI::Good()).Text_Lambda([this]() { return GraphicsStatus; })
			]
		]
		+ SScrollBox::Slot().Padding(0, 12, 0, 0)
		[
			SNew(STextBlock).Font(URUI::Font(14)).ColorAndOpacity(URUI::MutedText()).AutoWrapText(true)
			.Text(LOCTEXT("GraphicsHelp", "Low and Medium switch off Lumen global illumination for older GPUs. Ultra matches Unreal's Epic quality; Cinematic is the maximum and intended for screenshots and very fast GPUs."))
		];
}

TSharedRef<SWidget> SURSettingsPanel::BuildAudioTab()
{
	auto VolumeRow = [this](const FText& Label, float FURAudioSettings::* Member)
	{
		return URUI::MakeCycler(Label,
			TAttribute<FText>::CreateLambda([this, Member]()
			{
				const UURSettingsSubsystem* Settings = GetSettings();
				return Settings ? Percent(Settings->GetAudio().*Member) : FText::GetEmpty();
			}),
			[this, Member](int32 Dir) { ModifyAudio([Member, Dir](FURAudioSettings& A) { A.*Member = StepVolume(A.*Member, Dir); }); });
	};

	return SNew(SScrollBox)
		+ SScrollBox::Slot().Padding(0, 0, 0, 6) [ VolumeRow(LOCTEXT("Master", "Master volume"), &FURAudioSettings::MasterVolume) ]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6) [ VolumeRow(LOCTEXT("Engine", "Engine"), &FURAudioSettings::EngineVolume) ]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6) [ VolumeRow(LOCTEXT("Effects", "Effects (tyres, impacts)"), &FURAudioSettings::EffectsVolume) ]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6) [ VolumeRow(LOCTEXT("Interface", "Interface"), &FURAudioSettings::InterfaceVolume) ]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6) [ VolumeRow(LOCTEXT("Ambience", "Ambience"), &FURAudioSettings::AmbienceVolume) ]
		+ SScrollBox::Slot().Padding(0, 12, 0, 0)
		[
			SNew(STextBlock).Font(URUI::Font(14)).ColorAndOpacity(URUI::MutedText()).AutoWrapText(true)
			.Text(LOCTEXT("AudioHelp", "Changes apply immediately and are saved."))
		];
}

TSharedRef<SWidget> SURSettingsPanel::BuildDrivingTab()
{
	auto Driving = [this]() -> FURDrivingSettings
	{
		const UURSettingsSubsystem* Settings = GetSettings();
		return Settings ? Settings->GetDriving() : FURDrivingSettings();
	};

	return SNew(SScrollBox)
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("Handling", "Handling model"),
				TAttribute<FText>::CreateLambda([Driving]() { return Driving().DrivingModel == EURDrivingModel::Arcade ? LOCTEXT("Arcade", "Arcade") : LOCTEXT("Simulation", "Simulation"); }),
				[this](int32) { ModifyDriving([](FURDrivingSettings& D) { D.DrivingModel = D.DrivingModel == EURDrivingModel::Arcade ? EURDrivingModel::Simulation : EURDrivingModel::Arcade; }); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("ABS", "ABS"),
				TAttribute<FText>::CreateLambda([Driving]() { return OnOff(Driving().bABS); }),
				[this](int32) { ModifyDriving([](FURDrivingSettings& D) { D.bABS = !D.bABS; }); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("TC", "Traction control"),
				TAttribute<FText>::CreateLambda([Driving]() { return OnOff(Driving().bTractionControl); }),
				[this](int32) { ModifyDriving([](FURDrivingSettings& D) { D.bTractionControl = !D.bTractionControl; }); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("Vibration", "Controller vibration"),
				TAttribute<FText>::CreateLambda([Driving]() { return OnOff(Driving().bVibration); }),
				[this](int32) { ModifyDriving([](FURDrivingSettings& D) { D.bVibration = !D.bVibration; }); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("Sensitivity", "Steering sensitivity"),
				TAttribute<FText>::CreateLambda([Driving]() { return Percent(Driving().SteeringSensitivity); }),
				[this](int32 Dir) { ModifyDriving([Dir](FURDrivingSettings& D) { D.SteeringSensitivity = FMath::Clamp(FMath::RoundToFloat(D.SteeringSensitivity * 20.0f + Dir) / 20.0f, 0.5f, 1.5f); }); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("Camera", "Default camera"),
				TAttribute<FText>::CreateLambda([Driving]() { return StaticEnum<EURCameraMode>()->GetDisplayNameTextByValue(static_cast<int64>(Driving().CameraMode)); }),
				[this](int32 Dir) { ModifyDriving([Dir](FURDrivingSettings& D) { D.CameraMode = static_cast<EURCameraMode>(Wrap(static_cast<int32>(D.CameraMode) + Dir, static_cast<int32>(EURCameraMode::MAX))); }); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("FOV", "Field of view"),
				TAttribute<FText>::CreateLambda([Driving]() { return FText::FromString(FString::Printf(TEXT("%d"), FMath::RoundToInt(Driving().CameraFOV))); }),
				[this](int32 Dir) { ModifyDriving([Dir](FURDrivingSettings& D) { D.CameraFOV = FMath::Clamp(D.CameraFOV + Dir * 5.0f, 60.0f, 120.0f); }); })
		]
		+ SScrollBox::Slot().Padding(0, 0, 0, 6)
		[
			URUI::MakeCycler(LOCTEXT("Units", "Speed units"),
				TAttribute<FText>::CreateLambda([Driving]() { return Driving().bMetricUnits ? LOCTEXT("Kmh", "km/h") : LOCTEXT("Mph", "mph"); }),
				[this](int32) { ModifyDriving([](FURDrivingSettings& D) { D.bMetricUnits = !D.bMetricUnits; }); })
		];
}

TSharedRef<SWidget> SURSettingsPanel::BuildProfileTab()
{
	auto Line = [this](const FText& Label, TFunction<FText(const UURProfileSubsystem&)> Value)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f)
			[
				SNew(STextBlock).Text(Label).Font(URUI::Font(18)).ColorAndOpacity(URUI::MutedText())
			]
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(STextBlock).Font(URUI::Font(18, TEXT("Bold"))).ColorAndOpacity(URUI::TextColor())
				.Text_Lambda([this, Value]()
				{
					const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(WorldContext.Get());
					return Profile ? Value(*Profile) : FText::GetEmpty();
				})
			];
	};

	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Line(LOCTEXT("PCoins", "Coins"), [](const UURProfileSubsystem& P) { return FText::AsNumber(P.GetCoins()); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Line(LOCTEXT("PCars", "Cars owned"), [](const UURProfileSubsystem& P) { return FText::AsNumber(P.GetOwnedVehicles().Num()); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Line(LOCTEXT("PFinished", "Races finished"), [](const UURProfileSubsystem& P) { return FText::AsNumber(P.GetRacesFinished()); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Line(LOCTEXT("PWins", "Race wins"), [](const UURProfileSubsystem& P) { return FText::AsNumber(P.GetRacesWon()); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8) [ Line(LOCTEXT("PCollect", "World coins found"), [](const UURProfileSubsystem& P) { return FText::AsNumber(P.GetNumWorldCoinsCollected()); }) ]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 24) [ Line(LOCTEXT("PDistance", "Distance driven"), [](const UURProfileSubsystem& P) { return FText::FromString(FString::Printf(TEXT("%.1f km"), P.GetDistanceDrivenKm())); }) ]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
		[
			URUI::MakeButton(TAttribute<FText>::CreateLambda([this]() { return bConfirmReset ? LOCTEXT("ResetConfirm", "PRESS AGAIN TO ERASE ALL PROGRESS") : LOCTEXT("Reset", "RESET PROGRESS"); }),
				FOnClicked::CreateLambda([this]()
				{
					if (!bConfirmReset)
					{
						bConfirmReset = true;
						return FReply::Handled();
					}
					if (UURProfileSubsystem* Profile = UURProfileSubsystem::Get(WorldContext.Get()))
					{
						Profile->ResetProfile();
					}
					bConfirmReset = false;
					return FReply::Handled();
				}), true, 18)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0, 8, 0, 0)
		[
			SNew(STextBlock).Font(URUI::Font(15)).ColorAndOpacity(URUI::Bad())
			.Text_Lambda([this]() { return bConfirmReset ? LOCTEXT("ResetWarn", "This deletes coins, cars, records and collectibles. It cannot be undone.") : FText::GetEmpty(); })
		];
}

#undef LOCTEXT_NAMESPACE
