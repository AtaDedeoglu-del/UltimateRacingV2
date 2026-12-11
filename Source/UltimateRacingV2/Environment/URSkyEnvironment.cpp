// Ultimate Racing V2 - sky, sun and atmosphere for race and free-roam maps.

#include "Environment/URSkyEnvironment.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/DirectionalLight.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

AURSkyEnvironment::AURSkyEnvironment()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.25f;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(10.0f);
	Sun->SetAtmosphereSunLight(true);
	Sun->SetLightSourceAngle(0.53f);
	Sun->bUseTemperature = true;
	Sun->Temperature = 5900.0f;
	Sun->SetDynamicShadowCascades(4);
	Sun->ForwardShadingPriority = 1;	// the sun wins forward shading / volumetric fog over the moon

	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Root);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetIntensity(0.0f);
	Moon->SetAtmosphereSunLight(true);
	Moon->SetAtmosphereSunLightIndex(1);
	Moon->bUseTemperature = true;
	Moon->Temperature = 9500.0f;
	Moon->SetLightSourceAngle(0.6f);
	Moon->SetDynamicShadowCascades(2);
	Moon->ForwardShadingPriority = 0;

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky Light"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.0f);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Height Fog"));
	Fog->SetupAttachment(Root);
	// light haze for depth only: thick fog washed every colour out
	Fog->SetFogDensity(0.0025f);
	Fog->SetFogHeightFalloff(0.25f);
	Fog->SetFogInscatteringColor(FLinearColor(0.22f, 0.38f, 0.65f));
	Fog->SetStartDistance(4000.0f);

	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(Root);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CloudMaterial(TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
	if (CloudMaterial.Succeeded())
	{
		Clouds->SetMaterial(CloudMaterial.Object);
	}

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post Process"));
	PostProcess->SetupAttachment(Root);
	PostProcess->bUnbound = true;
	PostProcess->Settings.bOverride_MotionBlurAmount = true;
	PostProcess->Settings.MotionBlurAmount = 0.2f;
	PostProcess->Settings.bOverride_BloomIntensity = true;
	PostProcess->Settings.BloomIntensity = 0.6f;
	PostProcess->Settings.bOverride_VignetteIntensity = true;
	PostProcess->Settings.VignetteIntensity = 0.35f;

	// vivid grade: the default auto exposure over-brightened the bright sky / pale buildings and bleached everything
	FPostProcessSettings& PP = PostProcess->Settings;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = -0.85f;
	PP.bOverride_AutoExposureSpeedUp = true;
	PP.AutoExposureSpeedUp = 2.0f;
	PP.bOverride_AutoExposureSpeedDown = true;
	PP.AutoExposureSpeedDown = 1.5f;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(1.0f, 1.0f, 1.0f, 1.15f);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(1.0f, 1.0f, 1.0f, 1.1f);
	PP.bOverride_ColorSaturationShadows = true;
	PP.ColorSaturationShadows = FVector4(1.0f, 1.0f, 1.0f, 1.1f);
	PP.bOverride_ColorGainHighlights = true;
	PP.ColorGainHighlights = FVector4(1.02f, 1.0f, 0.96f, 1.0f);	// slightly warm sunlight
	PP.bOverride_ColorOffsetShadows = true;
	PP.ColorOffsetShadows = FVector4(-0.004f, -0.002f, 0.006f, 0.0f);	// cool blue shadows
	PP.bOverride_FilmToe = true;
	PP.FilmToe = 0.6f;
	PP.bOverride_FilmShoulder = true;
	PP.FilmShoulder = 0.28f;
	PP.bOverride_AmbientOcclusionIntensity = true;
	PP.AmbientOcclusionIntensity = 0.65f;
	PP.bOverride_AmbientOcclusionRadius = true;
	PP.AmbientOcclusionRadius = 120.0f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 0.0f;
}

bool AURSkyEnvironment::WorldHasSky(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}
	for (TActorIterator<AURSkyEnvironment> It(World); It; ++It)
	{
		return true;
	}
	for (TActorIterator<ADirectionalLight> It(World); It; ++It)
	{
		return true;
	}
	return false;
}

void AURSkyEnvironment::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	UpdateSun();
}

void AURSkyEnvironment::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HoursPerSecond > 0.0f)
	{
		SetTimeOfDay(FMath::Fmod(TimeOfDay + HoursPerSecond * DeltaSeconds, 24.0f));
	}
}

void AURSkyEnvironment::SetTimeOfDay(float Hours)
{
	TimeOfDay = FMath::Fmod(FMath::Max(Hours, 0.0f), 24.0f);
	UpdateSun();
}

void AURSkyEnvironment::SetDayLengthMinutes(float Minutes)
{
	HoursPerSecond = Minutes > 0.0f ? 24.0f / (Minutes * 60.0f) : 0.0f;
}

void AURSkyEnvironment::UpdateSun()
{
	// simple solar arc: sunrise 6:00, noon 12:00 (62 deg elevation), sunset 18:00, below the horizon at night
	const float DayFraction = (TimeOfDay - 6.0f) / 12.0f;
	const float Elevation = FMath::Sin(DayFraction * PI) * 62.0f;
	const float Azimuth = SunAzimuthOffset + DayFraction * 180.0f;

	// light points down when elevation is positive; it fades out just below the horizon (twilight comes from the atmosphere)
	Sun->SetWorldRotation(FRotator(-Elevation, Azimuth, 0.0f));
	const float SunAlpha = FMath::SmoothStep(-3.0f, 4.0f, Elevation);
	Sun->SetIntensity(SunIntensity * SunAlpha);
	Sun->SetVisibility(SunAlpha > 0.0f);

	// moon: opposite side of the sky, cool and dim, only at night
	if (Moon)
	{
		const float MoonAlpha = FMath::SmoothStep(2.0f, -6.0f, Elevation);
		const float MoonElevation = FMath::Clamp(-Elevation * 0.8f, 15.0f, 55.0f);
		Moon->SetWorldRotation(FRotator(-MoonElevation, Azimuth + 180.0f, 0.0f));
		Moon->SetIntensity(MoonIntensity * MoonAlpha);
		Moon->SetVisibility(MoonAlpha > 0.0f);
	}
}

bool AURSkyEnvironment::IsNight() const
{
	return TimeOfDay < 6.25f || TimeOfDay > 18.25f;
}
