// Ultimate Racing V2 - career (chapters of events) and missions (single-goal challenges).

#include "Core/URCareer.h"
#include "Core/URGameFlow.h"

namespace
{
	using G = EURCareerGoal;
	using M = EURRaceMode;
	using D = EURAIDifficulty;
	using C = EURVehicleClass;

	// tracks: 0 Velocity Park, 1 Harbour Loop, 2 Canyon Ridge
	FURCareerEvent Ev(const TCHAR* Id, const TCHAR* Name, const TCHAR* Brief, M Mode, int32 Track, int32 Laps, int32 Opponents, D Difficulty,
		C CarClass, const TCHAR* Loaner, G Goal, float Bronze, float Silver, float Gold, int32 Reward)
	{
		FURCareerEvent E;
		E.Id = FName(Id);
		E.Name = Name;
		E.Brief = Brief;
		E.Mode = Mode;
		E.Track = Track;
		E.Laps = Laps;
		E.Opponents = Opponents;
		E.Difficulty = Difficulty;
		E.CarClass = CarClass;
		E.LoanerCar = FName(Loaner);
		E.Goal = Goal;
		E.Bronze = Bronze;
		E.Silver = Silver;
		E.Gold = Gold;
		E.Reward = Reward;
		return E;
	}

	TArray<FURCareerChapter> BuildChapters()
	{
		TArray<FURCareerChapter> Chapters;

		{
			FURCareerChapter& Ch = Chapters.AddDefaulted_GetRef();
			Ch.Name = TEXT("1  STREET ROOKIE");
			Ch.Blurb = TEXT("Cheap street cars, friendly rivals. Learn every event type.");
			Ch.StarsToUnlock = 0;
			Ch.Events.Add(Ev(TEXT("C1_E1"), TEXT("First Laps"), TEXT("Two laps of Velocity Park against three easy rivals."),
				M::Circuit, 0, 2, 3, D::Easy, C::Street, TEXT("KestrelS1"), G::Position, 3, 2, 1, 1500));
			Ch.Events.Add(Ev(TEXT("C1_E2"), TEXT("Harbour Dash"), TEXT("Point to point: one run round the harbour to the finish gantry."),
				M::Sprint, 1, 1, 3, D::Easy, C::Street, TEXT("KestrelS1"), G::Position, 3, 2, 1, 1800));
			Ch.Events.Add(Ev(TEXT("C1_E3"), TEXT("Quarter Mile Debut"), TEXT("Your first drag race. Launch hard and save the nitro for the run to the line."),
				M::Drag, 0, 1, 1, D::Easy, C::Street, TEXT("KestrelS1"), G::RaceTime, 14.2f, 13.5f, 13.0f, 1800));
			Ch.Events.Add(Ev(TEXT("C1_E4"), TEXT("Camera Alley"), TEXT("Speed trap: every gate is a speed camera. Carry speed through all of them."),
				M::SpeedTrap, 0, 2, 3, D::Medium, C::Street, TEXT("KestrelS1"), G::Position, 3, 2, 1, 2200));
			Ch.Events.Add(Ev(TEXT("C1_E5"), TEXT("Rookie Knockout"), TEXT("Elimination on Canyon Ridge: last car out every lap."),
				M::Elimination, 2, 4, 4, D::Medium, C::Street, TEXT("KestrelS1"), G::Position, 3, 2, 1, 3000));
		}
		{
			FURCareerChapter& Ch = Chapters.AddDefaulted_GetRef();
			Ch.Name = TEXT("2  SPORTS SERIES");
			Ch.Blurb = TEXT("Sports cars, longer races, tougher fields.");
			Ch.StarsToUnlock = 8;
			Ch.Events.Add(Ev(TEXT("C2_E1"), TEXT("Harbour GT"), TEXT("Three laps of Harbour Loop in a full sports-car field."),
				M::Circuit, 1, 3, 5, D::Medium, C::Sports, TEXT("VantorGT"), G::Position, 3, 2, 1, 3500));
			Ch.Events.Add(Ev(TEXT("C2_E2"), TEXT("Canyon Clock"), TEXT("Checkpoint rush: beat the clock over two laps of Canyon Ridge."),
				M::Checkpoint, 2, 2, 0, D::Medium, C::Sports, TEXT("VantorGT"), G::TimeLeft, 0, 36, 56, 3500));
			Ch.Events.Add(Ev(TEXT("C2_E3"), TEXT("Sideways School"), TEXT("Drift a lap of Velocity Park. Angle and speed score, chains multiply."),
				M::Drift, 0, 1, 0, D::Medium, C::Sports, TEXT("VantorGT"), G::DriftScore, 3000, 8000, 15000, 3500));
			Ch.Events.Add(Ev(TEXT("C2_E4"), TEXT("Coastal Sprint"), TEXT("Sprint the harbour with five rivals."),
				M::Sprint, 1, 1, 5, D::Medium, C::Sports, TEXT("VantorGT"), G::Position, 3, 2, 1, 4000));
			Ch.Events.Add(Ev(TEXT("C2_E5"), TEXT("Sports Cup Final"), TEXT("Canyon Ridge, seven hard rivals, three laps."),
				M::Circuit, 2, 3, 7, D::Hard, C::Sports, TEXT("VantorGT"), G::Position, 3, 2, 1, 6000));
		}
		{
			FURCareerChapter& Ch = Chapters.AddDefaulted_GetRef();
			Ch.Name = TEXT("3  DRIFT KINGS");
			Ch.Blurb = TEXT("Drift-built cars. Score big, then race them wheel to wheel.");
			Ch.StarsToUnlock = 18;
			Ch.Events.Add(Ev(TEXT("C3_E1"), TEXT("Park Slide"), TEXT("Two laps of drifting at Velocity Park."),
				M::Drift, 0, 2, 0, D::Medium, C::Drift, TEXT("KitsuneD2"), G::DriftScore, 6000, 16000, 30000, 5000));
			Ch.Events.Add(Ev(TEXT("C3_E2"), TEXT("Harbour Smoke"), TEXT("One drift lap of Harbour Loop."),
				M::Drift, 1, 1, 0, D::Medium, C::Drift, TEXT("KitsuneD2"), G::DriftScore, 4000, 11000, 20000, 5000));
			Ch.Events.Add(Ev(TEXT("C3_E3"), TEXT("Canyon Touge"), TEXT("Drift the canyon switchbacks, two laps."),
				M::Drift, 2, 2, 0, D::Medium, C::Drift, TEXT("KitsuneD2"), G::DriftScore, 6000, 16000, 30000, 5500));
			Ch.Events.Add(Ev(TEXT("C3_E4"), TEXT("Drift Car Derby"), TEXT("A grip race in drift cars: tail-happy rivals, two laps."),
				M::Circuit, 2, 2, 5, D::Medium, C::Drift, TEXT("KitsuneD2"), G::Position, 3, 2, 1, 6000));
			Ch.Events.Add(Ev(TEXT("C3_E5"), TEXT("King of the Park"), TEXT("Elimination at Velocity Park against hard drift kings."),
				M::Elimination, 0, 5, 5, D::Hard, C::Drift, TEXT("KitsuneD2"), G::Position, 3, 2, 1, 8000));
		}
		{
			FURCareerChapter& Ch = Chapters.AddDefaulted_GetRef();
			Ch.Name = TEXT("4  SUPERCAR ELITE");
			Ch.Blurb = TEXT("300 km/h machines and hard AI.");
			Ch.StarsToUnlock = 28;
			Ch.Events.Add(Ev(TEXT("C4_E1"), TEXT("Harbour Cameras"), TEXT("Speed trap round Harbour Loop, three laps."),
				M::SpeedTrap, 1, 3, 5, D::Hard, C::Super, TEXT("AurexV10"), G::Position, 3, 2, 1, 9000));
			Ch.Events.Add(Ev(TEXT("C4_E2"), TEXT("Super 402"), TEXT("Quarter mile against three supercars."),
				M::Drag, 0, 1, 3, D::Hard, C::Super, TEXT("AurexV10"), G::Position, 3, 2, 1, 9000));
			Ch.Events.Add(Ev(TEXT("C4_E3"), TEXT("Harbour Rush"), TEXT("Checkpoint rush on Harbour Loop with a hard clock."),
				M::Checkpoint, 1, 2, 0, D::Hard, C::Super, TEXT("AurexV10"), G::TimeLeft, 0, 25, 40, 9000));
			Ch.Events.Add(Ev(TEXT("C4_E4"), TEXT("Canyon Run"), TEXT("Sprint through the canyon with seven supercars."),
				M::Sprint, 2, 1, 7, D::Hard, C::Super, TEXT("AurexV10"), G::Position, 3, 2, 1, 10000));
			Ch.Events.Add(Ev(TEXT("C4_E5"), TEXT("Elite Grand Prix"), TEXT("Four laps of Velocity Park, nine expert rivals."),
				M::Circuit, 0, 4, 9, D::Expert, C::Super, TEXT("AurexV10"), G::Position, 3, 2, 1, 15000));
		}
		{
			FURCareerChapter& Ch = Chapters.AddDefaulted_GetRef();
			Ch.Name = TEXT("5  HYPERCAR LEGENDS");
			Ch.Blurb = TEXT("The fastest cars in the game against expert AI. Win the Ultimate Race.");
			Ch.StarsToUnlock = 40;
			Ch.Events.Add(Ev(TEXT("C5_E1"), TEXT("Hyper Sprint"), TEXT("Harbour sprint, five expert hypercars."),
				M::Sprint, 1, 1, 5, D::Expert, C::Hyper, TEXT("SolanceX1"), G::Position, 3, 2, 1, 15000));
			Ch.Events.Add(Ev(TEXT("C5_E2"), TEXT("Hyper 402"), TEXT("The quickest quarter mile in the game."),
				M::Drag, 0, 1, 3, D::Expert, C::Hyper, TEXT("SolanceX1"), G::Position, 3, 2, 1, 15000));
			Ch.Events.Add(Ev(TEXT("C5_E3"), TEXT("Canyon Cameras"), TEXT("Speed trap on Canyon Ridge. Brave lines through the switchbacks."),
				M::SpeedTrap, 2, 3, 7, D::Expert, C::Hyper, TEXT("SolanceX1"), G::Position, 3, 2, 1, 18000));
			Ch.Events.Add(Ev(TEXT("C5_E4"), TEXT("Park Rush"), TEXT("Checkpoint rush at Velocity Park on the expert clock, three laps."),
				M::Checkpoint, 0, 3, 0, D::Expert, C::Hyper, TEXT("SolanceX1"), G::TimeLeft, 0, 26, 42, 18000));
			Ch.Events.Add(Ev(TEXT("C5_E5"), TEXT("The Ultimate Race"), TEXT("Five laps of Harbour Loop against eleven expert hypercars. Win this."),
				M::Circuit, 1, 5, 11, D::Expert, C::Hyper, TEXT("SolanceX1"), G::Position, 3, 2, 1, 40000));
		}
		return Chapters;
	}

	TArray<FURCareerEvent> BuildMissions()
	{
		TArray<FURCareerEvent> Missions;
		auto Fixed = [](FURCareerEvent E) { E.bFixedCar = true; return E; };
		Missions.Add(Fixed(Ev(TEXT("M_HotLap0"), TEXT("Hot Lap: Velocity Park"), TEXT("Time trial in the Vantor GT. Set a best lap under the target."),
			M::TimeTrial, 0, 3, 0, D::Medium, C::Sports, TEXT("VantorGT"), G::BestLap, 74.0f, 69.5f, 67.0f, 3000)));
		Missions.Add(Fixed(Ev(TEXT("M_HotLap1"), TEXT("Hot Lap: Harbour Loop"), TEXT("Time trial in the Vantor GT round the harbour."),
			M::TimeTrial, 1, 3, 0, D::Medium, C::Sports, TEXT("VantorGT"), G::BestLap, 60.5f, 56.5f, 54.5f, 3000)));
		Missions.Add(Fixed(Ev(TEXT("M_HotLap2"), TEXT("Hot Lap: Canyon Ridge"), TEXT("Time trial in the Vantor GT through the canyon."),
			M::TimeTrial, 2, 3, 0, D::Medium, C::Sports, TEXT("VantorGT"), G::BestLap, 81.0f, 76.0f, 73.5f, 3000)));
		Missions.Add(Fixed(Ev(TEXT("M_TopSpeed"), TEXT("Top Speed Run"), TEXT("Drag strip in the Zephyra HX. Hit the trap speed."),
			M::Drag, 0, 1, 0, D::Medium, C::Hyper, TEXT("ZephyraHX"), G::TrapSpeed, 270.0f, 290.0f, 298.0f, 5000)));
		Missions.Add(Fixed(Ev(TEXT("M_Drift"), TEXT("Smoke Show"), TEXT("One drift lap of Velocity Park in the Kitsune D3."),
			M::Drift, 0, 1, 0, D::Medium, C::Drift, TEXT("KitsuneD3"), G::DriftScore, 5000, 12000, 22000, 4000)));
		Missions.Add(Fixed(Ev(TEXT("M_Offroad"), TEXT("Off-road Rumble"), TEXT("A 4x4 race on Canyon Ridge, three laps."),
			M::Circuit, 2, 3, 5, D::Medium, C::OffRoad, TEXT("Ridgeback4x4"), G::Position, 3, 2, 1, 4000)));
		Missions.Add(Fixed(Ev(TEXT("M_OffroadSprint"), TEXT("Trail Blazer"), TEXT("Sprint the harbour in the Tundrak Trail truck."),
			M::Sprint, 1, 1, 5, D::Medium, C::OffRoad, TEXT("TundrakTrail"), G::Position, 3, 2, 1, 4000)));
		Missions.Add(Fixed(Ev(TEXT("M_Clock"), TEXT("Beat the Clock"), TEXT("Checkpoint rush round Harbour Loop in the Marlow Hatch."),
			M::Checkpoint, 1, 2, 0, D::Easy, C::Street, TEXT("MarlowHatch"), G::TimeLeft, 0, 40, 64, 3000)));
		Missions.Add(Fixed(Ev(TEXT("M_Cameras"), TEXT("Camera Hunter"), TEXT("Speed trap at Velocity Park in the Orsini Corsa R. Score the camera total."),
			M::SpeedTrap, 0, 2, 3, D::Medium, C::Sports, TEXT("OrsiniCorsaR"), G::SpeedTrapTotal, 1800.0f, 2000.0f, 2200.0f, 4000)));
		Missions.Add(Fixed(Ev(TEXT("M_LastStanding"), TEXT("Last Car Standing"), TEXT("Elimination at Harbour Loop: seven expert supercars."),
			M::Elimination, 1, 7, 7, D::Expert, C::Super, TEXT("KaitoNX"), G::Position, 3, 2, 1, 8000)));
		return Missions;
	}

	bool HigherIsBetter(EURCareerGoal Goal)
	{
		return Goal == G::DriftScore || Goal == G::TrapSpeed || Goal == G::SpeedTrapTotal || Goal == G::TimeLeft;
	}

	float GoalValue(const FURCareerEvent& Event, const FURCareerOutcome& Outcome)
	{
		switch (Event.Goal)
		{
		case G::Position:       return static_cast<float>(Outcome.Position);
		case G::RaceTime:       return Outcome.RaceTime;
		case G::BestLap:        return Outcome.BestLap;
		case G::DriftScore:     return static_cast<float>(Outcome.DriftScore);
		case G::TrapSpeed:      return Outcome.TrapSpeedKmh;
		case G::SpeedTrapTotal: return Outcome.SpeedTrapTotal;
		case G::TimeLeft:       return Outcome.TimeLeft;
		}
		return 0.0f;
	}

	FString FormatValue(EURCareerGoal Goal, float Value)
	{
		switch (Goal)
		{
		case G::Position:       return FString::Printf(TEXT("P%d"), FMath::RoundToInt(Value));
		case G::RaceTime:
		case G::BestLap:        return FURRaceRules::FormatTime(Value);
		case G::DriftScore:     return FText::AsNumber(FMath::RoundToInt(Value)).ToString() + TEXT(" pts");
		case G::TrapSpeed:      return FString::Printf(TEXT("%.0f km/h"), Value);
		case G::SpeedTrapTotal: return FText::AsNumber(FMath::RoundToInt(Value)).ToString() + TEXT(" km/h");
		case G::TimeLeft:       return FString::Printf(TEXT("%.1f s"), Value);
		}
		return FString();
	}

	// targets are round numbers: "1:09.500" reads better as "1:09.5"
	FString FormatTarget(EURCareerGoal Goal, float Value)
	{
		FString Text = FormatValue(Goal, Value);
		if ((Goal == G::RaceTime || Goal == G::BestLap) && Text.Contains(TEXT(".")))
		{
			while (Text.EndsWith(TEXT("0")))
			{
				Text.LeftChopInline(1);
			}
			if (Text.EndsWith(TEXT(".")))
			{
				Text.LeftChopInline(1);
			}
		}
		return Text;
	}
}

const TArray<FURCareerChapter>& FURCareer::GetChapters()
{
	static const TArray<FURCareerChapter> Chapters = BuildChapters();
	return Chapters;
}

const TArray<FURCareerEvent>& FURCareer::GetMissions()
{
	static const TArray<FURCareerEvent> Missions = BuildMissions();
	return Missions;
}

const FURCareerEvent* FURCareer::FindEvent(FName Id)
{
	for (const FURCareerChapter& Chapter : GetChapters())
	{
		for (const FURCareerEvent& Event : Chapter.Events)
		{
			if (Event.Id == Id)
			{
				return &Event;
			}
		}
	}
	for (const FURCareerEvent& Event : GetMissions())
	{
		if (Event.Id == Id)
		{
			return &Event;
		}
	}
	return nullptr;
}

int32 FURCareer::FindChapterOf(FName Id)
{
	const TArray<FURCareerChapter>& Chapters = GetChapters();
	for (int32 Index = 0; Index < Chapters.Num(); ++Index)
	{
		for (const FURCareerEvent& Event : Chapters[Index].Events)
		{
			if (Event.Id == Id)
			{
				return Index;
			}
		}
	}
	return -1;
}

int32 FURCareer::GetMaxCareerStars()
{
	int32 Total = 0;
	for (const FURCareerChapter& Chapter : GetChapters())
	{
		Total += Chapter.Events.Num() * 3;
	}
	return Total;
}

int32 FURCareer::GetMaxMissionStars()
{
	return GetMissions().Num() * 3;
}

int32 FURCareer::ComputeStars(const FURCareerEvent& Event, const FURCareerOutcome& Outcome)
{
	if (!Outcome.bFinished)
	{
		return 0;
	}
	const float Value = GoalValue(Event, Outcome);
	if (Event.Goal == G::Position && Value < 1.0f)
	{
		return 0;
	}
	// lap / race times of zero mean "no valid time"
	if ((Event.Goal == G::BestLap || Event.Goal == G::RaceTime) && Value <= 0.0f)
	{
		return 0;
	}
	const float Thresholds[3] = { Event.Bronze, Event.Silver, Event.Gold };
	int32 Stars = 0;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const bool bMet = HigherIsBetter(Event.Goal) ? Value >= Thresholds[Index] - KINDA_SMALL_NUMBER : Value <= Thresholds[Index] + KINDA_SMALL_NUMBER;
		if (bMet)
		{
			Stars = Index + 1;
		}
	}
	return Stars;
}

int32 FURCareer::RewardForStars(const FURCareerEvent& Event, int32 StarCount)
{
	static const float Share[] = { 0.0f, 0.4f, 0.7f, 1.0f };
	return FMath::RoundToInt(Event.Reward * Share[FMath::Clamp(StarCount, 0, 3)]);
}

int32 FURCareer::RewardForImprovement(const FURCareerEvent& Event, int32 OldStars, int32 NewStars)
{
	return NewStars > OldStars ? RewardForStars(Event, NewStars) - RewardForStars(Event, OldStars) : 0;
}

FString FURCareer::DescribeThreshold(const FURCareerEvent& Event, int32 StarIndex)
{
	const float Thresholds[3] = { Event.Bronze, Event.Silver, Event.Gold };
	const float Value = Thresholds[FMath::Clamp(StarIndex, 0, 2)];
	switch (Event.Goal)
	{
	case G::Position:
	{
		const int32 Pos = FMath::RoundToInt(Value);
		return Pos <= 1 ? FString(TEXT("Win")) : FString::Printf(TEXT("Finish P%d or better"), Pos);
	}
	case G::RaceTime:       return FString::Printf(TEXT("Finish under %s"), *FormatTarget(Event.Goal, Value));
	case G::BestLap:        return FString::Printf(TEXT("Best lap under %s"), *FormatTarget(Event.Goal, Value));
	case G::DriftScore:     return FString::Printf(TEXT("Score %s"), *FormatValue(Event.Goal, Value));
	case G::TrapSpeed:      return FString::Printf(TEXT("Trap speed %s"), *FormatValue(Event.Goal, Value));
	case G::SpeedTrapTotal: return FString::Printf(TEXT("Camera total %s"), *FormatValue(Event.Goal, Value));
	case G::TimeLeft:       return Value <= 0.0f ? FString(TEXT("Beat the clock")) : FString::Printf(TEXT("Finish with %s left"), *FormatValue(Event.Goal, Value));
	}
	return FString();
}

FString FURCareer::DescribeOutcome(const FURCareerEvent& Event, const FURCareerOutcome& Outcome)
{
	if (!Outcome.bFinished)
	{
		return Event.Mode == EURRaceMode::Checkpoint ? TEXT("Out of time") : TEXT("Did not finish");
	}
	return FormatValue(Event.Goal, GoalValue(Event, Outcome));
}

FString FURCareer::StarsText(int32 Stars)
{
	FString Text;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Text += Index < Stars ? TEXT("★") : TEXT("☆");
	}
	return Text;
}

FString FURCareer::MakeOptions(const FURCareerEvent& Event)
{
	return FURGameFlow::MakeRaceOptions(Event.Laps, Event.Opponents, Event.Difficulty, Event.Mode, Event.Track) + FString::Printf(TEXT("?URCareer=%s"), *Event.Id.ToString());
}
