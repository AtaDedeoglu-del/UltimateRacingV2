// Ultimate Racing V2 - measured frame-time recorder used by the automated tests (-URAutoTest).
// Samples real wall-clock frame time and GPU time each frame and logs a "URPerf:" summary line.

#pragma once

#include "CoreMinimal.h"
#include "RHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "Misc/App.h"

struct FURPerfRecorder
{
	TArray<float> FrameMs;
	TArray<float> GPUMs;

	void Reset()
	{
		FrameMs.Reset();
		GPUMs.Reset();
	}

	void Sample()
	{
		// real (wall clock) frame time, not dilated game time
		const double Ms = FApp::GetDeltaTime() * 1000.0;
		if (Ms > 0.0)
		{
			FrameMs.Add(static_cast<float>(Ms));
		}
		const uint32 GPUCycles = RHIGetGPUFrameCycles(0);
		if (GPUCycles > 0)
		{
			GPUMs.Add(static_cast<float>(FPlatformTime::ToMilliseconds(GPUCycles)));
		}
	}

	/** Builds the summary; skips the first 300 frames (streaming / PSO warm-up) when there are enough frames */
	FString Summarize(const TCHAR* Label) const
	{
		TArray<float> Frames = FrameMs;
		if (Frames.Num() > 600)
		{
			Frames.RemoveAt(0, 300);
		}
		if (Frames.Num() == 0)
		{
			return FString::Printf(TEXT("URPerf[%s]: no samples"), Label);
		}

		double Total = 0.0;
		int32 Hitches = 0;
		for (float Ms : Frames)
		{
			Total += Ms;
			Hitches += Ms > 50.0f ? 1 : 0;
		}
		TArray<float> Sorted = Frames;
		Sorted.Sort();
		const auto Percentile = [&Sorted](float P) { return Sorted[FMath::Clamp(FMath::FloorToInt(P * (Sorted.Num() - 1)), 0, Sorted.Num() - 1)]; };

		// 1% low = average FPS of the slowest 1% of frames
		const int32 SlowCount = FMath::Max(1, Sorted.Num() / 100);
		double SlowTotal = 0.0;
		for (int32 i = Sorted.Num() - SlowCount; i < Sorted.Num(); ++i)
		{
			SlowTotal += Sorted[i];
		}

		double GPUTotal = 0.0;
		for (float Ms : GPUMs)
		{
			GPUTotal += Ms;
		}

		FIntPoint Resolution(0, 0);
		if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
		{
			Resolution = GEngine->GameViewport->Viewport->GetSizeXY();
		}

		return FString::Printf(TEXT("URPerf[%s]: %dx%d, %d frames, avg %.1f fps (%.2f ms), median %.2f ms, p99 %.2f ms, 1%% low %.1f fps, worst %.1f ms, hitches>50ms %d, avg GPU %.2f ms"),
			Label, Resolution.X, Resolution.Y, Frames.Num(), 1000.0 / (Total / Frames.Num()), Total / Frames.Num(), Percentile(0.5f), Percentile(0.99f),
			1000.0 / (SlowTotal / SlowCount), Sorted.Last(), Hitches, GPUMs.Num() > 0 ? GPUTotal / GPUMs.Num() : 0.0);
	}
};
