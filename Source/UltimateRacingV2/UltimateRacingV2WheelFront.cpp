// Copyright Epic Games, Inc. All Rights Reserved.

#include "UltimateRacingV2WheelFront.h"
#include "UObject/ConstructorHelpers.h"

UUltimateRacingV2WheelFront::UUltimateRacingV2WheelFront()
{
	AxleType = EAxleType::Front;
	bAffectedBySteering = true;
	MaxSteerAngle = 40.f;
}