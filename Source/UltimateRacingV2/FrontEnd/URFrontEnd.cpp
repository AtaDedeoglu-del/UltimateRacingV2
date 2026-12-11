// Ultimate Racing V2 - main menu game mode and player controller.

#include "FrontEnd/URFrontEnd.h"
#include "FrontEnd/URShowroom.h"
#include "Environment/URSkyEnvironment.h"
#include "UI/SURMainMenu.h"
#include "Core/URProfileSubsystem.h"
#include "Core/URUpgrades.h"
#include "Core/URGameFlow.h"
#include "UltimateRacingV2Pawn.h"
#include "Vehicles/URVehicleCatalog.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Camera/CameraActor.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "UltimateRacingV2.h"

AURFrontEndGameMode::AURFrontEndGameMode()
{
	PlayerControllerClass = AURFrontEndPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}

void AURFrontEndGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	UWorld* World = GetWorld();
	if (!AURShowroom::Find(this))
	{
		World->SpawnActor<AURShowroom>(AURShowroom::StaticClass(), FTransform::Identity);
	}
	if (!AURSkyEnvironment::WorldHasSky(this))
	{
		World->SpawnActor<AURSkyEnvironment>(AURSkyEnvironment::StaticClass(), FTransform::Identity);
	}
}

void AURFrontEndPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	// view through the showroom camera (spawned in the showroom's BeginPlay, so wait one tick)
	GetWorldTimerManager().SetTimer(ViewTimer, [this]()
	{
		if (AURShowroom* Showroom = AURShowroom::Find(this))
		{
			if (Showroom->GetCamera())
			{
				SetViewTarget(Showroom->GetCamera());
			}
		}
	}, 0.05f, false);

	if (GEngine && GEngine->GameViewport)
	{
		SAssignNew(Menu, SURMainMenu).PlayerController(this);
		GEngine->GameViewport->AddViewportWidgetContent(Menu.ToSharedRef(), 10);

		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(Menu);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(InputMode);
		SetShowMouseCursor(true);

		Menu->ShowScreen(SURMainMenu::EScreen::Main);
	}

	// test hook: -URMenuRace starts a race from the menu (exercises the menu -> race input hand-over)
	if (FParse::Param(FCommandLine::Get(), TEXT("URMenuRace")))
	{
		FTimerHandle RaceTimer;
		GetWorldTimerManager().SetTimer(RaceTimer, [this]()
		{
			FURGameFlow::StartRace(this, 1, 3, EURAIDifficulty::Medium);
		}, 2.0f, false);
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("URMenuTest")))
	{
		FTimerHandle TestTimer;
		GetWorldTimerManager().SetTimer(TestTimer, this, &AURFrontEndPlayerController::RunMenuSelfTest, 1.0f, false);
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("URShots")))
	{
		// visual check: screenshot a few menu screens (Saved/URShots) and quit
		struct FShot { float Time; SURMainMenu::EScreen Screen; const TCHAR* Name; };
		static const FShot Shots[] = {
			{ 3.0f, SURMainMenu::EScreen::Main, TEXT("menu_main") },
			{ 5.0f, SURMainMenu::EScreen::Garage, TEXT("menu_garage") },
			{ 7.0f, SURMainMenu::EScreen::Dealership, TEXT("menu_dealership") },
			{ 9.0f, SURMainMenu::EScreen::Customize, TEXT("menu_customize") },
			{ 11.0f, SURMainMenu::EScreen::Career, TEXT("menu_career") },
			{ 13.0f, SURMainMenu::EScreen::Missions, TEXT("menu_missions") },
		};
		for (const FShot& Shot : Shots)
		{
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, [this, Shot]()
			{
				if (Menu.IsValid())
				{
					if (Shot.Screen == SURMainMenu::EScreen::Customize)
					{
						// preview a paint (Sky Blue, metallic) with gold rims on the selected car
						const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this);
						Menu->OpenCustomize(Profile ? Profile->GetSelectedVehicle() : NAME_None);
						Menu->SetPendingAppearance(7, 1, 3, 3);
					}
					else
					{
						Menu->ShowScreen(Shot.Screen);
					}
				}
				FTimerHandle CaptureHandle;
				GetWorldTimerManager().SetTimer(CaptureHandle, [Shot]()
				{
					FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("URShots") / FString(Shot.Name) + TEXT(".png"), true, false);
				}, 1.0f, false);
			}, Shot.Time - 1.0f, false);
		}
		FTimerHandle QuitHandle;
		GetWorldTimerManager().SetTimer(QuitHandle, []() { FPlatformMisc::RequestExitWithStatus(false, 0); }, 15.0f, false);
	}
}

void AURFrontEndPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Menu.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(Menu.ToSharedRef());
	}
	Menu.Reset();
	Super::EndPlay(EndPlayReason);
}

void AURFrontEndPlayerController::RunMenuSelfTest()
{
	bool bOk = Menu.IsValid();
	UE_LOG(LogUltimateRacingV2, Display, TEXT("URMenuTest: menu widget %s"), bOk ? TEXT("created") : TEXT("MISSING"));

	if (Menu.IsValid())
	{
		for (int32 Screen = 0; Screen < static_cast<int32>(SURMainMenu::EScreen::Count); ++Screen)
		{
			Menu->ShowScreen(static_cast<SURMainMenu::EScreen>(Screen));
		}
		Menu->ShowScreen(SURMainMenu::EScreen::Main);
		UE_LOG(LogUltimateRacingV2, Display, TEXT("URMenuTest: visited %d screens"), static_cast<int32>(SURMainMenu::EScreen::Count));
	}

	// economy round trip through the real profile (in-memory under -URAutoTest)
	UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this);
	if (Profile)
	{
		const int32 Before = Profile->GetCoins();
		const UURVehicleCatalog* Catalog = UURVehicleCatalog::Get();
		const FURVehicleSpec* Cheapest = nullptr;
		for (const FURVehicleSpec& Spec : Catalog->Vehicles)
		{
			if (!Profile->OwnsVehicle(Spec.Id) && (!Cheapest || Spec.Price < Cheapest->Price))
			{
				Cheapest = &Spec;
			}
		}
		if (Cheapest)
		{
			const EURPurchaseResult Result = Profile->PurchaseVehicle(Cheapest->Id);
			const bool bBought = Result == EURPurchaseResult::Success;
			const bool bCharged = Profile->GetCoins() == Before - Cheapest->Price;
			const bool bSelected = Profile->SelectVehicle(Cheapest->Id);
			bOk &= (Cheapest->Price <= Before) ? (bBought && bCharged && bSelected) : (Result == EURPurchaseResult::NotEnoughCoins);
			UE_LOG(LogUltimateRacingV2, Display, TEXT("URMenuTest: purchase %s for %d -> %s, coins %d -> %d"), *Cheapest->Id.ToString(), Cheapest->Price,
				*StaticEnum<EURPurchaseResult>()->GetNameStringByValue(static_cast<int64>(Result)), Before, Profile->GetCoins());

			if (AURShowroom* Showroom = AURShowroom::Find(this))
			{
				Showroom->ShowVehicle(Cheapest->Id);
				bOk &= Showroom->GetShownVehicle() == Cheapest->Id;
			}
		}

		// customization: give coins, buy an engine upgrade, paint and rims for the starter car, check the car on the platform
		const FName Starter = UURVehicleCatalog::Get()->Vehicles.Num() > 0 ? UURVehicleCatalog::Get()->Vehicles[0].Id : NAME_None;
		const FURVehicleSpec* StarterSpec = UURVehicleCatalog::Get()->FindSpec(Starter);
		if (StarterSpec && Profile->OwnsVehicle(Starter))
		{
			Profile->AddCoins(20000, TEXT("menu test"));
			const int32 CoinsBefore = Profile->GetCoins();
			const int32 UpgradeCost = FURUpgrades::GetUpgradeCost(*StarterSpec, EURUpgradeType::Engine, 1);
			const EURPurchaseResult Up = Profile->PurchaseUpgrade(Starter, EURUpgradeType::Engine);
			const FLinearColor Blue = FURUpgrades::GetPaintPalette()[7].Color;
			const EURPurchaseResult Paint = Profile->PurchasePaint(Starter, Blue, 1);
			const EURPurchaseResult Rims = Profile->PurchaseRims(Starter, 3);
			const EURPurchaseResult Spoiler = Profile->PurchaseSpoiler(Starter, 2);
			const int32 Expected = CoinsBefore - UpgradeCost - FURUpgrades::PaintCost - FURUpgrades::RimCost - FURUpgrades::SpoilerCost;
			const bool bPaid = Up == EURPurchaseResult::Success && Paint == EURPurchaseResult::Success && Rims == EURPurchaseResult::Success
				&& Spoiler == EURPurchaseResult::Success && Profile->GetCoins() == Expected;
			int32 SpoilerParts = 0;

			bool bOnCar = false;
			float Torque = 0.0f;
			if (AURShowroom* Showroom = AURShowroom::Find(this))
			{
				Showroom->ShowVehicle(Starter);
				if (const AUltimateRacingV2Pawn* Car = Showroom->GetPreviewVehicle())
				{
					Torque = Car->GetVehicleSpec().MaxTorqueNm;
					SpoilerParts = Car->GetSpoilerPartCount();
					bOnCar = Car->GetCustomization().EngineLevel == 1 && Car->GetCustomization().PaintColor.Equals(Blue, 0.001f)
						&& Car->GetCustomization().SpoilerStyle == 2 && SpoilerParts > 0
						&& FMath::IsNearlyEqual(Torque, StarterSpec->MaxTorqueNm * 1.08f, 0.5f);
				}
			}
			bOk &= bPaid && bOnCar;
			UE_LOG(LogUltimateRacingV2, Display, TEXT("URMenuTest: customize %s -> upgrade %s (%d), paint %s, rims %s, spoiler %s (%d parts), coins %d -> %d (expected %d), car torque %.0f -> %.0f Nm, on car: %s"),
				*Starter.ToString(), *StaticEnum<EURPurchaseResult>()->GetNameStringByValue(static_cast<int64>(Up)), UpgradeCost,
				*StaticEnum<EURPurchaseResult>()->GetNameStringByValue(static_cast<int64>(Paint)), *StaticEnum<EURPurchaseResult>()->GetNameStringByValue(static_cast<int64>(Rims)),
				*StaticEnum<EURPurchaseResult>()->GetNameStringByValue(static_cast<int64>(Spoiler)), SpoilerParts,
				CoinsBefore, Profile->GetCoins(), Expected, StarterSpec->MaxTorqueNm, Torque, bOnCar ? TEXT("yes") : TEXT("no"));

			if (Menu.IsValid())
			{
				Menu->ShowScreen(SURMainMenu::EScreen::Garage);
				Menu->ShowScreen(SURMainMenu::EScreen::Main);
			}
		}
	}

	UE_LOG(LogUltimateRacingV2, Display, TEXT("URMenuTest: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"));
	GLog->Flush();
	FPlatformMisc::RequestExitWithStatus(false, bOk ? 0 : 1);
}
