// Ultimate Racing V2 - collectible world coin (collected once per profile).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "URCoinPickup.generated.h"

class UStaticMeshComponent;
class URotatingMovementComponent;

UCLASS()
class AURCoinPickup : public AActor
{
	GENERATED_BODY()

public:

	AURCoinPickup();

	virtual void BeginPlay() override;

	/** Persistent id; set before BeginPlay (deferred spawn) */
	UPROPERTY(EditAnywhere, Category = "Coin")
	FName CoinId;

	UPROPERTY(EditAnywhere, Category = "Coin")
	int32 Value = 250;

	/** Pickup radius (cm) */
	UPROPERTY(EditAnywhere, Category = "Coin")
	float Radius = 420.0f;

	/** Pays the coin into the local profile and removes it; false if it was already collected */
	bool Collect(const UObject* WorldContext);

protected:

	UPROPERTY(VisibleAnywhere, Category = "Coin")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Coin")
	TObjectPtr<URotatingMovementComponent> Spin;
};
