// Ultimate Racing V2 - automation tests for race rules, the vehicle catalog and settings.
// Run: UnrealEditor-Cmd <uproject> -ExecCmds="Automation RunTests UltimateRacing;Quit" -nullrhi -unattended

#include "Misc/AutomationTest.h"
#include "Race/URRaceTypes.h"
#include "Vehicles/URVehicleCatalog.h"
#include "Core/URTypes.h"
#include "Core/UREconomy.h"
#include "Core/URUpgrades.h"
#include "Core/URChampionshipSubsystem.h"
#include "Vehicles/UREngineSynth.h"
#include "Core/URCareer.h"
#include "Race/URRaceTrack.h"
#include "Core/URStunts.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace URTests
{
	static FURCheckpoint MakeGate(const FVector& Location)
	{
		FURCheckpoint Gate;
		Gate.Location = Location;
		Gate.Forward = FVector(1, 0, 0);
		Gate.Right = FVector(0, 1, 0);
		Gate.HalfWidth = 1000.0f;
		return Gate;
	}

	static FURRacerState MakeRacer(int32 Passed, float DistanceToNext)
	{
		FURRacerState Racer;
		Racer.Lap = 1;
		Racer.CheckpointsPassed = Passed;
		Racer.DistanceToNext = DistanceToNext;
		return Racer;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURGateCrossingTest, "UltimateRacing.Race.GateCrossing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURGateCrossingTest::RunTest(const FString& Parameters)
{
	const FURCheckpoint Gate = URTests::MakeGate(FVector(1000, 0, 0));

	TestTrue(TEXT("forward crossing counts"), FURRaceRules::CrossedGate(FVector(900, 0, 0), FVector(1100, 0, 0), Gate));
	TestFalse(TEXT("backward crossing ignored"), FURRaceRules::CrossedGate(FVector(1100, 0, 0), FVector(900, 0, 0), Gate));
	TestFalse(TEXT("not reaching the gate"), FURRaceRules::CrossedGate(FVector(800, 0, 0), FVector(950, 0, 0), Gate));
	TestFalse(TEXT("outside gate width"), FURRaceRules::CrossedGate(FVector(900, 1500, 0), FVector(1100, 1500, 0), Gate));
	TestTrue(TEXT("inside gate width"), FURRaceRules::CrossedGate(FVector(900, 900, 0), FVector(1100, 900, 0), Gate));
	TestFalse(TEXT("teleport ignored"), FURRaceRules::CrossedGate(FVector(-9000, 0, 0), FVector(1100, 0, 0), Gate));
	TestFalse(TEXT("far below (bridge/tunnel) ignored"), FURRaceRules::CrossedGate(FVector(900, 0, -3000), FVector(1100, 0, -3000), Gate));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURLapCountingTest, "UltimateRacing.Race.LapCounting",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURLapCountingTest::RunTest(const FString& Parameters)
{
	const int32 NumGates = 4;
	const int32 TotalLaps = 2;
	const float RaceStart = 10.0f;

	FURRacerState Racer = URTests::MakeRacer(0, 0.0f);
	Racer.LapStartTime = RaceStart;

	// grid is behind the start line: first crossing only starts the sequence
	TestFalse(TEXT("start crossing is not a lap"), FURRaceRules::AdvanceCheckpoint(Racer, NumGates, TotalLaps, 11.0f, RaceStart));
	TestTrue(TEXT("crossed start"), Racer.bCrossedStart);
	TestEqual(TEXT("next gate 1"), Racer.NextCheckpoint, 1);

	// sectors 1..3 then the line
	TestFalse(TEXT("gate 1"), FURRaceRules::AdvanceCheckpoint(Racer, NumGates, TotalLaps, 30.0f, RaceStart));
	TestFalse(TEXT("gate 2"), FURRaceRules::AdvanceCheckpoint(Racer, NumGates, TotalLaps, 50.0f, RaceStart));
	TestFalse(TEXT("gate 3"), FURRaceRules::AdvanceCheckpoint(Racer, NumGates, TotalLaps, 70.0f, RaceStart));
	TestEqual(TEXT("next is finish line"), Racer.NextCheckpoint, 0);
	TestTrue(TEXT("lap 1 complete"), FURRaceRules::AdvanceCheckpoint(Racer, NumGates, TotalLaps, 85.0f, RaceStart));
	TestEqual(TEXT("now on lap 2"), Racer.Lap, 2);
	TestEqual(TEXT("lap 1 time"), Racer.LastLap, 75.0f);
	TestFalse(TEXT("not finished after lap 1"), Racer.bFinished);

	for (float T : { 100.0f, 115.0f, 130.0f })
	{
		FURRaceRules::AdvanceCheckpoint(Racer, NumGates, TotalLaps, T, RaceStart);
	}
	TestTrue(TEXT("lap 2 complete"), FURRaceRules::AdvanceCheckpoint(Racer, NumGates, TotalLaps, 155.0f, RaceStart));
	TestTrue(TEXT("finished"), Racer.bFinished);
	TestEqual(TEXT("finish time"), Racer.FinishTime, 145.0f);
	TestEqual(TEXT("best lap"), Racer.BestLap, 70.0f);
	TestEqual(TEXT("gates passed (start + 2 x 4)"), Racer.CheckpointsPassed, 9);

	TestFalse(TEXT("no progress after finish"), FURRaceRules::AdvanceCheckpoint(Racer, NumGates, TotalLaps, 160.0f, RaceStart));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURPositionsTest, "UltimateRacing.Race.Positions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURPositionsTest::RunTest(const FString& Parameters)
{
	TArray<FURRacerState> Racers;
	Racers.Add(URTests::MakeRacer(5, 3000.0f));	// 0: 5 gates, far from next
	Racers.Add(URTests::MakeRacer(5, 1000.0f));	// 1: 5 gates, closer -> ahead of 0
	Racers.Add(URTests::MakeRacer(7, 9000.0f));	// 2: most gates -> leader on track
	FURRacerState Finished = URTests::MakeRacer(9, 0.0f);
	Finished.bFinished = true;
	Finished.FinishTime = 200.0f;
	Racers.Add(Finished);						// 3: finished -> P1
	FURRacerState Dnf = URTests::MakeRacer(20, 0.0f);
	Dnf.bDNF = true;
	Racers.Add(Dnf);							// 4: DNF -> last regardless of progress

	FURRaceRules::AssignPositions(Racers);
	TestEqual(TEXT("finished car P1"), Racers[3].Position, 1);
	TestEqual(TEXT("most gates P2"), Racers[2].Position, 2);
	TestEqual(TEXT("closer to gate P3"), Racers[1].Position, 3);
	TestEqual(TEXT("further from gate P4"), Racers[0].Position, 4);
	TestEqual(TEXT("DNF last"), Racers[4].Position, 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURFormatTimeTest, "UltimateRacing.Race.FormatTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURFormatTimeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("zero"), FURRaceRules::FormatTime(0.0f), FString(TEXT("-:--.---")));
	TestEqual(TEXT("seconds"), FURRaceRules::FormatTime(5.25f), FString(TEXT("0:05.250")));
	TestEqual(TEXT("minutes"), FURRaceRules::FormatTime(83.004f), FString(TEXT("1:23.004")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURVehicleCatalogTest, "UltimateRacing.Vehicles.Catalog",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURVehicleCatalogTest::RunTest(const FString& Parameters)
{
	const UURVehicleCatalog* Catalog = UURVehicleCatalog::Get();
	if (!TestNotNull(TEXT("catalog"), Catalog))
	{
		return false;
	}

	TestTrue(TEXT("catalog has vehicles"), Catalog->Vehicles.Num() > 0);
	TestEqual(TEXT("every entry is valid"), Catalog->GetNumValidVehicles(), Catalog->Vehicles.Num());
	TestNotNull(TEXT("default player vehicle exists"), Catalog->FindSpec(Catalog->DefaultPlayerVehicle));
	TestNotNull(TEXT("unknown id falls back to default"), Catalog->FindSpecOrDefault(FName(TEXT("NoSuchCar"))));

	TSet<FName> Ids;
	for (const FURVehicleSpec& Spec : Catalog->Vehicles)
	{
		bool bDuplicate = false;
		Ids.Add(Spec.Id, &bDuplicate);
		TestFalse(FString::Printf(TEXT("unique id %s"), *Spec.Id.ToString()), bDuplicate);
		TestFalse(FString::Printf(TEXT("%s has a pawn class"), *Spec.Id.ToString()), Spec.PawnClass.IsNull());
		TestTrue(FString::Printf(TEXT("%s top speed sane"), *Spec.Id.ToString()), Spec.TopSpeedKmh > 100.0f && Spec.TopSpeedKmh < 500.0f);
		TestTrue(FString::Printf(TEXT("%s non-negative price"), *Spec.Id.ToString()), Spec.Price >= 0);

		// gear ratios must be strictly decreasing
		for (int32 Gear = 1; Gear < Spec.GearRatios.Num(); ++Gear)
		{
			TestTrue(FString::Printf(TEXT("%s gear %d < gear %d"), *Spec.Id.ToString(), Gear + 1, Gear), Spec.GearRatios[Gear] < Spec.GearRatios[Gear - 1]);
		}
	}
	TestEqual(TEXT("full roster of 100 cars"), Catalog->Vehicles.Num(), 100);
	// a full grid (11 rivals) can always be filled with models different from each other and from the player's
	for (const EURVehicleClass Class : { EURVehicleClass::Street, EURVehicleClass::Sports, EURVehicleClass::Super,
		EURVehicleClass::Hyper, EURVehicleClass::Drift, EURVehicleClass::OffRoad })
	{
		TestTrue(FString::Printf(TEXT("class %d has 12+ cars"), static_cast<int32>(Class)), Catalog->GetVehiclesOfClass(Class).Num() >= 12);
	}

	// random rival liveries: never black (black means factory paint), always legal
	FRandomStream Random(7);
	for (int32 Index = 0; Index < 200; ++Index)
	{
		FURVehicleCustomization Livery = FURUpgrades::MakeRandomLivery(Random);
		TestFalse(TEXT("livery paint is not black"), Livery.PaintColor.Equals(FLinearColor::Black, 0.0001f));
		const FURVehicleCustomization Before = Livery;
		FURUpgrades::Sanitize(Livery);
		TestTrue(TEXT("livery is within legal ranges"), Before == Livery);
		TestEqual(TEXT("livery changes no performance"), Livery.EngineLevel + Livery.TireLevel + Livery.BrakeLevel, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURDriftAndChampionshipTest, "UltimateRacing.Race.DriftAndChampionship",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURDriftAndChampionshipTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("no points when gripping"), FURRaceRules::DriftPointsPerSecond(5.0f, 120.0f), 0.0f);
	TestEqual(TEXT("no points when slow"), FURRaceRules::DriftPointsPerSecond(30.0f, 20.0f), 0.0f);
	TestEqual(TEXT("no points when spinning"), FURRaceRules::DriftPointsPerSecond(120.0f, 80.0f), 0.0f);
	TestTrue(TEXT("points while drifting"), FURRaceRules::DriftPointsPerSecond(-30.0f, 100.0f) > 0.0f);
	TestTrue(TEXT("faster drift scores more"), FURRaceRules::DriftPointsPerSecond(30.0f, 140.0f) > FURRaceRules::DriftPointsPerSecond(30.0f, 70.0f));
	TestEqual(TEXT("multiplier starts at 1"), FURRaceRules::DriftMultiplier(0.5f), 1.0f);
	TestEqual(TEXT("multiplier after 4 s"), FURRaceRules::DriftMultiplier(4.1f), 2.0f);
	TestEqual(TEXT("multiplier capped"), FURRaceRules::DriftMultiplier(100.0f), 5.0f);

	TestEqual(TEXT("win = 25 pts"), UURChampionshipSubsystem::PointsForPosition(1), 25);
	TestEqual(TEXT("10th = 1 pt"), UURChampionshipSubsystem::PointsForPosition(10), 1);
	TestEqual(TEXT("11th = 0"), UURChampionshipSubsystem::PointsForPosition(11), 0);
	TestEqual(TEXT("drift reward"), FUREconomy::ComputeDriftReward(50000), 2000);
	TestEqual(TEXT("champion bonus"), FUREconomy::GetChampionshipBonus(1), 25000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURUpgradesTest, "UltimateRacing.Vehicles.Upgrades",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURUpgradesTest::RunTest(const FString& Parameters)
{
	FURVehicleSpec Base;
	Base.Id = TEXT("Test");
	Base.Price = 100000;
	Base.MaxTorqueNm = 500.0f;
	Base.TopSpeedKmh = 300.0f;
	Base.BrakeTorque = 4000.0f;
	Base.MassKg = 1500.0f;
	Base.FrontGrip = 3.0f;
	Base.RearGrip = 3.0f;
	Base.ShiftTime = 0.2f;

	FURVehicleCustomization Stock;
	const FURVehicleSpec Same = FURUpgrades::ApplyToSpec(Base, Stock);
	TestEqual(TEXT("stock = unchanged torque"), Same.MaxTorqueNm, 500.0f);

	FURVehicleCustomization Full;
	for (int32 i = 0; i < FURUpgrades::NumTypes; ++i)
	{
		FURUpgrades::SetLevel(Full, static_cast<EURUpgradeType>(i), 3);
	}
	const FURVehicleSpec Up = FURUpgrades::ApplyToSpec(Base, Full);
	TestEqual(TEXT("engine +24%"), Up.MaxTorqueNm, 620.0f, 0.01f);
	TestEqual(TEXT("brakes +45%"), Up.BrakeTorque, 5800.0f, 0.01f);
	TestTrue(TEXT("lighter"), Up.MassKg < Base.MassKg);
	TestTrue(TEXT("more grip"), Up.FrontGrip > Base.FrontGrip);
	TestTrue(TEXT("faster shifts"), Up.ShiftTime < Base.ShiftTime && Up.ShiftTime >= 0.05f);
	TestTrue(TEXT("PI rises with upgrades"), FURUpgrades::GetPerformanceIndex(Up) > FURUpgrades::GetPerformanceIndex(Same));

	TestEqual(TEXT("level 1 engine cost"), FURUpgrades::GetUpgradeCost(Base, EURUpgradeType::Engine, 1), 7000);
	TestEqual(TEXT("no level 4"), FURUpgrades::GetUpgradeCost(Base, EURUpgradeType::Engine, 4), 0);

	FURVehicleCustomization Bad;
	Bad.EngineLevel = 99;
	Bad.RimStyle = -4;
	FURUpgrades::Sanitize(Bad);
	TestEqual(TEXT("sanitize clamps level"), Bad.EngineLevel, 3);
	TestEqual(TEXT("sanitize clamps rims"), Bad.RimStyle, 0);

	// join-URL round trip
	FURVehicleCustomization Custom;
	Custom.EngineLevel = 2;
	Custom.TireLevel = 3;
	Custom.PaintFinish = 1;
	Custom.RimStyle = 4;
	Custom.PaintColor = FLinearColor(1.0f, 0.0f, 0.2f);
	FURVehicleCustomization Parsed;
	TestTrue(TEXT("option string parses"), FURUpgrades::FromOptionString(FURUpgrades::ToOptionString(Custom), Parsed));
	TestEqual(TEXT("round trip engine"), Parsed.EngineLevel, 2);
	TestEqual(TEXT("round trip tyres"), Parsed.TireLevel, 3);
	TestEqual(TEXT("round trip rims"), Parsed.RimStyle, 4);
	TestTrue(TEXT("round trip paint"), Parsed.PaintColor.Equals(Custom.PaintColor, 0.01f));
	TestFalse(TEXT("garbage rejected"), FURUpgrades::FromOptionString(TEXT("9?x=1"), Parsed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUREconomyRewardTest, "UltimateRacing.Economy.RaceReward",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FUREconomyRewardTest::RunTest(const FString& Parameters)
{
	FURRaceRewardInput In;
	In.Position = 1; In.NumRacers = 6; In.Laps = 3; In.Difficulty = 1;
	FURRaceRewardBreakdown R = FUREconomy::ComputeRaceReward(In);
	TestEqual(TEXT("normal base"), R.Base, 1200);
	TestEqual(TEXT("win bonus"), R.PositionBonus, 1800);
	TestEqual(TEXT("win total"), R.Total(), 3000);

	In.Position = 4;
	TestEqual(TEXT("4th has no podium bonus"), FUREconomy::ComputeRaceReward(In).PositionBonus, 0);

	In.Position = 1; In.NumRacers = 1;
	R = FUREconomy::ComputeRaceReward(In);
	TestEqual(TEXT("solo pays half"), R.Base, 600);
	TestEqual(TEXT("solo has no podium bonus"), R.PositionBonus, 0);

	In.NumRacers = 6; In.Difficulty = 3; In.bNewLapRecord = true;
	R = FUREconomy::ComputeRaceReward(In);
	TestEqual(TEXT("expert base"), R.Base, 1920);
	TestEqual(TEXT("record bonus"), R.RecordBonus, FUREconomy::LapRecordBonus);

	In.bFinished = false;
	TestEqual(TEXT("DNF pays nothing"), FUREconomy::ComputeRaceReward(In).Total(), 0);

	In.bFinished = true; In.Difficulty = 99; In.Laps = 1000;
	TestEqual(TEXT("inputs are clamped"), FUREconomy::ComputeRaceReward(In).Base, FMath::RoundToInt(400.f * 20 * 1.6f));

	TestEqual(TEXT("milestone 1"), FUREconomy::GetWinMilestoneBonus(1), 2500);
	TestEqual(TEXT("not a milestone"), FUREconomy::GetWinMilestoneBonus(2), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURPointToPointTest, "UltimateRacing.Race.SprintAndDrag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURPointToPointTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("sprint is point to point"), FURRaceRules::IsPointToPoint(EURRaceMode::Sprint));
	TestTrue(TEXT("drag is point to point"), FURRaceRules::IsPointToPoint(EURRaceMode::Drag));
	TestFalse(TEXT("circuit has laps"), FURRaceRules::IsPointToPoint(EURRaceMode::Circuit));

	const float RaceStart = 5.0f;
	FURRacerState Racer;
	Racer.RemainingDistance = 1234.0f;
	TestFalse(TEXT("gate 1 of 3"), FURRaceRules::AdvancePointToPoint(Racer, 3, 10.0f, RaceStart));
	TestFalse(TEXT("gate 2 of 3"), FURRaceRules::AdvancePointToPoint(Racer, 3, 15.0f, RaceStart));
	TestEqual(TEXT("two gates counted"), Racer.CheckpointsPassed, 2);
	TestTrue(TEXT("finish gate"), FURRaceRules::AdvancePointToPoint(Racer, 3, 17.5f, RaceStart));
	TestTrue(TEXT("finished"), Racer.bFinished);
	TestEqual(TEXT("time from the green light"), Racer.FinishTime, 12.5f);
	TestEqual(TEXT("run time is the record time"), Racer.BestLap, 12.5f);
	TestEqual(TEXT("nothing left to go"), Racer.RemainingDistance, 0.0f);
	TestFalse(TEXT("no further gates after the finish"), FURRaceRules::AdvancePointToPoint(Racer, 3, 20.0f, RaceStart));
	TestEqual(TEXT("finish time unchanged"), Racer.FinishTime, 12.5f);

	// a single-gate drag run finishes on the first crossing
	FURRacerState Drag;
	TestTrue(TEXT("one gate drag"), FURRaceRules::AdvancePointToPoint(Drag, 1, 16.0f, RaceStart));

	// a racer with more gates passed is ahead even if the other is closer to its next gate
	FURRacerState A = URTests::MakeRacer(2, 9000.0f);
	FURRacerState B = URTests::MakeRacer(1, 100.0f);
	TestTrue(TEXT("more gates is ahead"), FURRaceRules::IsAhead(A, B));

	// drag pays far less than a lap race and doubles for a win
	const FURRaceRewardBreakdown Win = FUREconomy::ComputeDragReward(1, 2, 1);
	TestEqual(TEXT("drag base"), Win.Base, 120);
	TestEqual(TEXT("drag win bonus"), Win.PositionBonus, 120);
	TestEqual(TEXT("drag loss has no bonus"), FUREconomy::ComputeDragReward(2, 2, 1).PositionBonus, 0);
	TestEqual(TEXT("solo drag pays half"), FUREconomy::ComputeDragReward(1, 1, 1).Total(), 60);
	TestEqual(TEXT("drag mode index matches the enum"), FUREconomy::DragModeIndex, static_cast<int32>(EURRaceMode::Drag));
	TestEqual(TEXT("drift mode index matches the enum"), FUREconomy::DriftModeIndex, static_cast<int32>(EURRaceMode::Drift));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUREngineSynthTest, "UltimateRacing.Audio.EngineSynth",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FUREngineSynthTest::RunTest(const FString& Parameters)
{
	const int32 Rate = 48000;
	auto Render = [Rate](float Rpm, float Throttle, float Slip, TArray<float>& Out)
	{
		FUREngineSynth Synth;
		Synth.Init(static_cast<float>(Rate), 7u);
		FURCarSoundParams Params;
		Params.Rpm = Rpm;
		Params.MaxRpm = 7500.0f;
		Params.Throttle = Throttle;
		Params.Slip = Slip;
		Params.Cylinders = 6;
		Out.SetNumZeroed(Rate);	// one second
		Synth.Render(Out.GetData(), Rate / 2, Params);	// settle the smoothing
		Synth.Render(Out.GetData(), Rate, Params);
	};
	auto Rms = [](const TArray<float>& S) { double Sum = 0.0; for (float V : S) { Sum += V * V; } return static_cast<float>(FMath::Sqrt(Sum / FMath::Max(1, S.Num()))); };
	// normalised autocorrelation at a lag (periodicity at the expected firing frequency)
	auto Correlation = [](const TArray<float>& S, int32 Lag)
	{
		double Num = 0.0, A = 0.0, B = 0.0;
		for (int32 i = 0; i + Lag < S.Num(); ++i) { Num += S[i] * S[i + Lag]; A += S[i] * S[i]; B += S[i + Lag] * S[i + Lag]; }
		return static_cast<float>(Num / FMath::Max(FMath::Sqrt(A * B), 1e-9));
	};

	TArray<float> Idle, Low, High, Squeal;
	Render(900.0f, 0.0f, 0.0f, Idle);
	Render(2000.0f, 1.0f, 0.0f, Low);
	Render(6000.0f, 1.0f, 0.0f, High);
	Render(3000.0f, 0.3f, 1.0f, Squeal);

	bool bFinite = true;
	float Peak = 0.0f;
	for (const TArray<float>* S : { &Idle, &Low, &High, &Squeal })
	{
		for (float V : *S) { bFinite &= FMath::IsFinite(V); Peak = FMath::Max(Peak, FMath::Abs(V)); }
	}
	TestTrue(TEXT("all samples finite"), bFinite);
	TestTrue(TEXT("never clips"), Peak <= 1.0f);
	TestTrue(TEXT("idle is audible"), Rms(Idle) > 0.02f);
	TestTrue(TEXT("full throttle is louder than idle"), Rms(High) > Rms(Idle) * 1.3f);

	AddInfo(FString::Printf(TEXT("rms idle %.3f low %.3f high %.3f squeal %.3f peak %.3f; corr low@100Hz %.2f @33Hz %.2f; high@300Hz %.2f @100Hz %.2f"),
		Rms(Idle), Rms(Low), Rms(High), Rms(Squeal), Peak, Correlation(Low, Rate / 100), Correlation(Low, Rate * 3 / 100),
		Correlation(High, Rate / 300), Correlation(High, Rate / 100)));
	// 6 cylinders = 3 firings per revolution: 2000 rpm -> 100 Hz, 6000 rpm -> 300 Hz
	TestTrue(TEXT("2000 rpm repeats every firing (100 Hz)"), Correlation(Low, Rate / 100) > 0.5f);
	TestTrue(TEXT("6000 rpm repeats every firing (300 Hz)"), Correlation(High, Rate / 300) > 0.5f);
	TestTrue(TEXT("6000 rpm is not periodic at 100 Hz + half"), Correlation(High, Rate / 100 + Rate / 600) < Correlation(High, Rate / 300));

	TestEqual(TEXT("V12 by name"), FUREngineSynth::GuessCylinders(TEXT("Aurex V12"), 3, 8500.0f), 12);
	TestEqual(TEXT("street car 4 cylinders"), FUREngineSynth::GuessCylinders(TEXT("Marlow Hatch"), 0, 6500.0f), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURSpeedTrapCheckpointTest, "UltimateRacing.Race.SpeedTrapAndCheckpoint",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURSpeedTrapCheckpointTest::RunTest(const FString& Parameters)
{
	// speed trap: the higher camera total wins even when the other car crossed the line first
	TArray<FURRacerState> Racers;
	Racers.SetNum(3);
	Racers[0].bFinished = true; Racers[0].FinishTime = 100.0f; Racers[0].SpeedTrapTotal = 2400.0f;
	Racers[1].bFinished = true; Racers[1].FinishTime = 104.0f; Racers[1].SpeedTrapTotal = 2600.0f;
	Racers[2].bDNF = true; Racers[2].SpeedTrapTotal = 3000.0f;
	FURRaceRules::AssignSpeedTrapPositions(Racers);
	TestEqual(TEXT("highest camera total is P1"), Racers[1].Position, 1);
	TestEqual(TEXT("first across the line but slower cameras is P2"), Racers[0].Position, 2);
	TestEqual(TEXT("DNF is last whatever the total"), Racers[2].Position, 3);

	// checkpoint rush: 200 m between gates at 100 km/h (medium) = 7.2 s; harder clocks give less time
	// 200 m at 82 % of 110 km/h (25.06 m/s) = 7.98 s
	const float MediumBonus = 200.0f / (110.0f * 0.82f / 3.6f);
	TestTrue(TEXT("medium bonus ~8 s"), FMath::IsNearlyEqual(FURRaceRules::CheckpointBonusSeconds(20000.0f, 1, 110.0f), MediumBonus, 0.01f));
	TestTrue(TEXT("expert gives less time than easy"), FURRaceRules::CheckpointBonusSeconds(20000.0f, 3) < FURRaceRules::CheckpointBonusSeconds(20000.0f, 0));
	TestTrue(TEXT("fast track gives less time per metre"), FURRaceRules::CheckpointBonusSeconds(20000.0f, 1, FURRaceRules::CheckpointPaceKmh(1)) < FURRaceRules::CheckpointBonusSeconds(20000.0f, 1, FURRaceRules::CheckpointPaceKmh(0)));
	TestTrue(TEXT("start clock covers two gates plus the launch"), FMath::IsNearlyEqual(FURRaceRules::CheckpointStartSeconds(20000.0f, 1, 110.0f), MediumBonus * 2.0f + 6.0f, 0.01f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURCareerTest, "UltimateRacing.Career.EventsAndStars",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURCareerTest::RunTest(const FString& Parameters)
{
	const UURVehicleCatalog* Catalog = UURVehicleCatalog::Get();
	TSet<FName> Ids;
	auto CheckEvent = [&](const FURCareerEvent& Event)
	{
		TestFalse(FString::Printf(TEXT("%s id unique"), *Event.Id.ToString()), Ids.Contains(Event.Id));
		Ids.Add(Event.Id);
		const FURVehicleSpec* Car = Catalog->FindSpec(Event.LoanerCar);
		TestNotNull(FString::Printf(TEXT("%s loaner car %s exists"), *Event.Id.ToString(), *Event.LoanerCar.ToString()), Car);
		if (Car)
		{
			TestEqual(FString::Printf(TEXT("%s loaner is the event class"), *Event.Id.ToString()), static_cast<int32>(Car->VehicleClass), static_cast<int32>(Event.CarClass));
		}
		TestTrue(FString::Printf(TEXT("%s track valid"), *Event.Id.ToString()), Event.Track >= 0 && Event.Track < AURRaceTrack::GetNumPresetLayouts());
		TestTrue(FString::Printf(TEXT("%s reward positive"), *Event.Id.ToString()), Event.Reward > 0);
		TestNotNull(FString::Printf(TEXT("%s can be found"), *Event.Id.ToString()), FURCareer::FindEvent(Event.Id));
	};
	int32 PreviousUnlock = -1;
	for (const FURCareerChapter& Chapter : FURCareer::GetChapters())
	{
		TestEqual(FString::Printf(TEXT("%s has 5 events"), *Chapter.Name), Chapter.Events.Num(), 5);
		TestTrue(FString::Printf(TEXT("%s unlocks after the previous chapter"), *Chapter.Name), Chapter.StarsToUnlock > PreviousUnlock);
		PreviousUnlock = Chapter.StarsToUnlock;
		for (const FURCareerEvent& Event : Chapter.Events)
		{
			CheckEvent(Event);
		}
	}
	for (const FURCareerEvent& Mission : FURCareer::GetMissions())
	{
		CheckEvent(Mission);
		TestTrue(FString::Printf(TEXT("%s uses a set car"), *Mission.Id.ToString()), Mission.bFixedCar);
	}
	TestEqual(TEXT("25 career events"), FURCareer::GetMaxCareerStars(), 75);
	TestEqual(TEXT("10 missions"), FURCareer::GetMaxMissionStars(), 30);
	TestTrue(TEXT("last chapter needs fewer stars than the chapters before it can give"), FURCareer::GetChapters().Last().StarsToUnlock <= 3 * 5 * (FURCareer::GetChapters().Num() - 1));

	// position goal: 3rd = 1 star, 2nd = 2, win = 3, DNF = 0
	const FURCareerEvent* Race = FURCareer::FindEvent(TEXT("C1_E1"));
	FURCareerOutcome Outcome;
	Outcome.bFinished = true;
	Outcome.Position = 3;
	TestEqual(TEXT("P3 one star"), FURCareer::ComputeStars(*Race, Outcome), 1);
	Outcome.Position = 1;
	TestEqual(TEXT("win three stars"), FURCareer::ComputeStars(*Race, Outcome), 3);
	Outcome.Position = 4;
	TestEqual(TEXT("P4 no star"), FURCareer::ComputeStars(*Race, Outcome), 0);
	Outcome.Position = 1;
	Outcome.bFinished = false;
	TestEqual(TEXT("DNF no star"), FURCareer::ComputeStars(*Race, Outcome), 0);

	// lower-is-better time goal and higher-is-better score goal
	const FURCareerEvent* HotLap = FURCareer::FindEvent(TEXT("M_HotLap0"));
	Outcome = FURCareerOutcome();
	Outcome.bFinished = true;
	Outcome.BestLap = HotLap->Silver - 0.01f;
	TestEqual(TEXT("lap just under silver = 2 stars"), FURCareer::ComputeStars(*HotLap, Outcome), 2);
	Outcome.BestLap = 0.0f;
	TestEqual(TEXT("no lap time = 0 stars"), FURCareer::ComputeStars(*HotLap, Outcome), 0);
	const FURCareerEvent* Drift = FURCareer::FindEvent(TEXT("M_Drift"));
	Outcome = FURCareerOutcome();
	Outcome.bFinished = true;
	Outcome.DriftScore = static_cast<int32>(Drift->Gold);
	TestEqual(TEXT("drift gold = 3 stars"), FURCareer::ComputeStars(*Drift, Outcome), 3);

	// rewards: only the improvement is paid
	TestEqual(TEXT("0 -> 3 pays the full reward"), FURCareer::RewardForImprovement(*Race, 0, 3), Race->Reward);
	TestEqual(TEXT("1 -> 3 pays the rest"), FURCareer::RewardForImprovement(*Race, 1, 3), Race->Reward - FURCareer::RewardForStars(*Race, 1));
	TestEqual(TEXT("no improvement pays nothing"), FURCareer::RewardForImprovement(*Race, 2, 2), 0);
	TestTrue(TEXT("options carry the career id"), FURCareer::MakeOptions(*Race).Contains(TEXT("URCareer=C1_E1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FURStuntsTest, "UltimateRacing.Stunts.Scoring",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FURStuntsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("320 deg counts as a full turn"), FURStunts::CountTurns(320.0f), 1);
	TestEqual(TEXT("300 deg is not a turn"), FURStunts::CountTurns(300.0f), 0);
	TestEqual(TEXT("negative angles count"), FURStunts::CountTurns(-705.0f), 2);

	FURTrickResult Air;
	Air.AirTime = 2.0f;
	Air.DistanceCm = 5000.0f;
	Air.HeightCm = 300.0f;
	Air.bCleanLanding = true;
	FURStunts::Evaluate(Air);
	// (2*150 + 50*4 + 3*10) * 1.25 = 662.5 -> 660
	TestEqual(TEXT("plain air score"), Air.Score, 660);
	TestEqual(TEXT("plain air text"), FURStunts::Describe(Air), FString(TEXT("HUGE AIR  -  CLEAN LANDING")));

	FURTrickResult Combo = Air;
	Combo.FlipDegrees = 710.0f;
	Combo.SpinDegrees = 360.0f;
	FURStunts::Evaluate(Combo);
	// (530 + 2000 + 500) * 1.5 * 1.25 = 5681.25 -> 5680
	TestEqual(TEXT("combo score"), Combo.Score, 5680);
	TestEqual(TEXT("combo text"), FURStunts::Describe(Combo), FString(TEXT("DOUBLE FLIP + 360 SPIN  -  CLEAN LANDING")));
	TestTrue(TEXT("tricks fill more nitro than plain air"), FURStunts::BoostReward(Combo) > FURStunts::BoostReward(Air));

	FURTrickResult Crash = Combo;
	Crash.bCrashed = true;
	Crash.bCleanLanding = false;
	FURStunts::Evaluate(Crash);
	TestEqual(TEXT("crash scores nothing"), Crash.Score, 0);
	TestEqual(TEXT("crash pays no nitro"), FURStunts::BoostReward(Crash), 0.0f);
	TestEqual(TEXT("crash text"), FURStunts::Describe(Crash), FString(TEXT("CRASH LANDING")));

	FURTrickResult Hop;
	Hop.AirTime = 0.3f;
	Hop.FlipDegrees = 400.0f;
	FURStunts::Evaluate(Hop);
	TestEqual(TEXT("short hops do not count"), Hop.Score, 0);
	return true;
}
#endif // WITH_DEV_AUTOMATION_TESTS
