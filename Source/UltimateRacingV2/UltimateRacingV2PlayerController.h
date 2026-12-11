// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/URProfileSubsystem.h"
#include "UltimateRacingV2PlayerController.generated.h"

class UInputMappingContext;
class UInputAction;
class AUltimateRacingV2Pawn;
class UUltimateRacingV2UI;

/**
 *  Vehicle Player Controller class
 *  Handles input mapping and user interface
 */
UCLASS(abstract, Config="Game")
class AUltimateRacingV2PlayerController : public APlayerController
{
	GENERATED_BODY()

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** If true, the optional steering wheel input mapping context will be registered */
	UPROPERTY(EditAnywhere, Category = "Input|Steering Wheel Controls")
	bool bUseSteeringWheelControls = false;

	/** Optional Input Mapping Context to be used for steering wheel input.
	 *  This is added alongside the default Input Mapping Context and does not block other forms of input.
	 */
	UPROPERTY(EditAnywhere, Category = "Input|Steering Wheel Controls", meta = (EditCondition = "bUseSteeringWheelControls"))
	UInputMappingContext* SteeringWheelInputMappingContext;

	/** Type of vehicle to automatically respawn when it's destroyed */
	UPROPERTY(EditAnywhere, Category="Vehicle|Respawn")
	TSubclassOf<AUltimateRacingV2Pawn> VehiclePawnClass;

	/** Pointer to the controlled vehicle pawn */
	TObjectPtr<AUltimateRacingV2Pawn> VehiclePawn;

	/** Type of the UI to spawn */
	UPROPERTY(EditAnywhere, Category="Vehicle|UI")
	TSubclassOf<UUltimateRacingV2UI> VehicleUIClass;

	/** Pointer to the UI widget */
	UPROPERTY()
	TObjectPtr<UUltimateRacingV2UI> VehicleUI;

	/** Ultimate Racing: the Canvas HUD (AURHUD) replaces the template speed/gear widget unless this is set */
	UPROPERTY(EditAnywhere, Config, Category = "Vehicle|UI")
	bool bUseLegacyTemplateUI = false;

	/** Ultimate Racing: extra driving actions, created at runtime (no assets needed) */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> RacingMappingContext;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UInputAction>> RacingActions;

protected:

	/** Gameplay initialization */
	virtual void BeginPlay() override;

	/** Input setup */
	virtual void SetupInputComponent() override;

public:

	AUltimateRacingV2PlayerController();

	/** Update vehicle UI on tick */
	virtual void Tick(float Delta) override;

protected:

	/** Pawn setup */
	virtual void OnPossess(APawn* InPawn) override;

	/** Handles pawn destruction and respawning */
	UFUNCTION()
	void OnPawnDestroyed(AActor* DestroyedPawn);

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

	/** Creates the Ultimate Racing input actions / mapping context and binds them */
	void SetupRacingInput();

	UInputAction* MakeRacingAction(FName Name, std::initializer_list<FKey> Keys);

	// Ultimate Racing input handlers
	void OnCycleCamera();
	void OnBoostPressed();
	void OnBoostReleased();
	void OnShiftUp();
	void OnShiftDown();
	void OnToggleTransmission();
	void OnToggleABS();
	void OnToggleTractionControl();
	void OnToggleDrivingModel();
	void OnFOVUp();
	void OnFOVDown();
	void OnRestartRace();
	void OnToggleHelp();

	AUltimateRacingV2Pawn* GetVehicle() const;

	UFUNCTION(Server, Reliable)
	void ServerRequestRestart();

	void OnTogglePause();

	UFUNCTION(Server, Reliable)
	void ServerResetVehicle();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:

	/** Opens / closes the pause menu (pauses the world when offline) */
	void SetPauseMenuOpen(bool bOpen);
	bool IsPauseMenuOpen() const { return bPauseMenuOpen; }
	void RequestRaceRestartFromMenu();
	void ResetVehicleFromMenu();

	/** On-screen touch buttons (shown after the first touch, e.g. an iPad playing through Pixel Streaming) */
	enum class ETouchButton : uint8 { Left, Right, Gas, Brake, Drift, Nitro, Pause, Count };
	bool IsTouchMode() const { return bTouchMode; }
	bool IsTouchButtonDown(ETouchButton Button) const { return (TouchButtonsDown & (1u << static_cast<uint8>(Button))) != 0; }
	/** Button rectangle in viewport pixels (Min, Max) */
	static FBox2D GetTouchButtonRect(ETouchButton Button, const FVector2D& ViewportSize);
	static const TCHAR* GetTouchButtonLabel(ETouchButton Button);

	/** Server -> owning client: this player's race result; the client pays the reward into its local profile */
	UFUNCTION(Client, Reliable)
	void ClientReceiveRaceResult(const FURRaceResultReport& Report);

	/** Reward of the most recent race (results screen) */
	bool HasRaceReward() const { return bHasRaceReward; }
	const FURRaceRewardSummary& GetLastRaceReward() const { return LastRaceReward; }
	/** Career / mission result of the last race (valid when HasCareerResult) */
	bool HasCareerResult() const { return bHasCareerResult; }
	const FURCareerRunResult& GetLastCareerResult() const { return LastCareerResult; }

private:

	FURRaceRewardSummary LastRaceReward;
	bool bHasRaceReward = false;
	FURCareerRunResult LastCareerResult;
	bool bHasCareerResult = false;

	TSharedPtr<class SURPauseMenu> PauseMenu;
	bool bPauseMenuOpen = false;

	void UpdateTouchControls();
	/** On by default on tablets / phones; on PC it switches on with the first touch */
	bool bTouchMode = PLATFORM_IOS || PLATFORM_ANDROID;
	uint32 TouchButtonsDown = 0;
	float StartYaw = 0.0f;		// -URTouchTest
	float StartBoost = 0.0f;
	float SteerSeen = 0.0f;
};
