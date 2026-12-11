// Ultimate Racing V2 - in-game pause menu (races and free roam).

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class SButton;
class SURSettingsPanel;
class AUltimateRacingV2PlayerController;

class SURPauseMenu : public SCompoundWidget
{
public:

	SLATE_BEGIN_ARGS(SURPauseMenu) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AUltimateRacingV2PlayerController>, PlayerController)
		SLATE_ARGUMENT(bool, bCanRestart)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual bool SupportsKeyboardFocus() const override { return true; }

	void FocusFirst();

private:

	TWeakObjectPtr<AUltimateRacingV2PlayerController> PlayerController;
	TSharedPtr<SButton> ResumeButton;
	TSharedPtr<SURSettingsPanel> SettingsPanel;
	bool bShowSettings = false;
};
