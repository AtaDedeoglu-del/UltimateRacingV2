// Ultimate Racing V2 - in-game pause menu (races and free roam).

#include "UI/SURPauseMenu.h"
#include "UI/URUIStyle.h"
#include "UI/SURSettingsPanel.h"
#include "Core/URGameFlow.h"
#include "UltimateRacingV2PlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/Layout/SWidgetSwitcher.h"

#define LOCTEXT_NAMESPACE "URPauseMenu"

void SURPauseMenu::Construct(const FArguments& InArgs)
{
	PlayerController = InArgs._PlayerController;
	const bool bCanRestart = InArgs._bCanRestart;

	SAssignNew(SettingsPanel, SURSettingsPanel)
		.WorldContext(PlayerController.Get())
		.OnBack(FSimpleDelegate::CreateLambda([this]() { bShowSettings = false; FocusFirst(); }));

	auto Item = [](const FText& Label, TFunction<void()> Action, TSharedPtr<SButton>* Out = nullptr)
	{
		return URUI::MakeButton(Label, FOnClicked::CreateLambda([Action]() { Action(); return FReply::Handled(); }), true, 24, 420.0f, Out);
	};

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(URUI::Solid())
		.BorderBackgroundColor(FLinearColor(0, 0, 0, 0.55f))
		.HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SWidgetSwitcher)
			.WidgetIndex_Lambda([this]() { return bShowSettings ? 1 : 0; })
			+ SWidgetSwitcher::Slot()
			[
				URUI::MakePanel(
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 24)
					[
						SNew(STextBlock).Text(LOCTEXT("Paused", "PAUSED")).Font(URUI::Title(48)).ColorAndOpacity(URUI::TextColor())
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						Item(LOCTEXT("Resume", "RESUME"), [this]() { if (PlayerController.IsValid()) { PlayerController->SetPauseMenuOpen(false); } }, &ResumeButton)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						bCanRestart
							? Item(LOCTEXT("Restart", "RESTART RACE"), [this]() { if (PlayerController.IsValid()) { PlayerController->RequestRaceRestartFromMenu(); } })
							: SNullWidget::NullWidget
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						Item(LOCTEXT("ResetCar", "RESET CAR"), [this]() { if (PlayerController.IsValid()) { PlayerController->ResetVehicleFromMenu(); } })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 8)
					[
						Item(LOCTEXT("Settings", "SETTINGS"), [this]() { bShowSettings = true; SettingsPanel->Refresh(); })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Item(LOCTEXT("Quit", "QUIT TO MAIN MENU"), [this]() { FURGameFlow::ReturnToMainMenu(PlayerController.Get()); })
					], FMargin(40))
			]
			+ SWidgetSwitcher::Slot()
			[
				SettingsPanel.ToSharedRef()
			]
		]
	];
}

void SURPauseMenu::FocusFirst()
{
	if (FSlateApplication::IsInitialized() && ResumeButton.IsValid())
	{
		FSlateApplication::Get().SetAllUserFocus(ResumeButton, EFocusCause::SetDirectly);
	}
}

FReply SURPauseMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::P || Key == EKeys::Gamepad_FaceButton_Right || Key == EKeys::Gamepad_Special_Right)
	{
		if (bShowSettings)
		{
			bShowSettings = false;
			FocusFirst();
		}
		else if (PlayerController.IsValid())
		{
			PlayerController->SetPauseMenuOpen(false);
		}
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

#undef LOCTEXT_NAMESPACE
