// Ultimate Racing V2 - data-driven vehicle catalog.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Core/URTypes.h"
#include "URVehicleCatalog.generated.h"

/**
 *  Every drivable car in the game.
 *  Edit in Project Settings > Game > Ultimate Racing Vehicles, or directly in Config/DefaultGame.ini.
 *  Adding a car = adding one +Vehicles=(...) line; no code changes needed.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Ultimate Racing Vehicles"))
class UURVehicleCatalog : public UDeveloperSettings
{
	GENERATED_BODY()

public:

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Vehicles", meta = (TitleProperty = "DisplayName"))
	TArray<FURVehicleSpec> Vehicles;

	/** Vehicle the player drives when nothing else has been selected */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Vehicles")
	FName DefaultPlayerVehicle;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Returns the catalog CDO */
	static const UURVehicleCatalog* Get() { return GetDefault<UURVehicleCatalog>(); }

	/** Finds a spec by id, or nullptr */
	const FURVehicleSpec* FindSpec(FName Id) const;

	/** Finds a spec by id, falling back to the default player vehicle and then the first valid entry */
	const FURVehicleSpec* FindSpecOrDefault(FName Id) const;

	/** All specs of a class */
	TArray<const FURVehicleSpec*> GetVehiclesOfClass(EURVehicleClass VehicleClass) const;

	/** Number of valid entries */
	int32 GetNumValidVehicles() const;
};
