// Ultimate Racing V2 - loading screen shown while maps load (standalone game).

#include "UI/URLoadingScreenSubsystem.h"
#include "UI/URUIStyle.h"
#include "MoviePlayer.h"
#include "Widgets/Images/SThrobber.h"
#include "UObject/UObjectGlobals.h"

#define LOCTEXT_NAMESPACE "URLoading"

namespace
{
	FText LoadingTitle(const FString& MapName)
	{
		if (MapName.Contains(TEXT("FreeRoam")))   return LOCTEXT("FreeRoam", "FREE ROAM");
		if (MapName.Contains(TEXT("TestCircuit"))) return LOCTEXT("Circuit", "VELOCITY PARK CIRCUIT");
		if (MapName.Contains(TEXT("MainMenu")))    return LOCTEXT("Menu", "ULTIMATE RACING");
		return LOCTEXT("Loading", "LOADING");
	}

	FText LoadingTip(const FString& MapName)
	{
		static const FText Tips[] =
		{
			LOCTEXT("Tip1", "Hold the handbrake (Space / LB) mid-corner to start a drift; counter-steer to hold it."),
			LOCTEXT("Tip2", "Simulation handling removes the grip assists. Switch with G or in Settings > Driving."),
			LOCTEXT("Tip3", "Coins hidden in free roam stay collected and pay 250 coins each."),
			LOCTEXT("Tip4", "Podium finishes and new lap records pay bonus coins."),
			LOCTEXT("Tip5", "Press C to cycle through chase, cockpit, hood, bumper and cinematic cameras."),
			LOCTEXT("Tip6", "Gears shift automatically: focus on your braking points and racing line."),
			LOCTEXT("Tip7", "Hold Shift / E / RB for nitro. Drifting and big air refill the tank."),
			LOCTEXT("Tip8", "In the air: W / S to flip, A / D to spin, hold Space and steer to barrel roll. Land on your wheels for a bonus."),
			LOCTEXT("Tip9", "The free roam Stunt Park, just outside the city under the yellow STUNT PARK arch, has kickers, a mega gap jump, quarter pipes and a hump road. Tricks pay coins."),
		};
		return Tips[FMath::Abs(static_cast<int32>(GetTypeHash(MapName) + FPlatformTime::Cycles())) % UE_ARRAY_COUNT(Tips)];
	}
}

void UURLoadingScreenSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (!IsRunningDedicatedServer() && !IsRunningCommandlet())
	{
		PreLoadHandle = FCoreUObjectDelegates::PreLoadMap.AddUObject(this, &UURLoadingScreenSubsystem::HandlePreLoadMap);
	}
}

void UURLoadingScreenSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PreLoadMap.Remove(PreLoadHandle);
	Super::Deinitialize();
}

void UURLoadingScreenSubsystem::HandlePreLoadMap(const FString& MapName)
{
	// the movie player is unavailable in the editor (PIE) and with -nullrhi; skip quietly there
	if (GIsEditor || !IsMoviePlayerEnabled() || !GetMoviePlayer()->IsInitialized())
	{
		return;
	}

	TSharedRef<SWidget> Widget =
		SNew(SBorder)
		.BorderImage(URUI::Solid())
		.BorderBackgroundColor(FLinearColor(0.008f, 0.009f, 0.012f, 1.0f))
		.Padding(FMargin(90, 0, 90, 80))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().FillHeight(1.0f)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock).Text(LoadingTitle(MapName)).Font(URUI::Title(56)).ColorAndOpacity(URUI::TextColor())
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 30)
			[
				SNew(SBox).WidthOverride(240.0f).HeightOverride(5.0f).HAlign(HAlign_Left)
				[
					SNew(SBorder).BorderImage(URUI::Solid()).BorderBackgroundColor(URUI::Accent())
				]
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(LoadingTip(MapName)).Font(URUI::Font(20)).ColorAndOpacity(URUI::MutedText()).AutoWrapText(true)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(40, 0, 0, 0)
				[
					SNew(SThrobber)
				]
			]
		];

	FLoadingScreenAttributes Attributes;
	Attributes.bAutoCompleteWhenLoadingCompletes = true;
	Attributes.MinimumLoadingScreenDisplayTime = 0.6f;
	Attributes.WidgetLoadingScreen = Widget;
	GetMoviePlayer()->SetupLoadingScreen(Attributes);
}

#undef LOCTEXT_NAMESPACE
