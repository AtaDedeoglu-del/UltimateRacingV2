// Ultimate Racing V2 - persistent player driving/camera settings.

#include "Core/URSettingsSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "UltimateRacingV2.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
#include "UObject/UObjectGlobals.h"

void UURSettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// automated runs must not pick up or overwrite the player's real preferences
	if (FParse::Param(FCommandLine::Get(), TEXT("URAutoTest")))
	{
		bPersist = false;
		return;
	}

	if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		if (const UURSettingsSaveGame* Loaded = Cast<UURSettingsSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)))
		{
			Driving = Loaded->Driving;
			Driving.SteeringSensitivity = FMath::Clamp(Driving.SteeringSensitivity, 0.5f, 1.5f);
			Driving.CameraFOV = FMath::Clamp(Driving.CameraFOV, 60.0f, 120.0f);
			if (Loaded->Version >= 2)
			{
				Audio = Loaded->Audio;
			}
			UE_LOG(LogUltimateRacingV2, Log, TEXT("Loaded settings from slot '%s'"), SlotName);
		}
	}

	// the audio device's volume is per world session; re-apply after every map load
	FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UURSettingsSubsystem::HandlePostLoadMap);
}

void UURSettingsSubsystem::HandlePostLoadMap(UWorld* World)
{
	ApplyAudio();
}

void UURSettingsSubsystem::SetAudio(const FURAudioSettings& NewSettings)
{
	Audio = NewSettings;
	Audio.MasterVolume = FMath::Clamp(Audio.MasterVolume, 0.0f, 1.0f);
	Audio.EngineVolume = FMath::Clamp(Audio.EngineVolume, 0.0f, 1.0f);
	Audio.EffectsVolume = FMath::Clamp(Audio.EffectsVolume, 0.0f, 1.0f);
	Audio.InterfaceVolume = FMath::Clamp(Audio.InterfaceVolume, 0.0f, 1.0f);
	Audio.AmbienceVolume = FMath::Clamp(Audio.AmbienceVolume, 0.0f, 1.0f);
	ApplyAudio();
	OnAudioSettingsChanged.Broadcast(Audio);
	Save();
}

void UURSettingsSubsystem::ApplyAudio() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	const UWorld* World = GameInstance ? GameInstance->GetWorld() : nullptr;
	if (World)
	{
		if (FAudioDeviceHandle Device = World->GetAudioDevice())
		{
			Device->SetTransientPrimaryVolume(Audio.MasterVolume);
		}
	}
}

EURGraphicsPreset UURSettingsSubsystem::GetGraphicsPreset()
{
	const UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Settings)
	{
		return EURGraphicsPreset::Custom;
	}
	const int32 Level = Settings->GetOverallScalabilityLevel();	// -1 when the groups differ
	return Level >= 0 && Level <= 4 ? static_cast<EURGraphicsPreset>(Level) : EURGraphicsPreset::Custom;
}

void UURSettingsSubsystem::SetGraphicsPreset(EURGraphicsPreset Preset)
{
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	if (!Settings || Preset == EURGraphicsPreset::Custom)
	{
		return;
	}
	Settings->SetOverallScalabilityLevel(static_cast<int32>(Preset));
	Settings->ApplyNonResolutionSettings();
	Settings->SaveSettings();
	UE_LOG(LogUltimateRacingV2, Log, TEXT("Graphics preset: %s"), *GetGraphicsPresetName(Preset).ToString());
}

FText UURSettingsSubsystem::GetGraphicsPresetName(EURGraphicsPreset Preset)
{
	switch (Preset)
	{
	case EURGraphicsPreset::Low:       return NSLOCTEXT("URSettings", "Low", "Low");
	case EURGraphicsPreset::Medium:    return NSLOCTEXT("URSettings", "Medium", "Medium");
	case EURGraphicsPreset::High:      return NSLOCTEXT("URSettings", "High", "High");
	case EURGraphicsPreset::Ultra:     return NSLOCTEXT("URSettings", "Ultra", "Ultra");
	case EURGraphicsPreset::Cinematic: return NSLOCTEXT("URSettings", "Cinematic", "Cinematic");
	default:                           return NSLOCTEXT("URSettings", "Custom", "Custom");
	}
}

void UURSettingsSubsystem::SetDriving(const FURDrivingSettings& NewSettings)
{
	Driving = NewSettings;
	Driving.SteeringSensitivity = FMath::Clamp(Driving.SteeringSensitivity, 0.5f, 1.5f);
	Driving.CameraFOV = FMath::Clamp(Driving.CameraFOV, 60.0f, 120.0f);

	OnDrivingSettingsChanged.Broadcast(Driving);
	Save();
}

UURSettingsSubsystem* UURSettingsSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}

	const UWorld* World = WorldContext->GetWorld();
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UURSettingsSubsystem>() : nullptr;
}

void UURSettingsSubsystem::Save() const
{
	if (!bPersist)
	{
		return;
	}

	UURSettingsSaveGame* SaveObject = Cast<UURSettingsSaveGame>(UGameplayStatics::CreateSaveGameObject(UURSettingsSaveGame::StaticClass()));
	SaveObject->Driving = Driving;
	SaveObject->Audio = Audio;

	if (!UGameplayStatics::SaveGameToSlot(SaveObject, SlotName, 0))
	{
		UE_LOG(LogUltimateRacingV2, Warning, TEXT("Failed to save driving settings to slot '%s'"), SlotName);
	}
}
