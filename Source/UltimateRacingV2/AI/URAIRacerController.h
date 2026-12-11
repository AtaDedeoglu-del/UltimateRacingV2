// Ultimate Racing V2 - AI opponent controller.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "URAIRacerController.generated.h"

class UURRacingDriverComponent;

/**
 *  Possesses an AI racing car and gives it a racing driver.
 */
UCLASS()
class AURAIRacerController : public AAIController
{
	GENERATED_BODY()

public:

	AURAIRacerController();

	/** Configure before possession */
	void SetDriverProfile(const FString& InName, float InSkill, float InLateralOffset);

	UURRacingDriverComponent* GetDriver() const { return Driver; }

protected:

	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UPROPERTY()
	TObjectPtr<UURRacingDriverComponent> Driver;

	FString DriverName = TEXT("AI Driver");
	float Skill = 0.8f;
	float LateralOffset = 0.0f;
};
