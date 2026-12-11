// Ultimate Racing V2 - collectible world coin (collected once per profile).

#include "World/URCoinPickup.h"
#include "Core/URProfileSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/RotatingMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AURCoinPickup::AURCoinPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Coin"));
	Mesh->SetupAttachment(GetRootComponent());
	Mesh->SetStaticMesh(Cylinder.Object);
	// a standing disc: 1.6 m wide, 16 cm thick
	Mesh->SetRelativeRotation(FRotator(90.0f, 0.0f, 0.0f));
	Mesh->SetRelativeScale3D(FVector(1.6f, 1.6f, 0.16f));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(false);

	Spin = CreateDefaultSubobject<URotatingMovementComponent>(TEXT("Spin"));
	Spin->RotationRate = FRotator(0.0f, 140.0f, 0.0f);
}

void AURCoinPickup::BeginPlay()
{
	Super::BeginPlay();

	const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this);
	if (Profile && Profile->IsWorldCoinCollected(CoinId))
	{
		Destroy();
		return;
	}

	if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.62f, 0.05f));
	}
}

bool AURCoinPickup::Collect(const UObject* WorldContext)
{
	UURProfileSubsystem* Profile = UURProfileSubsystem::Get(WorldContext);
	const bool bPaid = Profile && Profile->CollectWorldCoin(CoinId, Value);
	Destroy();
	return bPaid;
}
