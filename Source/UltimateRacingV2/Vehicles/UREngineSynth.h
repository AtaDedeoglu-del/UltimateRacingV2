// Ultimate Racing V2 - procedural car audio (engine, turbo, tyre squeal, wind). Pure DSP, no assets, unit tested.

#pragma once

#include "CoreMinimal.h"

/** What the car is doing right now; written on the game thread, read by the audio renderer */
struct FURCarSoundParams
{
	float Rpm = 900.0f;
	float IdleRpm = 900.0f;
	float MaxRpm = 7000.0f;
	/** 0..1 */
	float Throttle = 0.0f;
	/** 0..1 tyre slip (drifting, wheelspin, locking) */
	float Slip = 0.0f;
	float SpeedKmh = 0.0f;
	/** Firing pulses per crank revolution = Cylinders / 2 */
	int32 Cylinders = 6;
	bool bTurbo = false;
	/** Settings volumes (0..1) */
	float EngineGain = 1.0f;
	float EffectsGain = 1.0f;
};

/**
 *  Renders a mono car sound from FURCarSoundParams:
 *  - engine: firing-pulse train at rpm/60 * cylinders/2 with a crank-rate rumble, combustion noise under load,
 *    throttle-dependent drive and brightness, rev-limiter cut
 *  - turbo whine rising with rpm under load, blow-off hiss when lifting at high rpm
 *  - tyre squeal (resonant band-passed noise) with slip, wind noise with speed
 *  Parameters are smoothed per sample so changes never click.
 */
class FUREngineSynth
{
public:

	void Init(float InSampleRate, uint32 Seed = 12345u);

	/** Writes NumSamples mono samples in [-1, 1] */
	void Render(float* Out, int32 NumSamples, const FURCarSoundParams& Target);

	float GetSampleRate() const { return SampleRate; }

	/** Cylinder count implied by a car's name and class (no per-car field in the catalog) */
	static int32 GuessCylinders(const FString& NameAndId, uint8 VehicleClass, float MaxRpm);

private:

	struct FStateVariableFilter
	{
		float Low = 0.0f;
		float Band = 0.0f;
		/** returns the band-pass output */
		float Process(float In, float Frequency, float Damping, float InSampleRate);
	};

	float Noise();

	float SampleRate = 48000.0f;
	uint32 NoiseState = 12345u;

	// smoothed parameters
	float Rpm = 900.0f;
	float Throttle = 0.0f;
	float Slip = 0.0f;
	float Speed = 0.0f;
	bool bInitialisedParams = false;

	// oscillators and filters
	double CrankPhase = 0.0;
	double TurboPhase = 0.0;
	float LowPass1 = 0.0f;
	float LowPass2 = 0.0f;
	float WindLowPass = 0.0f;
	float DcBlockIn = 0.0f;
	float DcBlockOut = 0.0f;
	FStateVariableFilter Squeal;
	FStateVariableFilter BlowOff;
	float LimiterPhase = 0.0f;
	float BlowOffEnvelope = 0.0f;
	float PreviousThrottle = 0.0f;
	float SquealWobble = 0.0f;
};
