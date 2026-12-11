// Copyright Epic Games, Inc. All Rights Reserved.

#include "UltimateRacingV2GameMode.h"
#include "UltimateRacingV2PlayerController.h"

AUltimateRacingV2GameMode::AUltimateRacingV2GameMode()
{
	PlayerControllerClass = AUltimateRacingV2PlayerController::StaticClass();
}
