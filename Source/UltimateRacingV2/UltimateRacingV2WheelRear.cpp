// Copyright Epic Games, Inc. All Rights Reserved.

#include "UltimateRacingV2WheelRear.h"
#include "UObject/ConstructorHelpers.h"

UUltimateRacingV2WheelRear::UUltimateRacingV2WheelRear()
{
	AxleType = EAxleType::Rear;
	bAffectedByHandbrake = true;
	bAffectedByEngine = true;
}