// Ultimate Racing V2 - per-car procedural sound source.

#pragma once

#include "CoreMinimal.h"
#include "Components/SynthComponent.h"
#include "Vehicles/UREngineSynth.h"
#include "URCarAudioComponent.generated.h"

/**
 *  Plays FUREngineSynth for one car as a 3D sound. The pawn pushes engine rpm, throttle, slip and speed every
 *  frame with SetParams (game thread); the audio render thread reads a copy under a lock.
 */
UCLASS(ClassGroup = (UltimateRacing))
class UURCarAudioComponent : public USynthComponent
{
	GENERATED_BODY()

public:

	UURCarAudioComponent(const FObjectInitializer& ObjectInitializer);

	void SetParams(const FURCarSoundParams& InParams);

protected:

	virtual bool Init(int32& SampleRate) override;
	virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) override;

private:

	FURCarSoundParams Params;
	FCriticalSection ParamsLock;
	FUREngineSynth Synth;
};
