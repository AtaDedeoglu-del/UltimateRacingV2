// Ultimate Racing V2 - AI opponent controller.

#include "AI/URAIRacerController.h"
#include "AI/URRacingDriverComponent.h"
#include "UltimateRacingV2Pawn.h"

AURAIRacerController::AURAIRacerController()
{
	bWantsPlayerState = false;
	bAttachToPawn = true;
}

void AURAIRacerController::SetDriverProfile(const FString& InName, float InSkill, float InLateralOffset)
{
	DriverName = InName;
	Skill = InSkill;
	LateralOffset = InLateralOffset;
}

void AURAIRacerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	if (AUltimateRacingV2Pawn* Vehicle = Cast<AUltimateRacingV2Pawn>(InPawn))
	{
		Vehicle->SetDriverName(DriverName);

		Driver = NewObject<UURRacingDriverComponent>(Vehicle, TEXT("RacingDriver"));
		Driver->Skill = Skill;
		Driver->PreferredLateralOffset = LateralOffset;
		Driver->RegisterComponent();
	}
}

void AURAIRacerController::OnUnPossess()
{
	if (Driver)
	{
		Driver->DestroyComponent();
		Driver = nullptr;
	}
	Super::OnUnPossess();
}
