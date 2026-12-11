// Ultimate Racing V2 - main menu game mode and player controller.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "URFrontEnd.generated.h"

class SURMainMenu;

/** Menu level: showroom backdrop, no pawn, menu UI */
UCLASS()
class AURFrontEndGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:

	AURFrontEndGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
};

UCLASS()
class AURFrontEndPlayerController : public APlayerController
{
	GENERATED_BODY()

public:

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** -URMenuTest: walks through every menu screen and logs the result (automation) */
	void RunMenuSelfTest();

private:

	TSharedPtr<SURMainMenu> Menu;
	FTimerHandle ViewTimer;
};
