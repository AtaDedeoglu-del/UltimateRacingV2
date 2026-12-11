// Ultimate Racing V2 - procedural car audio (engine, turbo, tyre squeal, wind).

#include "Vehicles/UREngineSynth.h"

void FUREngineSynth::Init(float InSampleRate, uint32 Seed)
{
	SampleRate = FMath::Max(8000.0f, InSampleRate);
	NoiseState = Seed ? Seed : 1u;
	bInitialisedParams = false;
}

float FUREngineSynth::Noise()
{
	// xorshift32, uniform in [-1, 1]
	NoiseState ^= NoiseState << 13;
	NoiseState ^= NoiseState >> 17;
	NoiseState ^= NoiseState << 5;
	return static_cast<float>(NoiseState) * (2.0f / 4294967295.0f) - 1.0f;
}

float FUREngineSynth::FStateVariableFilter::Process(float In, float Frequency, float Damping, float InSampleRate)
{
	const float F = 2.0f * FMath::Sin(PI * FMath::Min(Frequency, InSampleRate * 0.2f) / InSampleRate);
	Low += F * Band;
	const float High = In - Low - Damping * Band;
	Band += F * High;
	return Band;
}

int32 FUREngineSynth::GuessCylinders(const FString& NameAndId, uint8 VehicleClass, float MaxRpm)
{
	if (NameAndId.Contains(TEXT("V12")) || NameAndId.Contains(TEXT("Omega")))
	{
		return 12;
	}
	if (NameAndId.Contains(TEXT("V10")))
	{
		return 10;
	}
	if (NameAndId.Contains(TEXT("V8")))
	{
		return 8;
	}
	switch (VehicleClass)
	{
	case 0:  return 4;							// street
	case 1:  return 6;							// sports
	case 2:  return 8;							// super
	case 3:  return MaxRpm >= 9000.0f ? 12 : 10;	// hyper
	case 4:  return 6;							// drift
	case 5:  return 8;							// off-road
	default: return 6;
	}
}

void FUREngineSynth::Render(float* Out, int32 NumSamples, const FURCarSoundParams& Target)
{
	if (!Out || NumSamples <= 0)
	{
		return;
	}

	const float Dt = 1.0f / SampleRate;
	const float MaxRpm = FMath::Max(Target.MaxRpm, Target.IdleRpm + 500.0f);
	const float TargetRpm = FMath::Clamp(Target.Rpm, Target.IdleRpm * 0.8f, MaxRpm * 1.02f);
	const float PulsesPerRev = FMath::Max(1, Target.Cylinders) * 0.5f;

	if (!bInitialisedParams)
	{
		Rpm = TargetRpm;
		Throttle = Target.Throttle;
		Slip = Target.Slip;
		Speed = Target.SpeedKmh;
		PreviousThrottle = Throttle;
		bInitialisedParams = true;
	}

	// per-sample smoothing coefficients (time constants: rpm 40 ms, throttle 30 ms, slip 60 ms)
	const float RpmK = 1.0f - FMath::Exp(-Dt / 0.04f);
	const float ThrottleK = 1.0f - FMath::Exp(-Dt / 0.03f);
	const float SlipK = 1.0f - FMath::Exp(-Dt / 0.06f);
	const float DcK = 1.0f - 2.0f * PI * 20.0f / SampleRate;

	// lifting off sharply at high rpm on a turbo car: blow-off valve
	if (Target.bTurbo && PreviousThrottle > 0.6f && Target.Throttle < 0.2f && Rpm > MaxRpm * 0.5f)
	{
		BlowOffEnvelope = 1.0f;
	}
	PreviousThrottle = Target.Throttle;

	for (int32 Index = 0; Index < NumSamples; ++Index)
	{
		Rpm += (TargetRpm - Rpm) * RpmK;
		Throttle += (Target.Throttle - Throttle) * ThrottleK;
		Slip += (Target.Slip - Slip) * SlipK;
		Speed += (Target.SpeedKmh - Speed) * SlipK;

		const float RpmFraction = FMath::Clamp((Rpm - Target.IdleRpm) / (MaxRpm - Target.IdleRpm), 0.0f, 1.0f);
		const double CrankHz = Rpm / 60.0;
		CrankPhase += CrankHz * Dt;
		CrankPhase -= FMath::FloorToDouble(CrankPhase);

		// ---- engine ----
		// each firing is a sharp pulse that decays before the next one; the firing rate is the engine's pitch
		const double FiringPosition = CrankPhase * PulsesPerRev;
		const float FiringPhase = static_cast<float>(FMath::Frac(FiringPosition));
		// cylinders are never identical: a fixed per-cylinder strength gives the crank-rate "burble" without
		// drowning the firing tone (which a separate crank-rate oscillator did)
		const int32 Cylinder = FMath::FloorToInt(FiringPosition);
		const float CylinderGain = 1.0f + (0.22f - 0.12f * RpmFraction) * FMath::Sin(Cylinder * 2.399f + 0.7f);
		const float Pulse = (FMath::Pow(1.0f - FiringPhase, 5.0f) * 2.0f - 0.33f) * CylinderGain;
		const float Combustion = Noise() * FMath::Pow(1.0f - FiringPhase, 3.0f) * (0.08f + 0.22f * Throttle);

		float Engine = Pulse * 0.7f + Combustion;
		const float Drive = 1.0f + 1.6f * Throttle;
		Engine = FMath::Tanh(Engine * Drive) / FMath::Tanh(Drive);

		// brighter with load and revs (two cascaded one-pole low-passes)
		const float FiringHz = static_cast<float>(CrankHz) * PulsesPerRev;
		const float Cutoff = FMath::Clamp(FiringHz * 2.5f + 500.0f + 3500.0f * Throttle, 200.0f, SampleRate * 0.4f);
		const float LpK = 1.0f - FMath::Exp(-2.0f * PI * Cutoff * Dt);
		LowPass1 += (Engine - LowPass1) * LpK;
		LowPass2 += (LowPass1 - LowPass2) * LpK;

		float EngineLevel = (0.32f + 0.5f * Throttle) * (0.75f + 0.25f * RpmFraction);
		// rev limiter: the ignition cuts in and out
		if (Rpm > MaxRpm * 0.985f)
		{
			LimiterPhase += 22.0f * Dt;
			LimiterPhase -= FMath::FloorToFloat(LimiterPhase);
			EngineLevel *= LimiterPhase < 0.5f ? 1.0f : 0.25f;
		}
		float Sample = LowPass2 * EngineLevel * Target.EngineGain;

		// ---- turbo ----
		if (Target.bTurbo)
		{
			const float Boost = Throttle * RpmFraction;
			TurboPhase += (1800.0 + 4200.0 * RpmFraction) * Dt;
			TurboPhase -= FMath::FloorToDouble(TurboPhase);
			Sample += FMath::Sin(static_cast<float>(TurboPhase) * 2.0f * PI) * 0.035f * Boost * Target.EngineGain;
			if (BlowOffEnvelope > 0.001f)
			{
				Sample += BlowOff.Process(Noise(), 3200.0f, 0.6f, SampleRate) * 0.35f * BlowOffEnvelope * Target.EffectsGain;
				BlowOffEnvelope *= 1.0f - Dt / 0.12f;
			}
		}

		// ---- tyres and wind ----
		if (Slip > 0.01f)
		{
			SquealWobble += Dt * 7.0f;
			const float SquealHz = 950.0f + 180.0f * FMath::Sin(SquealWobble * 2.0f * PI) + 300.0f * Slip;
			Sample += Squeal.Process(Noise(), SquealHz, 0.08f, SampleRate) * 0.22f * Slip * Target.EffectsGain;
		}
		const float WindLevel = FMath::Square(FMath::Clamp(Speed / 260.0f, 0.0f, 1.2f)) * 0.18f;
		WindLowPass += (Noise() - WindLowPass) * (1.0f - FMath::Exp(-2.0f * PI * 500.0f * Dt));
		Sample += WindLowPass * WindLevel * Target.EffectsGain;

		// remove DC from the asymmetric pulses, soft-clip the mix
		const float Dc = Sample - DcBlockIn + DcK * DcBlockOut;
		DcBlockIn = Sample;
		DcBlockOut = Dc;
		// 0.55 leaves headroom: a race measured peaks of 0.95 at 0.8 with four cars in earshot
		Out[Index] = FMath::Tanh(Dc * 1.4f) * 0.55f;
	}
}
