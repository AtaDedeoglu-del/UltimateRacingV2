// Ultimate Racing V2 - data-driven vehicle catalog.

#include "Vehicles/URVehicleCatalog.h"

const FURVehicleSpec* UURVehicleCatalog::FindSpec(FName Id) const
{
	if (Id.IsNone())
	{
		return nullptr;
	}

	for (const FURVehicleSpec& Spec : Vehicles)
	{
		if (Spec.Id == Id && Spec.IsValid())
		{
			return &Spec;
		}
	}
	return nullptr;
}

const FURVehicleSpec* UURVehicleCatalog::FindSpecOrDefault(FName Id) const
{
	if (const FURVehicleSpec* Spec = FindSpec(Id))
	{
		return Spec;
	}

	if (const FURVehicleSpec* Spec = FindSpec(DefaultPlayerVehicle))
	{
		return Spec;
	}

	for (const FURVehicleSpec& Spec : Vehicles)
	{
		if (Spec.IsValid())
		{
			return &Spec;
		}
	}
	return nullptr;
}

TArray<const FURVehicleSpec*> UURVehicleCatalog::GetVehiclesOfClass(EURVehicleClass VehicleClass) const
{
	TArray<const FURVehicleSpec*> Result;
	for (const FURVehicleSpec& Spec : Vehicles)
	{
		if (Spec.IsValid() && Spec.VehicleClass == VehicleClass)
		{
			Result.Add(&Spec);
		}
	}
	return Result;
}

int32 UURVehicleCatalog::GetNumValidVehicles() const
{
	int32 Count = 0;
	for (const FURVehicleSpec& Spec : Vehicles)
	{
		Count += Spec.IsValid() ? 1 : 0;
	}
	return Count;
}
