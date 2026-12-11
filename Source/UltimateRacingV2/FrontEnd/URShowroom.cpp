// Ultimate Racing V2 - menu backdrop: a turntable platform showing the selected / previewed car with an orbiting camera.

#include "FrontEnd/URShowroom.h"
#include "Vehicles/URVehicleCatalog.h"
#include "Core/URProfileSubsystem.h"
#include "UltimateRacingV2Pawn.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

AURShowroom::AURShowroom()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	// basic shapes: cube is 100 cm, cylinder is 100 cm wide and 100 cm tall, both centred on their origin
	Floor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Floor"));
	Floor->SetupAttachment(GetRootComponent());
	Floor->SetStaticMesh(CubeMesh.Object);
	Floor->SetRelativeScale3D(FVector(80.0f, 80.0f, 0.2f));
	Floor->SetRelativeLocation(FVector(0, 0, -10.0f));

	Platform = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Platform"));
	Platform->SetupAttachment(GetRootComponent());
	Platform->SetStaticMesh(CylinderMesh.Object);
	Platform->SetRelativeScale3D(FVector(7.0f, 7.0f, 0.2f));
	Platform->SetRelativeLocation(FVector(0, 0, 10.0f));

	PlatformRing = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlatformRing"));
	PlatformRing->SetupAttachment(GetRootComponent());
	PlatformRing->SetStaticMesh(CylinderMesh.Object);
	PlatformRing->SetRelativeScale3D(FVector(7.4f, 7.4f, 0.12f));
	PlatformRing->SetRelativeLocation(FVector(0, 0, 6.0f));
	PlatformRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

AURShowroom* AURShowroom::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AURShowroom> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AURShowroom::BeginPlay()
{
	Super::BeginPlay();

	// colour with the engine basic-shape material (parameter "Color"), loaded explicitly like the race track does:
	// a dynamic instance of the meshes' own slot material showed the default grey checker instead of the colour
	UMaterialInterface* BasicMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto Paint = [this, BasicMaterial](UStaticMeshComponent* Mesh, const FLinearColor& Color)
	{
		if (!BasicMaterial)
		{
			return;
		}
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BasicMaterial, this);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		Mesh->SetMaterial(0, MID);
	};
	Paint(Floor, FLinearColor(0.02f, 0.022f, 0.026f));
	Paint(Platform, FLinearColor(0.08f, 0.085f, 0.1f));
	Paint(PlatformRing, FLinearColor(1.0f, 0.3f, 0.02f));

	FActorSpawnParameters Params;
	Params.Owner = this;
	Camera = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), GetActorTransform(), Params);
	if (Camera)
	{
		Camera->GetCameraComponent()->SetFieldOfView(50.0f);
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	Tick(0.0f);
}

void AURShowroom::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PreviewVehicle)
	{
		PreviewVehicle->Destroy();
	}
	if (Camera)
	{
		Camera->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void AURShowroom::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	OrbitAngle = FMath::Fmod(OrbitAngle + OrbitSpeed * DeltaSeconds, 360.0f);
	if (Camera)
	{
		// car body centre (car rests ~80 cm up on the platform)
		const FVector Centre = GetActorLocation() + FVector(0, 0, 135.0f);
		const float Rad = FMath::DegreesToRadians(OrbitAngle);
		const FVector Eye = GetActorLocation() + FVector(FMath::Cos(Rad) * OrbitRadius, FMath::Sin(Rad) * OrbitRadius, OrbitHeight);
		// shift the look-at point so the car sits right of centre, leaving room for the menu panel
		const FVector ToCentre = (Centre - Eye).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(FVector::UpVector, ToCentre).GetSafeNormal();
		// put the car at ~72% of the screen width (0.44 of the half-width), clear of the menu panels on the left
		const float HalfFOV = FMath::DegreesToRadians(Camera->GetCameraComponent()->FieldOfView * 0.5f);
		const float Distance = FVector::Dist(Centre, Eye);
		Camera->SetActorLocationAndRotation(Eye, (Centre - Right * (Distance * FMath::Tan(HalfFOV) * 0.44f) - Eye).Rotation());
	}
}

void AURShowroom::ShowVehicle(FName VehicleId)
{
	const FURVehicleSpec* Spec = UURVehicleCatalog::Get()->FindSpecOrDefault(VehicleId);
	if (!Spec)
	{
		return;
	}

	UClass* PawnClass = Spec->PawnClass.LoadSynchronous();
	if (!PawnClass)
	{
		return;
	}

	ShownVehicleId = Spec->Id;

	// owned cars are shown with the player's paint and rims, others in factory colours
	FURVehicleCustomization Custom;
	if (const UURProfileSubsystem* Profile = UURProfileSubsystem::Get(this))
	{
		if (Profile->OwnsVehicle(Spec->Id))
		{
			Custom = Profile->GetCustomization(Spec->Id);
		}
	}
	if (PreviewOverride.IsSet())
	{
		Custom = PreviewOverride.GetValue();
	}

	if (PreviewVehicle && PreviewVehicle->GetClass() == PawnClass)
	{
		if (PreviewVehicle->GetVehicleId() != Spec->Id || !(PreviewVehicle->GetCustomization() == Custom))
		{
			PreviewVehicle->SetVehicleId(Spec->Id);
			PreviewVehicle->SetCustomization(Custom);
		}
		return;
	}

	if (PreviewVehicle)
	{
		PreviewVehicle->Destroy();
		PreviewVehicle = nullptr;
	}

	// platform top is at +20 cm; drop the car from just above it
	const FTransform SpawnTransform(FRotator(0, 0, 0), GetActorLocation() + FVector(0, 0, 80.0f));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	PreviewVehicle = GetWorld()->SpawnActor<AUltimateRacingV2Pawn>(PawnClass, SpawnTransform, Params);
	if (PreviewVehicle)
	{
		PreviewVehicle->SetVehicleId(Spec->Id);
		PreviewVehicle->SetCustomization(Custom);
		// parked: handbrake on, no throttle
		PreviewVehicle->SetInputLocked(true);
	}
}
