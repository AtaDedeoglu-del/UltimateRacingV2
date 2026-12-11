// Ultimate Racing V2 - autonomous racing driver (AI opponents, autopilot, cool-down laps).

#include "AI/URRacingDriverComponent.h"
#include "Race/URRaceTrack.h"
#include "UltimateRacingV2Pawn.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"

UURRacingDriverComponent::UURRacingDriverComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UURRacingDriverComponent::BeginPlay()
{
	Super::BeginPlay();

	Track = AURRaceTrack::FindTrack(this);
	TargetLateral = PreferredLateralOffset;
	bTelemetry = FParse::Param(FCommandLine::Get(), TEXT("URTelemetry"));
	TelemetryTimer = FMath::FRand() * 2.0f;
	MistakeTimer = FMath::FRandRange(20.0f, 45.0f);

	if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(GetOwner()))
	{
		Vehicle->SetExternalControl(true);
	}
}

void UURRacingDriverComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(GetOwner()))
	{
		if (EndPlayReason == EEndPlayReason::Destroyed && IsValid(Vehicle) && !Vehicle->IsActorBeingDestroyed())
		{
			Vehicle->SetExternalControl(false);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UURRacingDriverComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(GetOwner());
	if (!Vehicle)
	{
		return;
	}

	if (!Track)
	{
		Track = AURRaceTrack::FindTrack(this);
		if (!Track)
		{
			Vehicle->SetExternalInputs(FURDriverInputs());
			return;
		}
	}

	if (!Vehicle->IsExternallyControlled())
	{
		Vehicle->SetExternalControl(true);
	}

	LastInputs = ComputeInputs(Vehicle, DeltaTime);
	Vehicle->SetExternalInputs(LastInputs);

	if (bTelemetry)
	{
		LogTelemetry(Vehicle, DeltaTime);
	}
}

void UURRacingDriverComponent::LogTelemetry(AUltimateRacingV2Pawn* Vehicle, float DeltaTime)
{
	TelemetryTimer -= DeltaTime;
	if (TelemetryTimer > 0.0f)
	{
		return;
	}
	TelemetryTimer = 2.0f;

	const FVector Location = Vehicle->GetActorLocation();
	const float Distance = Track->GetDistanceAtLocation(Location);
	UE_LOG(LogTemp, Display, TEXT("URTelemetry %s: d=%.0fm v=%.0f tgt=%.0f km/h gear=%d rpm=%.0f thr=%.2f brk=%.2f str=%.2f lat=%.0fcm slip=%.0f resets=%d dt=%.4f"),
		*Vehicle->GetName(), Distance * 0.01f, Vehicle->GetSpeedKmh(), TargetSpeed * 0.036f,
		Vehicle->GetCurrentGear(), Vehicle->GetEngineRPM(), LastInputs.Throttle, LastInputs.Brake, LastInputs.Steering,
		Track->GetLateralOffset(Location, Distance), Vehicle->GetSlipAngleDeg(), ResetCount, DeltaTime);
}

void UURRacingDriverComponent::UpdatePersonality(AUltimateRacingV2Pawn* Vehicle, float Lateral, float Speed, float DeltaTime)
{
	if (MistakeTime > 0.0f)
	{
		MistakeTime -= DeltaTime;
		if (MistakeTime <= 0.0f)
		{
			MistakeLateral = 0.0f;
			MistakeSpeedScale = 1.0f;
		}
		return;
	}
	if (bTraffic || bCoolDown || bHoldLane || Vehicle->IsInputLocked())
	{
		return;
	}

	MistakeTimer -= DeltaTime;
	if (MistakeTimer > 0.0f)
	{
		return;
	}
	// consistent drivers rarely slip up
	MistakeTimer = FMath::FRandRange(18.0f, 40.0f) / FMath::Max(1.0f - Consistency, 0.05f) * 0.15f;
	if (Speed < 1700.0f || FMath::FRand() < Consistency * 0.6f)
	{
		return;
	}

	++MistakeCount;
	if (FMath::FRand() < 0.5f)
	{
		// ran a bit wide: drift towards the side we are already on, then recover
		MistakeLateral = (Lateral >= 0.0f ? 1.0f : -1.0f) * FMath::FRandRange(100.0f, 200.0f);
		MistakeTime = FMath::FRandRange(1.0f, 1.8f);
	}
	else
	{
		// braked too early / lifted
		MistakeSpeedScale = FMath::FRandRange(0.82f, 0.9f);
		MistakeTime = FMath::FRandRange(0.8f, 1.4f);
	}
}

float UURRacingDriverComponent::PlanSpeed(float Distance, float Speed) const
{
	// grip and braking the driver is willing to use (cm/s^2); aggressive drivers commit a little more
	const float Commitment = 1.0f + (Aggression - 0.5f) * 0.04f;
	const float CornerAccel = FMath::Lerp(0.50f, 0.85f, Skill) * 981.0f * Commitment;
	const float BrakeDecel = FMath::Lerp(450.0f, 700.0f, Skill) * Commitment;

	const float Horizon = FMath::Clamp(Speed * Speed / (2.0f * BrakeDecel) + 3000.0f, 5000.0f, 30000.0f);

	float Allowed = TNumericLimits<float>::Max();
	for (float Ahead = 0.0f; Ahead <= Horizon; Ahead += 500.0f)
	{
		const float Curvature = FMath::Max(Track->GetCurvatureAtDistance(Distance + Ahead), 1.0e-7f);
		const float CornerSpeed = FMath::Sqrt(CornerAccel / Curvature);
		Allowed = FMath::Min(Allowed, FMath::Sqrt(CornerSpeed * CornerSpeed + 2.0f * BrakeDecel * Ahead));
	}
	return Allowed;
}

void UURRacingDriverComponent::UpdateAvoidance(AUltimateRacingV2Pawn* Vehicle, float Distance, float DeltaTime, float& InOutThrottleScale)
{
	if (bHoldLane)
	{
		// drag strip: every car has its own lane, nobody changes lanes
		TargetLateral = PreferredLateralOffset;
		bTrafficBrake = false;
		return;
	}

	OtherCarsRefreshTimer -= DeltaTime;
	if (OtherCarsRefreshTimer <= 0.0f)
	{
		OtherCarsRefreshTimer = 1.0f;
		OtherCars.Reset();
		for (TActorIterator<AUltimateRacingV2Pawn> It(GetWorld()); It; ++It)
		{
			if (*It != Vehicle)
			{
				OtherCars.Add(*It);
			}
		}
	}

	const FTransform VehicleTransform = Vehicle->GetActorTransform();
	const float MySpeed = FVector::DotProduct(Vehicle->GetVelocity(), Vehicle->GetActorForwardVector());
	const float HalfRoad = Track->GetHalfRoadWidth() - 200.0f;

	float NearestAhead = TNumericLimits<float>::Max();
	float NearestBehind = TNumericLimits<float>::Max();
	float DesiredLateral = PreferredLateralOffset;
	float DefendLateral = PreferredLateralOffset;
	bTrafficBrake = false;

	const float PassGap = FMath::Lerp(600.0f, 440.0f, Aggression);
	const float LiftRange = FMath::Lerp(1300.0f, 950.0f, Aggression);

	for (const TWeakObjectPtr<AUltimateRacingV2Pawn>& OtherPtr : OtherCars)
	{
		const AUltimateRacingV2Pawn* Other = OtherPtr.Get();
		if (!Other)
		{
			continue;
		}

		const FVector Local = VehicleTransform.InverseTransformPositionNoScale(Other->GetActorLocation());
		const float OtherSpeed = FVector::DotProduct(Other->GetVelocity(), Vehicle->GetActorForwardVector());
		const float Closing = MySpeed - OtherSpeed;

		// a faster car right behind: aggressive drivers cover the inside
		if (!bTraffic && Local.X < -250.0f && Local.X > -1600.0f && FMath::Abs(Local.Y) < 600.0f && Closing < -120.0f && -Local.X < NearestBehind)
		{
			NearestBehind = -Local.X;
			DefendLateral = Track->GetLateralOffset(Other->GetActorLocation(), Distance);
		}

		if (Local.X < 0.0f || Local.X > (bTraffic ? 4500.0f : 3500.0f) || FMath::Abs(Local.Y) > 450.0f)
		{
			continue;
		}

		if (Closing < 50.0f && Local.X > 1200.0f)
		{
			continue;
		}

		if (Local.X < NearestAhead)
		{
			NearestAhead = Local.X;

			if (bTraffic)
			{
				// keep the lane, keep a gap: ease off, then brake
				InOutThrottleScale = FMath::Min(InOutThrottleScale, Local.X < 3000.0f ? 0.0f : 0.4f);
				bTrafficBrake = Local.X < 2000.0f && Closing > 100.0f;
				continue;
			}

			// pass on the side with more room
			const float OtherLateral = Track->GetLateralOffset(Other->GetActorLocation(), Distance);
			const float PassSide = OtherLateral > 0.0f ? -1.0f : 1.0f;
			DesiredLateral = FMath::Clamp(OtherLateral + PassSide * PassGap, -HalfRoad, HalfRoad);

			// too close and closing fast: lift
			if (Local.X < LiftRange && Closing > 250.0f)
			{
				InOutThrottleScale = FMath::Min(InOutThrottleScale, 0.25f);
			}
		}
	}

	if (NearestAhead == TNumericLimits<float>::Max() && NearestBehind < TNumericLimits<float>::Max() && Aggression > 0.45f)
	{
		// defend: move part of the way towards the attacker's line (never fully block)
		const float Amount = FMath::GetMappedRangeValueClamped(FVector2D(0.45f, 1.0f), FVector2D(0.2f, 0.55f), Aggression);
		DesiredLateral = FMath::Clamp(FMath::Lerp(PreferredLateralOffset, DefendLateral, Amount), -HalfRoad, HalfRoad);
	}

	TargetLateral = FMath::FInterpTo(TargetLateral, FMath::Clamp(DesiredLateral + MistakeLateral, -HalfRoad, HalfRoad), DeltaTime, 1.6f);
}

FURDriverInputs UURRacingDriverComponent::ComputeInputs(AUltimateRacingV2Pawn* Vehicle, float DeltaTime)
{
	FURDriverInputs Inputs;

	const FVector Location = Vehicle->GetActorLocation();
	const FVector Velocity = Vehicle->GetVelocity();
	const float Speed = Velocity.Size2D();
	const float Distance = Track->GetDistanceAtLocation(Location);
	const float Lateral = Track->GetLateralOffset(Location, Distance);

	float ThrottleScale = 1.0f;
	UpdatePersonality(Vehicle, Lateral, Speed, DeltaTime);
	UpdateAvoidance(Vehicle, Distance, DeltaTime, ThrottleScale);

	// ---- steering: pure pursuit towards a look-ahead point on our line ----
	const float LookAhead = FMath::Clamp(Speed * 0.38f + 700.0f, 1000.0f, 3200.0f);
	const float AheadDistance = Distance + LookAhead;
	const FVector Target = Track->GetLocationAtDistance(AheadDistance) + Track->GetRightAtDistance(AheadDistance) * TargetLateral;

	const FVector LocalTarget = Vehicle->GetActorTransform().InverseTransformPositionNoScale(Target);
	const float Alpha = FMath::Atan2(LocalTarget.Y, LocalTarget.X);
	const float TargetRange = FMath::Max(LocalTarget.Size2D(), 100.0f);
	const float Wheelbase = FMath::Max(Vehicle->GetLocalVehicleBounds().GetSize().X * 0.6f, 200.0f);
	// Chaos tyres need more wheel angle than the kinematic model predicts (slip/understeer), so the
	// pure-pursuit angle is scaled up, plus a cross-track term that pulls the car back onto its line.
	const float CrossTrackError = TargetLateral - Lateral; // + = line is to our right
	const float CrossTrackAngle = FMath::Atan(CrossTrackError * 0.0012f) * 0.2f;
	const float TrackFacing = FMath::Sign(FVector::DotProduct(Track->GetRightAtDistance(Distance), Vehicle->GetActorRightVector()));
	// damping: oppose sideways drift relative to the track (rate of change of the cross-track error)
	const float LateralVelocity = FVector::DotProduct(Velocity, Track->GetRightAtDistance(Distance));
	const float DampingAngle = FMath::Clamp(-LateralVelocity * 0.00022f, -0.25f, 0.25f);
	const float SteerAngle = FMath::Atan(Wheelbase * 2.0f * FMath::Sin(Alpha) / TargetRange) * 1.25f
		+ (CrossTrackAngle + DampingAngle) * TrackFacing;

	const float MaxSteer = FMath::DegreesToRadians(Vehicle->HasVehicleSpec() ? Vehicle->GetVehicleSpec().MaxSteerAngle : 40.0f);
	const float HighSpeedFactor = Vehicle->HasVehicleSpec() ? Vehicle->GetVehicleSpec().HighSpeedSteerFactor : 0.4f;
	const float SpeedAlpha = FMath::Clamp(Speed * 0.036f / 200.0f, 0.0f, 1.0f);
	const float SpeedSteerScale = FMath::Lerp(1.0f, HighSpeedFactor, FMath::Pow(SpeedAlpha, 1.2f));

	float Steer = FMath::Clamp(SteerAngle / (MaxSteer * SpeedSteerScale), -1.0f, 1.0f);
	// target far behind us (spun / wrong way): full lock
	if (LocalTarget.X < 0.0f)
	{
		Steer = Alpha > 0.0f ? 1.0f : -1.0f;
	}
	SmoothedSteer = FMath::FInterpTo(SmoothedSteer, Steer, DeltaTime, 10.0f);
	Inputs.Steering = SmoothedSteer;

	// ---- speed: plan from curvature ahead ----
	TargetSpeed = PlanSpeed(Distance, Speed);
	const float TopSpeed = Vehicle->GetTopSpeedKmh() / 0.036f;
	TargetSpeed = FMath::Min(TargetSpeed, TopSpeed);
	if (bCoolDown)
	{
		TargetSpeed = FMath::Min(TargetSpeed, 2500.0f);
	}
	if (MaxSpeedKmh > 0.0f)
	{
		TargetSpeed = FMath::Min(TargetSpeed, MaxSpeedKmh / 0.036f);
	}
	TargetSpeed *= MistakeSpeedScale;

	const float SpeedError = TargetSpeed - Speed;
	if (SpeedError < -200.0f)
	{
		Inputs.Throttle = 0.0f;
		Inputs.Brake = FMath::Clamp(-SpeedError / 800.0f, 0.25f, 1.0f);
	}
	else if (SpeedError < 0.0f)
	{
		Inputs.Throttle = 0.15f;
	}
	else
	{
		Inputs.Throttle = FMath::Clamp(SpeedError / 300.0f, 0.4f, 1.0f);
		if (FMath::Abs(SmoothedSteer) > 0.85f)
		{
			Inputs.Throttle *= 0.75f;
		}
	}
	Inputs.Throttle *= ThrottleScale;
	if (bTrafficBrake)
	{
		Inputs.Throttle = 0.0f;
		Inputs.Brake = FMath::Max(Inputs.Brake, 0.5f);
	}

	// nitro on straights: flat out, wheel straight, plenty of speed still to gain before the next braking point
	// (traffic cars never boost)
	Inputs.bBoost = !bTraffic && !bCoolDown && Inputs.Throttle >= 0.95f && FMath::Abs(SmoothedSteer) < 0.12f
		&& SpeedError > 500.0f && Speed > 1500.0f && Vehicle->GetBoostAmount() > (Vehicle->IsBoosting() ? 0.0f : 0.3f);

	// ---- recovery ----
	if (Vehicle->IsInputLocked())
	{
		StuckTime = 0.0f;
		ReverseTime = 0.0f;
		LostTime = 0.0f;
		return Inputs;
	}

	if (ReverseTime > 0.0f)
	{
		ReverseTime -= DeltaTime;
		// still not getting anywhere while backing out: keep counting towards a reset
		// (otherwise every reverse attempt restarts at the threshold and a wedged car never resets)
		StuckTime = Speed < 200.0f ? StuckTime + DeltaTime : StuckTime;
		Inputs.Throttle = 0.0f;
		Inputs.Brake = 1.0f; // automatic gearbox reverses on brake when stopped
		Inputs.Steering = -SmoothedSteer;
		return Inputs;
	}

	const bool bTryingToMove = Inputs.Throttle > 0.3f;
	StuckTime = (bTryingToMove && Speed < 200.0f) ? StuckTime + DeltaTime : FMath::Max(0.0f, StuckTime - DeltaTime);

	const bool bOffTrack = FMath::Abs(Lateral) > Track->GetCorridorHalfWidth() + 300.0f;
	const bool bWrongWay = FVector::DotProduct(Vehicle->GetActorForwardVector(), Track->GetDirectionAtDistance(Distance)) < -0.3f && Speed > 300.0f;
	LostTime = (bOffTrack || bWrongWay) ? LostTime + DeltaTime : 0.0f;

	if (StuckTime > 7.0f || LostTime > 4.0f)
	{
		Vehicle->DoResetVehicle();
		StuckTime = 0.0f;
		LostTime = 0.0f;
		ResetCount++;
	}
	else if (StuckTime > 2.5f)
	{
		ReverseTime = 1.6f;
	}

	return Inputs;
}
