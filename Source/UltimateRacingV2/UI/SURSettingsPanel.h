// Ultimate Racing V2 - settings screen (graphics, audio, driving, profile). Used by the main and pause menus.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Core/URSettingsSubsystem.h"

class SURSettingsPanel : public SCompoundWidget
{
public:

	SLATE_BEGIN_ARGS(SURSettingsPanel) {}
		/** Any object in the game world (for subsystems) */
		SLATE_ARGUMENT(TWeakObjectPtr<UObject>, WorldContext)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Re-reads current values (call when the panel is shown) */
	void Refresh();

private:

	TSharedRef<SWidget> MakeTabButton(const FText& Label, int32 Index);
	TSharedRef<SWidget> BuildGraphicsTab();
	TSharedRef<SWidget> BuildAudioTab();
	TSharedRef<SWidget> BuildDrivingTab();
	TSharedRef<SWidget> BuildProfileTab();

	void ApplyGraphics();
	void ModifyDriving(TFunctionRef<void(FURDrivingSettings&)> Change);
	void ModifyAudio(TFunctionRef<void(FURAudioSettings&)> Change);
	UURSettingsSubsystem* GetSettings() const;

	TWeakObjectPtr<UObject> WorldContext;
	FSimpleDelegate OnBack;
	int32 ActiveTab = 0;

	// pending graphics state (applied with the APPLY button)
	EURGraphicsPreset PendingPreset = EURGraphicsPreset::High;
	TArray<FIntPoint> Resolutions;
	int32 ResolutionIndex = 0;
	int32 WindowModeIndex = 0;
	int32 FrameLimitIndex = 0;
	bool bVSync = false;
	int32 ResolutionScalePercent = 100;
	FText GraphicsStatus;

	bool bConfirmReset = false;
};
