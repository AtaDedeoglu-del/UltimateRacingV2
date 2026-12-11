// Ultimate Racing V2 - per-car procedural sound source.

#include "Vehicles/URCarAudioComponent.h"

UURCarAudioComponent::UURCarAudioComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	NumChannels = 1;

	// heard clearly from the chase camera, fades out over ~90 m for other cars
	bOverrideAttenuation = true;
	AttenuationOverrides.bAttenuate = true;
	AttenuationOverrides.bSpatialize = true;
	AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	AttenuationOverrides.AttenuationShapeExtents = FVector(900.0f, 0.0f, 0.0f);
	AttenuationOverrides.FalloffDistance = 9000.0f;
	AttenuationOverrides.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
}

void UURCarAudioComponent::SetParams(const FURCarSoundParams& InParams)
{
	FScopeLock Lock(&ParamsLock);
	Params = InParams;
}

bool UURCarAudioComponent::Init(int32& SampleRate)
{
	NumChannels = 1;
	Synth.Init(static_cast<float>(SampleRate), static_cast<uint32>(GetUniqueID()) * 2654435761u + 1u);
	return true;
}

int32 UURCarAudioComponent::OnGenerateAudio(float* OutAudio, int32 NumSamples)
{
	FURCarSoundParams Copy;
	{
		FScopeLock Lock(&ParamsLock);
		Copy = Params;
	}
	Synth.Render(OutAudio, NumSamples, Copy);
	return NumSamples;
}
