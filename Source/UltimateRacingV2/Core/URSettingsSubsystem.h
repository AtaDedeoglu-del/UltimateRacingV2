// Ultimate Racing V2 - persistent player driving/camera settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "Core/URTypes.h"
#include "Engine/World.h"
#include "URSettingsSubsystem.generated.h"

/** Volume levels 0..1 */
USTRUCT(BlueprintType)
struct FURAudioSettings
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Audio") float MasterVolume = 1.0f;
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Audio") float EngineVolume = 1.0f;
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Audio") float EffectsVolume = 1.0f;
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Audio") float InterfaceVolume = 1.0f;
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Audio") float AmbienceVolume = 1.0f;
};

/** Graphics quality presets shown in the settings menu */
UENUM(BlueprintType)
enum class EURGraphicsPreset : uint8
{
	Low, Medium, High, Ultra, Cinematic, Custom
};

/** Save game holding the player's driving, camera and audio preferences */
UCLASS()
class UURSettingsSaveGame : public USaveGame
{
	GENERATED_BODY()

public:

	UPROPERTY(SaveGame)
	int32 Version = 2;

	UPROPERTY(SaveGame)
	FURDrivingSettings Driving;

	UPROPERTY(SaveGame)
	FURAudioSettings Audio;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnURAudioSettingsChanged, const FURAudioSettings&);

DECLARE_MULTICAST_DELEGATE_OneParam(FOnURDrivingSettingsChanged, const FURDrivingSettings&);

/**
 *  Owns the player's driving/camera options for the whole session and saves them to disk
 *  whenever they change, so they survive restarts.
 */
UCLASS()
class UURSettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	static constexpr const TCHAR* SlotName = TEXT("URDrivingSettings");

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	const FURDrivingSettings& GetDriving() const { return Driving; }

	/** Replaces the settings, broadcasts and saves */
	void SetDriving(const FURDrivingSettings& NewSettings);

	/** Fired after any change */
	FOnURDrivingSettingsChanged OnDrivingSettingsChanged;

	/** Convenience accessor; returns nullptr outside a game instance */
	static UURSettingsSubsystem* Get(const UObject* WorldContext);

	/** Disables disk writes (automated tests) */
	void SetPersistenceEnabled(bool bEnabled) { bPersist = bEnabled; }

	// ---- audio ----
	const FURAudioSettings& GetAudio() const { return Audio; }
	void SetAudio(const FURAudioSettings& NewSettings);
	/** Pushes the master volume to the audio device (also called after map loads) */
	void ApplyAudio() const;
	FOnURAudioSettingsChanged OnAudioSettingsChanged;

	// ---- graphics (stored by UGameUserSettings in GameUserSettings.ini) ----
	static EURGraphicsPreset GetGraphicsPreset();
	/** Low..Cinematic map to scalability levels 0..4 */
	static void SetGraphicsPreset(EURGraphicsPreset Preset);
	static FText GetGraphicsPresetName(EURGraphicsPreset Preset);

private:

	void Save() const;
	void HandlePostLoadMap(UWorld* World);

	FURDrivingSettings Driving;
	FURAudioSettings Audio;

	bool bPersist = true;
};
