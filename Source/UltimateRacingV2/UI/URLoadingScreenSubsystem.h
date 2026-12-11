// Ultimate Racing V2 - loading screen shown while maps load (standalone game).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "URLoadingScreenSubsystem.generated.h"

UCLASS()
class UURLoadingScreenSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:

	void HandlePreLoadMap(const FString& MapName);

	FDelegateHandle PreLoadHandle;
};
