// Ultimate Racing V2 - sky, sun and atmosphere for race and free-roam maps.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "URSkyEnvironment.generated.h"

class UDirectionalLightComponent;
class USkyAtmosphereComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UVolumetricCloudComponent;
class UPostProcessComponent;

/**
 *  Self-contained physically based outdoor lighting: sun (directional light), sky atmosphere,
 *  real-time captured sky light, volumetric clouds, height fog and a global post-process.
 *  TimeOfDay positions the sun and moon; HoursPerSecond / SetDayLengthMinutes animates a full day/night cycle.
 */
UCLASS()
class AURSkyEnvironment : public AActor
{
	GENERATED_BODY()

public:

	AURSkyEnvironment();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Hours, 0-24 */
	UFUNCTION(BlueprintCallable, Category = "Environment")
	void SetTimeOfDay(float Hours);

	UFUNCTION(BlueprintPure, Category = "Environment")
	float GetTimeOfDay() const { return TimeOfDay; }

	/** True if the world already has its own sun / atmosphere (then this actor is not needed) */
	static bool WorldHasSky(const UObject* WorldContext);

	/** Real minutes for a full 24 h day; 0 stops the clock */
	void SetDayLengthMinutes(float Minutes);

	bool IsNight() const;

protected:

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UDirectionalLightComponent> Moon;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkyAtmosphereComponent> Atmosphere;

	/** Lux at full daylight / full moonlight */
	UPROPERTY(EditAnywhere, Category = "Environment")
	float SunIntensity = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Environment")
	float MoonIntensity = 0.6f;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USkyLightComponent> SkyLight;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UVolumetricCloudComponent> Clouds;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPostProcessComponent> PostProcess;

	/** Local solar time in hours */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment", meta = (ClampMin = "0", ClampMax = "24"))
	float TimeOfDay = 15.5f;

	/** Compass direction the sun travels towards (deg) */
	UPROPERTY(EditAnywhere, Category = "Environment")
	float SunAzimuthOffset = 35.0f;

	/** In-game hours that pass per real second (0 = static) */
	UPROPERTY(EditAnywhere, Category = "Environment")
	float HoursPerSecond = 0.0f;

private:

	void UpdateSun();
};
