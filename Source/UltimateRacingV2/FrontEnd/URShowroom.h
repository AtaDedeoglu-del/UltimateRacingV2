// Ultimate Racing V2 - menu backdrop: a turntable platform showing the selected / previewed car with an orbiting camera.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/URTypes.h"
#include "URShowroom.generated.h"

class UStaticMeshComponent;
class ACameraActor;
class AUltimateRacingV2Pawn;

UCLASS()
class AURShowroom : public AActor
{
	GENERATED_BODY()

public:

	AURShowroom();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Spawns (or swaps to) the given catalog vehicle on the platform */
	void ShowVehicle(FName VehicleId);
	FName GetShownVehicle() const { return ShownVehicleId; }

	/** Paint shop preview: shows this customization instead of the saved one until cleared */
	void SetPreviewCustomization(const FURVehicleCustomization& Custom) { PreviewOverride = Custom; ShowVehicle(ShownVehicleId); }
	void ClearPreviewCustomization() { PreviewOverride.Reset(); ShowVehicle(ShownVehicleId); }
	/** Re-reads the profile (after a purchase) */
	void Refresh() { ShowVehicle(ShownVehicleId); }
	AUltimateRacingV2Pawn* GetPreviewVehicle() const { return PreviewVehicle; }

	ACameraActor* GetCamera() const { return Camera; }

	static AURShowroom* Find(const UObject* WorldContext);

protected:

	UPROPERTY(VisibleAnywhere, Category = "Showroom")
	TObjectPtr<UStaticMeshComponent> Floor;

	UPROPERTY(VisibleAnywhere, Category = "Showroom")
	TObjectPtr<UStaticMeshComponent> Platform;

	UPROPERTY(VisibleAnywhere, Category = "Showroom")
	TObjectPtr<UStaticMeshComponent> PlatformRing;

	UPROPERTY(EditAnywhere, Category = "Showroom")
	float OrbitRadius = 1550.0f;

	UPROPERTY(EditAnywhere, Category = "Showroom")
	float OrbitHeight = 330.0f;

	UPROPERTY(EditAnywhere, Category = "Showroom", meta = (Units = "deg"))
	float OrbitSpeed = 9.0f;

private:

	UPROPERTY()
	TObjectPtr<ACameraActor> Camera;

	UPROPERTY()
	TObjectPtr<AUltimateRacingV2Pawn> PreviewVehicle;

	FName ShownVehicleId;
	TOptional<FURVehicleCustomization> PreviewOverride;
	float OrbitAngle = 200.0f;
};
