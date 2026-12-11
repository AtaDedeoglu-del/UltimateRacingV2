// Ultimate Racing V2 - procedural free-roam world: city district, ring highway, access roads, countryside, coins.

#include "World/URFreeRoamWorld.h"
#include "World/URCoinPickup.h"
#include "Race/URRaceTrack.h"
#include "Core/UREconomy.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/TextRenderComponent.h"
#include "UltimateRacingV2.h"

namespace URWorld
{
	// original palette for the generated district
	static const FLinearColor BuildingColors[] =
	{
		FLinearColor(0.50f, 0.13f, 0.06f),	// terracotta
		FLinearColor(0.02f, 0.10f, 0.28f),	// blue glass
		FLinearColor(0.62f, 0.42f, 0.10f),	// mustard
		FLinearColor(0.03f, 0.30f, 0.30f),	// teal
		FLinearColor(0.62f, 0.58f, 0.50f),	// cream render
		FLinearColor(0.55f, 0.20f, 0.22f),	// coral
		FLinearColor(0.28f, 0.22f, 0.38f),	// lavender
		FLinearColor(0.20f, 0.42f, 0.26f),	// mint
		FLinearColor(0.32f, 0.08f, 0.05f),	// brick
		FLinearColor(0.02f, 0.03f, 0.06f),	// dark glass tower
	};
	static constexpr int32 NumBuildingColors = UE_ARRAY_COUNT(BuildingColors);

	/** Bright accents: awnings, flower beds, signs */
	static const FLinearColor AccentColors[] =
	{
		FLinearColor(0.85f, 0.05f, 0.04f),	// red
		FLinearColor(0.95f, 0.65f, 0.02f),	// yellow
		FLinearColor(0.02f, 0.35f, 0.85f),	// blue
		FLinearColor(0.80f, 0.12f, 0.45f),	// pink
		FLinearColor(0.05f, 0.55f, 0.12f),	// green
		FLinearColor(0.95f, 0.30f, 0.02f),	// orange
	};
	static constexpr int32 NumAccentColors = UE_ARRAY_COUNT(AccentColors);

	static const FLinearColor TreeColors[] =
	{
		FLinearColor(0.03f, 0.16f, 0.03f),	// deep green
		FLinearColor(0.07f, 0.20f, 0.04f),	// fresh green
		FLinearColor(0.05f, 0.22f, 0.10f),	// blue-green
		FLinearColor(0.60f, 0.22f, 0.02f),	// autumn orange
		FLinearColor(0.55f, 0.38f, 0.03f),	// autumn gold
		FLinearColor(0.45f, 0.06f, 0.04f),	// autumn red
	};
	static constexpr int32 NumTreeColors = UE_ARRAY_COUNT(TreeColors);

	static const FLinearColor FieldColors[] =
	{
		FLinearColor(0.75f, 0.60f, 0.02f),	// rapeseed yellow
		FLinearColor(0.30f, 0.12f, 0.45f),	// lavender
		FLinearColor(0.12f, 0.30f, 0.03f),	// young crop
		FLinearColor(0.45f, 0.30f, 0.10f),	// wheat
		FLinearColor(0.60f, 0.08f, 0.06f),	// poppies
	};
	static constexpr int32 NumFieldColors = UE_ARRAY_COUNT(FieldColors);

	static constexpr float GroundHalfSize = 500000.0f;	// 10 x 10 km
	static constexpr float AsphaltTop = 3.0f;
	static constexpr float SidewalkTop = 14.0f;

	// stunt park: open countryside south-east of the city, between the east access road and the highway (local XY)
	static const FBox2D StuntPark(FVector2D(44000.0f, -44000.0f), FVector2D(84000.0f, -6000.0f));
	static const FLinearColor RampYellow(0.95f, 0.62f, 0.02f);
	static const FLinearColor RampRed(0.80f, 0.06f, 0.04f);
	static const FLinearColor RampBlue(0.03f, 0.25f, 0.80f);
	static const FLinearColor RampWhite(0.80f, 0.80f, 0.78f);
	static const FLinearColor Support(0.18f, 0.18f, 0.20f);
	// lanes (local Y) and feature positions (local X)
	static constexpr float LaneKickers = -11000.0f;
	static constexpr float LaneMega = -20000.0f;
	static constexpr float LanePipes = -29000.0f;
	static constexpr float LaneRoll = -38000.0f;
}

AURFreeRoamWorld::AURFreeRoamWorld()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	BaseMaterial = BasicMaterial.Object;
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	ConeMesh = Cone.Object;
	SphereMesh = Sphere.Object;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	auto MakeMesh = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(GetRootComponent());
		Mesh->SetMobility(EComponentMobility::Movable);
		return Mesh;
	};
	auto MakeISM = [this](const TCHAR* Name, bool bCollision)
	{
		UInstancedStaticMeshComponent* ISM = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		ISM->SetupAttachment(GetRootComponent());
		ISM->SetMobility(EComponentMobility::Movable);
		ISM->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		return ISM;
	};

	Ground = MakeMesh(TEXT("Ground"));
	CityAsphalt = MakeMesh(TEXT("CityAsphalt"));
	Sidewalks = MakeISM(TEXT("Sidewalks"), true);
	Parks = MakeISM(TEXT("Parks"), true);
	RoadStrips = MakeISM(TEXT("RoadStrips"), true);
	LaneMarks = MakeISM(TEXT("LaneMarks"), false);
	StreetLights = MakeISM(TEXT("StreetLights"), true);
	Roofs = MakeISM(TEXT("Roofs"), true);
	TreeTrunks = MakeISM(TEXT("TreeTrunks"), true);
	TreeCrowns = MakeISM(TEXT("TreeCrowns"), false);
	Mountains = MakeISM(TEXT("Mountains"), true);
	for (int32 Index = 0; Index < URWorld::NumBuildingColors; ++Index)
	{
		Buildings.Add(MakeISM(*FString::Printf(TEXT("Buildings%d"), Index), true));
	}

	// small props cast no dynamic shadows and are culled at distance (performance)
	for (UInstancedStaticMeshComponent* ISM : { LaneMarks.Get(), StreetLights.Get(), TreeTrunks.Get() })
	{
		ISM->SetCastShadow(ISM != LaneMarks.Get());
		ISM->SetCullDistances(0, ISM == LaneMarks.Get() ? 30000 : 60000);
	}
	TreeCrowns->SetCullDistances(0, 120000);
	LaneMarks->SetCastShadow(false);
}

AURFreeRoamWorld* AURFreeRoamWorld::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (World)
	{
		for (TActorIterator<AURFreeRoamWorld> It(World); It; ++It)
		{
			return *It;
		}
	}
	return nullptr;
}

float AURFreeRoamWorld::GetCityHalfSize() const
{
	return GetSpan() * 0.5f;
}

void AURFreeRoamWorld::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Generate();	// editor preview (highway and coins are spawned at runtime)
}

void AURFreeRoamWorld::BeginPlay()
{
	Super::BeginPlay();

	Generate();
	BuildDecor();
	BuildStuntPark();
	SpawnHighway();
	SpawnCoins();

	UE_LOG(LogUltimateRacingV2, Log, TEXT("FreeRoam: city %.0f m, highway %.1f km loop, %d/%d coins remaining"),
		GetSpan() / 100.0f, Highway ? Highway->GetTrackLength() / 100000.0f : 0.0f, GetNumCoinsRemaining(), GetNumCoinsTotal());
}

void AURFreeRoamWorld::Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color)
{
	if (!BaseMaterial)
	{
		return;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	MID->SetVectorParameterValue(TEXT("Color"), Color);
	Mesh->SetMaterial(0, MID);
}

UInstancedStaticMeshComponent* AURFreeRoamWorld::GetBuildingISM(int32 Palette)
{
	// maps saved with an older, shorter palette keep their serialized component list: extra colours are created on demand
	if (Buildings.IsValidIndex(Palette) && Buildings[Palette])
	{
		return Buildings[Palette];
	}
	return GetDecorISM(FString::Printf(TEXT("Building%d"), Palette), CubeMesh, URWorld::BuildingColors[Palette % URWorld::NumBuildingColors], true, 0.0f, true);
}

UInstancedStaticMeshComponent* AURFreeRoamWorld::GetDecorISM(const FString& Key, UStaticMesh* Mesh, const FLinearColor& Color, bool bCollision, float CullDistance, bool bShadows)
{
	if (TObjectPtr<UInstancedStaticMeshComponent>* Found = DecorISMs.Find(Key))
	{
		if (IsValid(*Found))
		{
			return *Found;
		}
	}

	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Decor_%s"), *Key), RF_Transient | RF_TextExportTransient);
	ISM->SetupAttachment(GetRootComponent());
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetStaticMesh(Mesh);
	ISM->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	ISM->SetCastShadow(bShadows);
	if (CullDistance > 0.0f)
	{
		ISM->SetCullDistances(0, CullDistance);
	}
	ISM->RegisterComponent();
	Paint(ISM, Color);
	DecorISMs.Add(Key, ISM);
	return ISM;
}

void AURFreeRoamWorld::Generate()
{
	if (!CubeMesh || !CylinderMesh || !ConeMesh || !SphereMesh)
	{
		return;
	}

	FRandomStream Random(Seed);
	ParkBlocks.Reset();
	BuildingBoxes.Reset();
	for (const TPair<FString, TObjectPtr<UInstancedStaticMeshComponent>>& Pair : DecorISMs)
	{
		if (IsValid(Pair.Value))
		{
			Pair.Value->ClearInstances();
		}
	}

	BuildGroundAndCity();
	BuildBuildings(Random);
	BuildStreetDetails();
	BuildAccessRoads();
	BuildCountryside(Random);
	PlanCoins(Random);

	bGenerated = true;
}

void AURFreeRoamWorld::BuildGroundAndCity()
{
	using namespace URWorld;

	Ground->SetStaticMesh(CubeMesh);
	Ground->SetRelativeScale3D(FVector(GroundHalfSize * 2.0f / 100.0f, GroundHalfSize * 2.0f / 100.0f, 1.0f));
	Ground->SetRelativeLocation(FVector(0, 0, -50.0f));
	Paint(Ground, FLinearColor(0.06f, 0.15f, 0.035f));

	const float Span = GetSpan();
	CityAsphalt->SetStaticMesh(CubeMesh);
	CityAsphalt->SetRelativeScale3D(FVector(Span / 100.0f, Span / 100.0f, 0.06f));
	CityAsphalt->SetRelativeLocation(FVector(0, 0, AsphaltTop - 3.0f));
	Paint(CityAsphalt, FLinearColor(0.03f, 0.031f, 0.034f));

	for (UInstancedStaticMeshComponent* ISM : { Sidewalks.Get(), Parks.Get(), RoadStrips.Get(), LaneMarks.Get(), StreetLights.Get(), Roofs.Get() })
	{
		ISM->ClearInstances();
		ISM->SetStaticMesh(CubeMesh);
	}
	StreetLights->SetStaticMesh(CylinderMesh);
	Paint(Sidewalks, FLinearColor(0.30f, 0.27f, 0.24f));
	Paint(Parks, FLinearColor(0.06f, 0.26f, 0.04f));
	Paint(RoadStrips, FLinearColor(0.03f, 0.031f, 0.034f));
	Paint(LaneMarks, FLinearColor(0.85f, 0.75f, 0.2f));
	Paint(StreetLights, FLinearColor(0.05f, 0.12f, 0.08f));
	Paint(Roofs, FLinearColor(0.12f, 0.12f, 0.13f));
}

void AURFreeRoamWorld::BuildBuildings(FRandomStream& Random)
{
	using namespace URWorld;

	for (int32 Index = 0; Index < Buildings.Num(); ++Index)
	{
		Buildings[Index]->ClearInstances();
		Buildings[Index]->SetStaticMesh(CubeMesh);
		Paint(Buildings[Index], BuildingColors[Index % NumBuildingColors]);
	}

	const float HalfSpan = GetSpan() * 0.5f;
	const float SidewalkHeight = SidewalkTop - AsphaltTop;

	for (int32 BX = 0; BX < BlocksPerSide; ++BX)
	{
		for (int32 BY = 0; BY < BlocksPerSide; ++BY)
		{
			const FVector2D Min(StreetCentre(BX) + StreetWidth * 0.5f, StreetCentre(BY) + StreetWidth * 0.5f);
			const FVector2D Centre = Min + FVector2D(BlockSize * 0.5f, BlockSize * 0.5f);

			// raised kerb / sidewalk slab under every block
			Sidewalks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Centre, AsphaltTop + SidewalkHeight * 0.5f),
				FVector(BlockSize / 100.0f, BlockSize / 100.0f, SidewalkHeight / 100.0f)), false);

			// downtown: taller buildings near the centre
			const float Downtown = 1.0f - FMath::Clamp(Centre.Size() / HalfSpan, 0.0f, 1.0f);

			// ~1 in 9 blocks is a park
			if (Random.FRand() < 0.11f && FMath::Abs(BX - BlocksPerSide / 2) + FMath::Abs(BY - BlocksPerSide / 2) > 0)
			{
				const float Inset = 400.0f;
				Parks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Centre, SidewalkTop + 2.0f),
					FVector((BlockSize - Inset * 2.0f) / 100.0f, (BlockSize - Inset * 2.0f) / 100.0f, 0.04f)), false);
				ParkBlocks.Add(FBox2D(Min + FVector2D(Inset, Inset), Min + FVector2D(BlockSize - Inset, BlockSize - Inset)));
				continue;
			}

			// split into 1, 2 or 4 lots
			const int32 Split = Random.RandRange(0, 2);
			const int32 LotsX = Split == 0 ? 1 : 2;
			const int32 LotsY = Split == 2 ? 2 : 1;
			const float Setback = 450.0f;
			const float Gap = 300.0f;
			const float Usable = BlockSize - Setback * 2.0f;
			const float LotW = (Usable - Gap * (LotsX - 1)) / LotsX;
			const float LotD = (Usable - Gap * (LotsY - 1)) / LotsY;

			for (int32 LX = 0; LX < LotsX; ++LX)
			{
				for (int32 LY = 0; LY < LotsY; ++LY)
				{
					const FVector2D LotCentre(Min.X + Setback + LotW * 0.5f + LX * (LotW + Gap), Min.Y + Setback + LotD * 0.5f + LY * (LotD + Gap));
					const float Height = Random.FRandRange(1200.0f, 3200.0f) + FMath::Square(Downtown) * Random.FRandRange(3000.0f, 14000.0f);
					const float W = LotW * Random.FRandRange(0.8f, 1.0f);
					const float D = LotD * Random.FRandRange(0.8f, 1.0f);
					const int32 Palette = Random.RandRange(0, NumBuildingColors - 1);

					GetBuildingISM(Palette)->AddInstance(FTransform(FRotator::ZeroRotator, FVector(LotCentre, SidewalkTop + Height * 0.5f),
						FVector(W / 100.0f, D / 100.0f, Height / 100.0f)), false);
					BuildingBoxes.Add(FBox(FVector(LotCentre.X - W * 0.5f, LotCentre.Y - D * 0.5f, SidewalkTop), FVector(LotCentre.X + W * 0.5f, LotCentre.Y + D * 0.5f, SidewalkTop + Height)));

					// set-back upper tier on tall towers
					if (Height > 6000.0f && Random.FRand() < 0.6f)
					{
						const float TierHeight = Height * Random.FRandRange(0.15f, 0.35f);
						GetBuildingISM((Palette + 1) % NumBuildingColors)->AddInstance(FTransform(FRotator::ZeroRotator,
							FVector(LotCentre, SidewalkTop + Height + TierHeight * 0.5f), FVector(W * 0.6f / 100.0f, D * 0.6f / 100.0f, TierHeight / 100.0f)), false);
					}

					// rooftop plant
					if (Random.FRand() < 0.7f)
					{
						Roofs->AddInstance(FTransform(FRotator::ZeroRotator, FVector(LotCentre + FVector2D(W * 0.15f, -D * 0.1f), SidewalkTop + Height + 150.0f),
							FVector(W * 0.25f / 100.0f, D * 0.3f / 100.0f, 3.0f)), false);
					}
				}
			}
		}
	}
}

void AURFreeRoamWorld::BuildStreetDetails()
{
	using namespace URWorld;

	const float HalfSpan = GetSpan() * 0.5f;
	const float DashLength = 300.0f;
	const float DashPeriod = 900.0f;
	const float LightSpacing = 4000.0f;

	for (int32 Line = 0; Line <= BlocksPerSide; ++Line)
	{
		const float C = StreetCentre(Line);

		for (float T = -HalfSpan; T < HalfSpan; T += DashPeriod)
		{
			// no markings inside intersections
			bool bInJunction = false;
			for (int32 Cross = 0; Cross <= BlocksPerSide; ++Cross)
			{
				if (FMath::Abs(T + DashLength * 0.5f - StreetCentre(Cross)) < StreetWidth * 0.5f + DashLength)
				{
					bInJunction = true;
					break;
				}
			}
			if (bInJunction)
			{
				continue;
			}

			const FVector Scale(DashLength / 100.0f, 0.15f, 0.01f);
			LaneMarks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(T + DashLength * 0.5f, C, AsphaltTop + 0.6f), Scale), false);	// streets along X
			LaneMarks->AddInstance(FTransform(FRotator(0, 90, 0), FVector(C, T + DashLength * 0.5f, AsphaltTop + 0.6f), Scale), false);		// streets along Y
		}
	}

	// street lights along the sidewalk edges of every block
	for (int32 BX = 0; BX < BlocksPerSide; ++BX)
	{
		for (int32 BY = 0; BY < BlocksPerSide; ++BY)
		{
			const FVector2D Min(StreetCentre(BX) + StreetWidth * 0.5f, StreetCentre(BY) + StreetWidth * 0.5f);
			for (float T = 600.0f; T < BlockSize - 300.0f; T += LightSpacing)
			{
				const FVector Scale(0.25f, 0.25f, 8.0f);
				const float Z = SidewalkTop + 400.0f;
				StreetLights->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Min.X + T, Min.Y + 150.0f, Z), Scale), false);
				StreetLights->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Min.X + T, Min.Y + BlockSize - 150.0f, Z), Scale), false);
			}
		}
	}
}

void AURFreeRoamWorld::BuildAccessRoads()
{
	using namespace URWorld;

	const float HalfSpan = GetSpan() * 0.5f;
	const float Inner = HighwayHalfSize - HighwayWidth * 0.5f + 300.0f;	// overlap the highway edge slightly
	const float Length = Inner - HalfSpan;
	const float Mid = StreetCentre(BlocksPerSide / 2);
	const float Thickness = 6.0f;

	for (const float Sign : { -1.0f, 1.0f })
	{
		const float CentreOut = Sign * (HalfSpan + Length * 0.5f);
		RoadStrips->AddInstance(FTransform(FRotator::ZeroRotator, FVector(CentreOut, Mid, AsphaltTop - Thickness * 0.5f), FVector(Length / 100.0f, StreetWidth / 100.0f, Thickness / 100.0f)), false);
		RoadStrips->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Mid, CentreOut, AsphaltTop - Thickness * 0.5f), FVector(StreetWidth / 100.0f, Length / 100.0f, Thickness / 100.0f)), false);

		for (float T = 0.0f; T < Length - 300.0f; T += 900.0f)
		{
			const float P = Sign * (HalfSpan + T + 150.0f);
			LaneMarks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(P, Mid, AsphaltTop + 0.6f), FVector(3.0f, 0.15f, 0.01f)), false);
			LaneMarks->AddInstance(FTransform(FRotator(0, 90, 0), FVector(Mid, P, AsphaltTop + 0.6f), FVector(3.0f, 0.15f, 0.01f)), false);
		}
	}
}

void AURFreeRoamWorld::BuildCountryside(FRandomStream& Random)
{
	using namespace URWorld;

	TreeTrunks->ClearInstances();
	TreeCrowns->ClearInstances();
	Mountains->ClearInstances();
	TreeTrunks->SetStaticMesh(CylinderMesh);
	TreeCrowns->SetStaticMesh(ConeMesh);
	Mountains->SetStaticMesh(ConeMesh);
	Paint(TreeTrunks, FLinearColor(0.12f, 0.07f, 0.03f));
	Paint(TreeCrowns, TreeColors[0]);
	Paint(Mountains, FLinearColor(0.09f, 0.13f, 0.05f));

	const float HalfSpan = GetSpan() * 0.5f;
	const float Mid = StreetCentre(BlocksPerSide / 2);
	const float Clear = HighwayWidth;

	auto IsBlocked = [&](const FVector2D& P)
	{
		const float Box = FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y));
		if (Box < HalfSpan + 1500.0f)                        return true;	// city
		if (FMath::Abs(Box - HighwayHalfSize) < Clear + 800.0f) return true;	// highway corridor (+ corner rounding margin)
		if (Box < HighwayHalfSize && (FMath::Abs(P.Y - Mid) < StreetWidth || FMath::Abs(P.X - Mid) < StreetWidth)) return true;	// access roads
		return false;
	};

	FRandomStream Extra(Seed + 3);	// new detail draws from its own stream so the coin layout stays the same
	int32 Placed = 0;
	for (int32 Attempt = 0; Attempt < NumTrees * 4 && Placed < NumTrees; ++Attempt)
	{
		const FVector2D P(Random.FRandRange(-250000.0f, 250000.0f), Random.FRandRange(-250000.0f, 250000.0f));
		if (IsBlocked(P))
		{
			continue;
		}
		const float Scale = Random.FRandRange(0.7f, 1.5f);
		TreeTrunks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(P, 150.0f * Scale), FVector(0.4f * Scale, 0.4f * Scale, 3.0f * Scale)), false);
		AddTreeCrown(Extra, FVector(P, 0.0f), Scale);
		++Placed;
	}

	// distant mountain range (backdrop) on a ring 3.2 - 4.6 km out
	for (int32 Index = 0; Index < 48; ++Index)
	{
		const float Angle = Index * (360.0f / 48.0f) + Random.FRandRange(-3.0f, 3.0f);
		const float Distance = Random.FRandRange(320000.0f, 460000.0f);
		const FVector2D P = FVector2D(FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle))) * Distance;
		const float Radius = Random.FRandRange(60000.0f, 140000.0f);
		const float Height = Random.FRandRange(30000.0f, 95000.0f);
		const FRotator Yaw(0, Random.FRandRange(0.0f, 360.0f), 0);
		const FVector Scale(Radius * 2.0f / 100.0f, Radius * 1.6f / 100.0f, Height / 100.0f);
		Mountains->AddInstance(FTransform(Yaw, FVector(P, Height * 0.5f - 200.0f), Scale), false);

		// snow cap on the taller peaks: a similar cone sharing the apex, slightly fatter so it sits on the slope
		if (Height > 55000.0f)
		{
			const float Cap = Extra.FRandRange(0.22f, 0.34f);
			const float Apex = Height - 200.0f;
			GetDecorISM(TEXT("SnowCaps"), ConeMesh, FLinearColor(0.85f, 0.88f, 0.92f), false, 0.0f, true)->AddInstance(
				FTransform(Yaw, FVector(P, Apex - Height * Cap * 0.5f + 150.0f), FVector(Scale.X * Cap * 1.04f, Scale.Y * Cap * 1.04f, Scale.Z * Cap)), false);
		}
		// green foothills in front of the range
		const FVector2D Foot = P * Extra.FRandRange(0.9f, 0.97f);	// in front of the range, outside the drivable countryside
		const float FootHeight = Extra.FRandRange(8000.0f, 18000.0f);
		GetDecorISM(TEXT("Hills"), SphereMesh, FLinearColor(0.06f, 0.17f, 0.04f), true, 0.0f, true)->AddInstance(
			FTransform(Yaw, FVector(Foot, -FootHeight * 0.2f), FVector(Radius * 0.8f / 100.0f, Radius * 0.6f / 100.0f, FootHeight / 100.0f)), false);
	}

	// coloured fields and flower meadows between the city and the mountains
	for (int32 Attempt = 0, Fields = 0; Attempt < 900 && Fields < 160; ++Attempt)
	{
		const FVector2D P(Extra.FRandRange(-260000.0f, 260000.0f), Extra.FRandRange(-260000.0f, 260000.0f));
		const FVector2D Size(Extra.FRandRange(6000.0f, 18000.0f), Extra.FRandRange(5000.0f, 14000.0f));
		bool bBlocked = false;
		for (const FVector2D& Corner : { P + Size * 0.5f, P - Size * 0.5f, P + FVector2D(Size.X, -Size.Y) * 0.5f, P + FVector2D(-Size.X, Size.Y) * 0.5f, P })
		{
			bBlocked |= IsBlocked(Corner);
		}
		if (bBlocked)
		{
			continue;
		}
		const int32 Colour = Extra.RandRange(0, NumFieldColors - 1);
		GetDecorISM(FString::Printf(TEXT("Field%d"), Colour), CubeMesh, FieldColors[Colour], false, 0.0f, false)->AddInstance(
			FTransform(FRotator(0, Extra.FRandRange(-20.0f, 20.0f), 0), FVector(P, 1.0f), FVector(Size.X / 100.0f, Size.Y / 100.0f, 0.02f)), false);
		++Fields;
	}
}

void AURFreeRoamWorld::AddTreeCrown(FRandomStream& Random, const FVector& Base, float Scale)
{
	using namespace URWorld;

	// mixed woodland: conifers (cones) and broadleaf trees (spheres) in greens with some autumn colour
	const bool bBroadleaf = Random.FRand() < 0.55f;
	const float Roll = Random.FRand();
	const int32 Colour = Roll < 0.62f ? Random.RandRange(0, 2) : Random.RandRange(3, NumTreeColors - 1);
	if (bBroadleaf)
	{
		const float Radius = Random.FRandRange(260.0f, 380.0f) * Scale;
		GetDecorISM(FString::Printf(TEXT("TreeRound%d"), Colour), SphereMesh, TreeColors[Colour], false, 120000.0f, true)->AddInstance(
			FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, 300.0f * Scale + Radius * 0.8f), FVector(Radius / 50.0f, Radius / 50.0f, Radius * 0.9f / 50.0f)), false);
	}
	else if (Colour == 0)
	{
		TreeCrowns->AddInstance(FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, 650.0f * Scale), FVector(4.0f * Scale, 4.0f * Scale, 7.0f * Scale)), false);
	}
	else
	{
		GetDecorISM(FString::Printf(TEXT("TreeCone%d"), FMath::Min(Colour, 2)), ConeMesh, TreeColors[FMath::Min(Colour, 2)], false, 120000.0f, true)->AddInstance(
			FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, 650.0f * Scale), FVector(4.0f * Scale, 4.0f * Scale, 7.0f * Scale)), false);
	}
}

void AURFreeRoamWorld::BuildDecor()
{
	using namespace URWorld;

	FRandomStream Random(Seed + 7);

	// facades: dark glass window bands every floor, a bright shop awning at street level
	UInstancedStaticMeshComponent* Windows = GetDecorISM(TEXT("Windows"), CubeMesh, FLinearColor(0.012f, 0.02f, 0.035f), false, 0.0f, false);
	UInstancedStaticMeshComponent* Frames = GetDecorISM(TEXT("Frames"), CubeMesh, FLinearColor(0.7f, 0.68f, 0.62f), false, 60000.0f, false);
	for (const FBox& Box : BuildingBoxes)
	{
		const FVector Size = Box.GetSize();
		const FVector2D Centre(Box.GetCenter());
		const float Floor = 380.0f;
		const float Glass = Random.FRandRange(110.0f, 150.0f);
		for (float Z = Box.Min.Z + 600.0f; Z < Box.Max.Z - 250.0f; Z += Floor)
		{
			Windows->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Centre, Z), FVector((Size.X + 12.0f) / 100.0f, (Size.Y + 12.0f) / 100.0f, Glass / 100.0f)), false);
		}
		// roof parapet
		Frames->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Centre, Box.Max.Z + 40.0f), FVector((Size.X + 30.0f) / 100.0f, (Size.Y + 30.0f) / 100.0f, 0.8f)), false);

		// street-level shop awnings on the long sides
		const int32 Accent = Random.RandRange(0, NumAccentColors - 1);
		UInstancedStaticMeshComponent* Awnings = GetDecorISM(FString::Printf(TEXT("Awning%d"), Accent), CubeMesh, AccentColors[Accent], false, 50000.0f, true);
		const float AwningZ = Box.Min.Z + 380.0f;
		for (const float Side : { -1.0f, 1.0f })
		{
			Awnings->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Centre.X, Centre.Y + Side * (Size.Y * 0.5f + 90.0f), AwningZ),
				FVector(Size.X * 0.8f / 100.0f, 1.8f, 0.25f)), false);
			Awnings->AddInstance(FTransform(FRotator::ZeroRotator, FVector(Centre.X + Side * (Size.X * 0.5f + 90.0f), Centre.Y, AwningZ),
				FVector(1.8f, Size.Y * 0.8f / 100.0f, 0.25f)), false);
		}
	}

	// parks: lawn trees and flower beds
	for (const FBox2D& Park : ParkBlocks)
	{
		const FVector2D Size = Park.GetSize();
		for (int32 Index = 0; Index < 14; ++Index)
		{
			const FVector2D P(Random.FRandRange(Park.Min.X + 400.0f, Park.Max.X - 400.0f), Random.FRandRange(Park.Min.Y + 400.0f, Park.Max.Y - 400.0f));
			const float Scale = Random.FRandRange(0.6f, 1.0f);
			TreeTrunks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(P, SidewalkTop + 150.0f * Scale), FVector(0.4f * Scale, 0.4f * Scale, 3.0f * Scale)), false);
			AddTreeCrown(Random, FVector(P, SidewalkTop), Scale);
		}
		for (int32 Index = 0; Index < 10; ++Index)
		{
			const FVector2D P(Random.FRandRange(Park.Min.X + 300.0f, Park.Max.X - 300.0f), Random.FRandRange(Park.Min.Y + 300.0f, Park.Max.Y - 300.0f));
			const int32 Accent = Random.RandRange(0, NumAccentColors - 1);
			GetDecorISM(FString::Printf(TEXT("Flowers%d"), Accent), CubeMesh, AccentColors[Accent], false, 40000.0f, false)->AddInstance(
				FTransform(FRotator(0, Random.FRandRange(0.0f, 90.0f), 0), FVector(P, SidewalkTop + 8.0f), FVector(Random.FRandRange(3.0f, 7.0f), Random.FRandRange(1.5f, 3.0f), 0.15f)), false);
		}
		(void)Size;
	}

	// street trees in planters along every block
	for (int32 BX = 0; BX < BlocksPerSide; ++BX)
	{
		for (int32 BY = 0; BY < BlocksPerSide; ++BY)
		{
			const FVector2D Min(StreetCentre(BX) + StreetWidth * 0.5f, StreetCentre(BY) + StreetWidth * 0.5f);
			for (float T = 2600.0f; T < BlockSize - 1000.0f; T += 4000.0f)
			{
				for (const FVector2D& P : { FVector2D(Min.X + T, Min.Y + 260.0f), FVector2D(Min.X + T, Min.Y + BlockSize - 260.0f),
					FVector2D(Min.X + 260.0f, Min.Y + T), FVector2D(Min.X + BlockSize - 260.0f, Min.Y + T) })
				{
					const float Scale = Random.FRandRange(0.45f, 0.6f);
					TreeTrunks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(P, SidewalkTop + 150.0f * Scale), FVector(0.35f * Scale, 0.35f * Scale, 3.0f * Scale)), false);
					const int32 Colour = Random.RandRange(0, 2);
					const float Radius = 230.0f * Scale * 1.6f;
					GetDecorISM(FString::Printf(TEXT("TreeRound%d"), Colour), SphereMesh, TreeColors[Colour], false, 120000.0f, true)->AddInstance(
						FTransform(FRotator::ZeroRotator, FVector(P, SidewalkTop + 300.0f * Scale + Radius * 0.8f), FVector(Radius / 50.0f, Radius / 50.0f, Radius * 0.9f / 50.0f)), false);
				}
			}
		}
	}
}

void AURFreeRoamWorld::GetBlockRects(TArray<FBox2D>& OutBlocks) const
{
	OutBlocks.Reset();
	const FTransform& Transform = GetActorTransform();
	for (int32 BX = 0; BX < BlocksPerSide; ++BX)
	{
		for (int32 BY = 0; BY < BlocksPerSide; ++BY)
		{
			const FVector2D Min(StreetCentre(BX) + StreetWidth * 0.5f, StreetCentre(BY) + StreetWidth * 0.5f);
			const FVector WorldMin = Transform.TransformPosition(FVector(Min, 0.0f));
			OutBlocks.Add(FBox2D(FVector2D(WorldMin), FVector2D(WorldMin) + FVector2D(BlockSize, BlockSize)));
		}
	}
}

float AURFreeRoamWorld::GetSidewalkHeight() const
{
	return GetActorLocation().Z + URWorld::SidewalkTop;
}

void AURFreeRoamWorld::PlanCoins(FRandomStream& Random)
{
	using namespace URWorld;

	CoinLocations.Reset();
	const float Pitch = BlockSize + StreetWidth;
	const float Z = AsphaltTop + 130.0f;

	// city streets: mid-block, alternating lanes
	for (int32 Index = 0; Index < 34; ++Index)
	{
		const int32 Line = Random.RandRange(0, BlocksPerSide);
		const int32 Block = Random.RandRange(0, BlocksPerSide - 1);
		const float Along = StreetCentre(Block) + Pitch * 0.5f;
		const float Lane = (Random.FRand() < 0.5f ? -1.0f : 1.0f) * StreetWidth * 0.25f;
		const FVector Location = Random.FRand() < 0.5f
			? FVector(Along, StreetCentre(Line) + Lane, Z)
			: FVector(StreetCentre(Line) + Lane, Along, Z);

		// keep coins apart
		bool bTooClose = false;
		for (const FVector& Existing : CoinLocations)
		{
			bTooClose |= FVector::DistSquared(Existing, Location) < FMath::Square(3000.0f);
		}
		if (!bTooClose)
		{
			CoinLocations.Add(Location);
		}
	}

	// parks
	for (const FBox2D& Park : ParkBlocks)
	{
		CoinLocations.Add(FVector(Park.GetCenter(), SidewalkTop + 130.0f));
	}

	// access roads (one each, near the highway)
	const float Mid = StreetCentre(BlocksPerSide / 2);
	const float Out = HighwayHalfSize - 12000.0f;
	CoinLocations.Add(FVector(Out, Mid, Z));
	CoinLocations.Add(FVector(-Out, Mid, Z));
	CoinLocations.Add(FVector(Mid, Out, Z));
	CoinLocations.Add(FVector(Mid, -Out, Z));

	// highway: evenly spread, computed when the highway exists (see SpawnCoins)
}

void AURFreeRoamWorld::SpawnHighway()
{
	if (Highway)
	{
		return;
	}

	// rounded square around the city
	const float H = HighwayHalfSize;
	const float R = 26000.0f;
	TArray<FVector> Points;
	const FVector2D Corners[] = { FVector2D(H - R, H - R), FVector2D(-(H - R), H - R), FVector2D(-(H - R), -(H - R)), FVector2D(H - R, -(H - R)) };
	const float StartAngles[] = { 0.0f, 90.0f, 180.0f, 270.0f };
	for (int32 Corner = 0; Corner < 4; ++Corner)
	{
		for (int32 Step = 0; Step <= 3; ++Step)
		{
			const float Angle = FMath::DegreesToRadians(StartAngles[Corner] + Step * 30.0f);
			Points.Add(FVector(Corners[Corner].X + FMath::Cos(Angle) * R, Corners[Corner].Y + FMath::Sin(Angle) * R, 0.0f));
		}
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true;
	Highway = GetWorld()->SpawnActor<AURRaceTrack>(AURRaceTrack::StaticClass(), GetActorTransform(), Params);
	if (Highway)
	{
		Highway->FinishSpawning(GetActorTransform());
		Highway->ConfigureLayout(TEXT("Ring Highway"), Points, HighwayWidth, 300.0f, false, false, false);
	}
}

void AURFreeRoamWorld::SpawnCoins()
{
	for (AURCoinPickup* Coin : Coins)
	{
		if (IsValid(Coin))
		{
			Coin->Destroy();
		}
	}
	Coins.Reset();

	// highway coins every ~10% of the loop, alternating lanes
	if (Highway && Highway->GetTrackLength() > 0.0f)
	{
		const int32 NumHighwayCoins = 12;
		for (int32 Index = 0; Index < NumHighwayCoins; ++Index)
		{
			const float Distance = Highway->GetTrackLength() * (Index + 0.5f) / NumHighwayCoins;
			const float Lane = (Index % 2 == 0 ? 1.0f : -1.0f) * HighwayWidth * 0.25f;
			CoinLocations.Add(Highway->GetLocationAtDistance(Distance) + Highway->GetRightAtDistance(Distance) * Lane + FVector(0, 0, 140.0f));
		}
	}

	const FTransform WorldTransform = GetActorTransform();
	for (int32 Index = 0; Index < CoinLocations.Num(); ++Index)
	{
		// highway locations are already world space; city ones are local
		const bool bHighwayCoin = Index >= CoinLocations.Num() - (Highway ? 12 : 0);
		const FVector Location = bHighwayCoin ? CoinLocations[Index] : WorldTransform.TransformPosition(CoinLocations[Index]);

		AURCoinPickup* Coin = GetWorld()->SpawnActorDeferred<AURCoinPickup>(AURCoinPickup::StaticClass(), FTransform(Location));
		if (!Coin)
		{
			continue;
		}
		Coin->CoinId = FName(*FString::Printf(TEXT("FreeRoam_%02d"), Index));
		Coin->Value = FUREconomy::WorldCoinValue;
		Coin->FinishSpawning(FTransform(Location));
		if (IsValid(Coin))	// destroys itself in BeginPlay when already collected
		{
			Coins.Add(Coin);
		}
	}
}

bool AURFreeRoamWorld::GetAnyCoinLocation(FVector& OutLocation) const
{
	for (const AURCoinPickup* Coin : Coins)
	{
		if (IsValid(Coin))
		{
			OutLocation = Coin->GetActorLocation();
			return true;
		}
	}
	return false;
}

int32 AURFreeRoamWorld::GetNumCoinsRemaining() const
{
	int32 Count = 0;
	for (const AURCoinPickup* Coin : Coins)
	{
		Count += IsValid(Coin) ? 1 : 0;
	}
	return Count;
}

FTransform AURFreeRoamWorld::GetSpawnTransform() const
{
	const float Pitch = BlockSize + StreetWidth;
	const float Street = StreetCentre(BlocksPerSide / 2);
	const FVector Local(StreetCentre(BlocksPerSide / 2) + Pitch * 0.5f, Street + StreetWidth * 0.25f, URWorld::AsphaltTop + 60.0f);
	return FTransform(GetActorRotation(), GetActorTransform().TransformPosition(Local));
}

void AURFreeRoamWorld::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	CoinCheckTimer -= DeltaSeconds;
	if (CoinCheckTimer > 0.0f)
	{
		return;
	}
	CoinCheckTimer = 0.05f;

	// coins are collected by the local player's car
	const APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}

	const FVector CarLocation = Pawn->GetActorLocation();
	for (int32 Index = Coins.Num() - 1; Index >= 0; --Index)
	{
		AURCoinPickup* Coin = Coins[Index];
		if (!IsValid(Coin))
		{
			Coins.RemoveAtSwap(Index);
			continue;
		}
		if (FVector::DistSquared(Coin->GetActorLocation(), CarLocation) < FMath::Square(Coin->Radius))
		{
			Coin->Collect(this);
			Coins.RemoveAtSwap(Index);
		}
	}
}

// ------------------------------------------------------------------------------------------------
// stunt park
// ------------------------------------------------------------------------------------------------

void AURFreeRoamWorld::ClearArea(const FBox2D& Area)
{
	auto ClearISM = [&Area](UInstancedStaticMeshComponent* ISM, float Margin)
	{
		if (!ISM)
		{
			return;
		}
		const FBox2D Grown(Area.Min - FVector2D(Margin), Area.Max + FVector2D(Margin));
		TArray<int32> Remove;
		for (int32 Index = 0; Index < ISM->GetInstanceCount(); ++Index)
		{
			FTransform Transform;
			ISM->GetInstanceTransform(Index, Transform, false);
			if (Grown.IsInside(FVector2D(Transform.GetLocation())))
			{
				Remove.Add(Index);
			}
		}
		if (Remove.Num() > 0)
		{
			ISM->RemoveInstances(Remove);
		}
	};

	ClearISM(TreeTrunks, 800.0f);
	ClearISM(TreeCrowns, 800.0f);
	for (const TPair<FString, TObjectPtr<UInstancedStaticMeshComponent>>& Pair : DecorISMs)
	{
		if (Pair.Key.StartsWith(TEXT("Tree")))
		{
			ClearISM(Pair.Value, 800.0f);
		}
		else if (Pair.Key.StartsWith(TEXT("Field")))
		{
			ClearISM(Pair.Value, 9000.0f);	// fields are up to 180 m wide
		}
	}
}

FVector AURFreeRoamWorld::AddSlab(const FString& Key, const FLinearColor& Color, const FVector2D& Start, float Yaw, float Pitch, float Roll,
	float Length, float Width, float StartHeight, float Thickness)
{
	const FRotator Rotation(Pitch, Yaw, Roll);
	const FVector Along = Rotation.RotateVector(FVector::ForwardVector);	// along the slope
	const FVector Normal = Rotation.RotateVector(FVector::UpVector);
	const FVector StartTop(Start, StartHeight);
	const FVector TopCentre = StartTop + Along * (Length * 0.5f);
	const FVector Centre = TopCentre - Normal * (Thickness * 0.5f);
	GetDecorISM(Key, CubeMesh, Color, true, 0.0f, true)->AddInstance(
		FTransform(Rotation, Centre, FVector(Length / 100.0f, Width / 100.0f, Thickness / 100.0f)), false);
	return StartTop + Along * Length;
}

void AURFreeRoamWorld::AddBlock(const FString& Key, const FLinearColor& Color, const FVector& Centre, const FVector& Size, float Yaw)
{
	GetDecorISM(Key, CubeMesh, Color, true, 0.0f, true)->AddInstance(FTransform(FRotator(0.0f, Yaw, 0.0f), Centre, Size / 100.0f), false);
}

FBox2D AURFreeRoamWorld::GetStuntParkArea() const
{
	const FVector Min = GetActorTransform().TransformPosition(FVector(URWorld::StuntPark.Min, 0.0f));
	const FVector Max = GetActorTransform().TransformPosition(FVector(URWorld::StuntPark.Max, 0.0f));
	return FBox2D(FVector2D(FMath::Min(Min.X, Max.X), FMath::Min(Min.Y, Max.Y)), FVector2D(FMath::Max(Min.X, Max.X), FMath::Max(Min.Y, Max.Y)));
}

FTransform AURFreeRoamWorld::GetStuntRunUp(EStuntFeature Feature, float RunUpDistance) const
{
	using namespace URWorld;
	// where each feature starts (local) and the driving direction
	FVector2D Start(0.0f, 0.0f);
	float Yaw = 0.0f;
	switch (Feature)
	{
	case EStuntFeature::SmallKicker:   Start = FVector2D(50000.0f, LaneKickers); break;
	case EStuntFeature::MediumKicker:  Start = FVector2D(58000.0f, LaneKickers); break;
	case EStuntFeature::BigKicker:     Start = FVector2D(67000.0f, LaneKickers); break;
	case EStuntFeature::MegaJump:      Start = FVector2D(52000.0f, LaneMega); break;
	case EStuntFeature::QuarterPipe:   Start = FVector2D(79000.0f, LanePipes); break;
	case EStuntFeature::BarrelRoll:    Start = FVector2D(54400.0f, LaneRoll); break;
	case EStuntFeature::Rollercoaster: Start = FVector2D(62000.0f, LaneRoll); break;
	case EStuntFeature::HumpRoad:      Start = FVector2D(StreetCentre(BlocksPerSide / 2), -42000.0f); Yaw = -90.0f; break;
	}
	const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Yaw)), FMath::Sin(FMath::DegreesToRadians(Yaw)));
	const FVector Local(Start - Dir * RunUpDistance, AsphaltTop + 60.0f);
	return FTransform(GetActorRotation() + FRotator(0.0f, Yaw, 0.0f), GetActorTransform().TransformPosition(Local));
}

void AURFreeRoamWorld::BuildStuntPark()
{
	using namespace URWorld;
	if (!CubeMesh)
	{
		return;
	}

	ClearArea(StuntPark);

	// paved lot (top flush with the access road asphalt)
	const FVector2D Centre = StuntPark.GetCenter();
	const FVector2D Size = StuntPark.GetSize();
	GetDecorISM(TEXT("StuntLot"), CubeMesh, FLinearColor(0.05f, 0.05f, 0.055f), true, 0.0f, false)->AddInstance(
		FTransform(FRotator::ZeroRotator, FVector(Centre, AsphaltTop - 5.0f), FVector(Size.X / 100.0f, Size.Y / 100.0f, 0.1f)), false);
	// a paved link from the east access road down to the lot
	const float RoadY = StreetCentre(BlocksPerSide / 2);
	const float LinkLength = RoadY - StuntPark.Max.Y + 200.0f;
	GetDecorISM(TEXT("StuntLot"), CubeMesh, FLinearColor(0.05f, 0.05f, 0.055f), true, 0.0f, false)->AddInstance(
		FTransform(FRotator::ZeroRotator, FVector(Centre.X, StuntPark.Max.Y + LinkLength * 0.5f - 100.0f, AsphaltTop - 5.0f), FVector(60.0f, LinkLength / 100.0f, 0.1f)), false);

	// lane markings: white guide lines down each lane
	for (const float Lane : { LaneKickers, LaneMega, LanePipes, LaneRoll })
	{
		for (float X = StuntPark.Min.X + 1500.0f; X < StuntPark.Max.X - 1500.0f; X += 1200.0f)
		{
			LaneMarks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(X, Lane + 900.0f, AsphaltTop + 0.6f), FVector(4.0f, 0.25f, 0.01f)), false);
			LaneMarks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(X, Lane - 900.0f, AsphaltTop + 0.6f), FVector(4.0f, 0.25f, 0.01f)), false);
		}
	}

	// ---- lane 1: three kickers of growing size (drive +X) ----
	// a launch ramp: a short half-angle transition (so the suspension isn't slammed) then the main slope, with a back
	// wall that sits just past the lip and below its edge (never in the car's path)
	auto AddRamp = [this](const TCHAR* Key, const FLinearColor& Color, const FVector2D& Start, float Yaw, float Angle, float Length, float Width)
	{
		const FVector Mid = AddSlab(Key, Color, Start, Yaw, Angle * 0.5f, 0.0f, 400.0f, Width, AsphaltTop);
		const FVector Lip = AddSlab(Key, Color, FVector2D(Mid), Yaw, Angle, 0.0f, Length, Width, Mid.Z);
		const FVector Forward = FRotator(0.0f, Yaw, 0.0f).Vector();
		const float WallTop = Lip.Z - 35.0f;
		AddBlock(TEXT("StuntSupport"), Support, FVector(FVector2D(Lip) + FVector2D(Forward) * 40.0f, WallTop * 0.5f), FVector(40.0f, Width, WallTop), Yaw);
		return Lip;
	};

	// lip heights about 1.4 / 2.3 / 3.6 m: launch speed decides the air, not a long climb that bleeds it away
	struct FKicker { float X; float Length; float Angle; const TCHAR* Key; FLinearColor Color; };
	const FKicker Kickers[] = {
		{ 50000.0f,  500.0f, 12.0f, TEXT("RampYellow"), RampYellow },
		{ 58000.0f,  650.0f, 17.0f, TEXT("RampRed"), RampRed },
		{ 67000.0f,  800.0f, 23.0f, TEXT("RampBlue"), RampBlue },
	};
	for (const FKicker& Kicker : Kickers)
	{
		AddRamp(Kicker.Key, Kicker.Color, FVector2D(Kicker.X, LaneKickers), 0.0f, Kicker.Angle, Kicker.Length, 1000.0f);
	}

	// ---- lane 2: mega gap jump - 5 m launch, 22 m gap, long landing ramp ----
	{
		const FVector Top = AddRamp(TEXT("RampRed"), RampRed, FVector2D(52000.0f, LaneMega), 0.0f, 16.0f, 1600.0f, 1400.0f);
		// side rails on the run-up so it reads as a ramp from a distance
		for (const float Side : { -1.0f, 1.0f })
		{
			AddSlab(TEXT("RampWhite"), RampWhite, FVector2D(52000.0f + 400.0f, LaneMega + Side * 720.0f), 0.0f, 16.0f, 0.0f, 1600.0f, 40.0f, AsphaltTop + 60.0f + 400.0f * FMath::Sin(FMath::DegreesToRadians(8.0f)), 120.0f);
		}
		const float LandingStartX = Top.X + 2200.0f;
		const float LandingHeight = Top.Z - 60.0f;
		const float LandingAngle = -9.0f;
		const float LandingLength = (LandingHeight - AsphaltTop) / FMath::Sin(FMath::DegreesToRadians(-LandingAngle));
		AddSlab(TEXT("RampYellow"), RampYellow, FVector2D(LandingStartX, LaneMega), 0.0f, LandingAngle, 0.0f, LandingLength, 1800.0f, LandingHeight);
		// landing deck supports: a front wall facing the gap and a pier well under the slope
		const float FrontTop = LandingHeight - 30.0f;
		AddBlock(TEXT("StuntSupport"), Support, FVector(LandingStartX - 150.0f, LaneMega, FrontTop * 0.5f), FVector(300.0f, 1800.0f, FrontTop), 0.0f);
		AddBlock(TEXT("StuntSupport"), Support, FVector(LandingStartX + LandingLength * 0.4f, LaneMega, LandingHeight * 0.2f), FVector(300.0f, 1600.0f, LandingHeight * 0.4f), 0.0f);
	}

	// ---- lane 3: two quarter pipes facing each other (half-pipe style run) ----
	for (const float Direction : { 1.0f, -1.0f })
	{
		const float StartX = Direction > 0.0f ? 79000.0f : 49000.0f;
		const float Yaw = Direction > 0.0f ? 0.0f : 180.0f;
		FVector Point(StartX, LanePipes, AsphaltTop);
		int32 Segment = 0;
		for (const float Angle : { 10.0f, 24.0f, 40.0f, 56.0f, 70.0f, 80.0f })
		{
			Point = AddSlab(Segment % 2 == 0 ? TEXT("RampBlue") : TEXT("RampWhite"), Segment % 2 == 0 ? RampBlue : RampWhite,
				FVector2D(Point), Yaw, Angle, 0.0f, 420.0f, 1600.0f, Point.Z, 50.0f);
			++Segment;
		}
		// solid back so nothing goes through it
		AddBlock(TEXT("StuntSupport"), Support, FVector(Point.X + Direction * 150.0f, LanePipes, Point.Z * 0.5f), FVector(300.0f, 1600.0f, Point.Z), 0.0f);
	}

	// ---- lane 4: barrel-roll ramp (one side higher), then rollercoaster humps ----
	{
		// one-sided kicker: only the left wheels go up it, so the car leaves the lip rolling (drive along the white centre line)
		const float RollRampY = LaneRoll - 270.0f;
		AddRamp(TEXT("RampRed"), RampRed, FVector2D(54400.0f, RollRampY), 0.0f, 20.0f, 700.0f, 480.0f);
		for (float X = 50000.0f; X < 55000.0f; X += 600.0f)
		{
			LaneMarks->AddInstance(FTransform(FRotator::ZeroRotator, FVector(X, LaneRoll, AsphaltTop + 0.6f), FVector(3.0f, 0.3f, 0.01f)), false);
		}

		float X = 62000.0f;
		for (int32 Hump = 0; Hump < 7; ++Hump)
		{
			const float Angle = 9.0f + (Hump % 3) * 2.0f;
			const FVector Crest = AddSlab(Hump % 2 == 0 ? TEXT("RampYellow") : TEXT("RampBlue"), Hump % 2 == 0 ? RampYellow : RampBlue,
				FVector2D(X, LaneRoll), 0.0f, Angle, 0.0f, 900.0f, 1200.0f, AsphaltTop);
			const FVector End = AddSlab(Hump % 2 == 0 ? TEXT("RampYellow") : TEXT("RampBlue"), Hump % 2 == 0 ? RampYellow : RampBlue,
				FVector2D(Crest), 0.0f, -Angle, 0.0f, 900.0f, 1200.0f, Crest.Z);
			X = End.X + 1100.0f;
		}
	}

	// ---- fun road: rolling humps on the south access road ----
	{
		const float RoadX = StreetCentre(BlocksPerSide / 2);
		for (float Y = -42000.0f; Y > -72000.0f; Y -= 3200.0f)
		{
			const FVector Crest = AddSlab(TEXT("HumpRoad"), FLinearColor(0.06f, 0.06f, 0.065f), FVector2D(RoadX, Y), -90.0f, 7.0f, 0.0f, 1000.0f, StreetWidth, AsphaltTop);
			AddSlab(TEXT("HumpRoad"), FLinearColor(0.06f, 0.06f, 0.065f), FVector2D(Crest), -90.0f, -7.0f, 0.0f, 1000.0f, StreetWidth, Crest.Z);
			// yellow chevrons on the crest
			LaneMarks->AddInstance(FTransform(FRotator(0.0f, 0.0f, 0.0f), FVector(RoadX, Crest.Y, Crest.Z + 2.0f), FVector(StreetWidth / 120.0f, 0.4f, 0.01f)), false);
		}
	}

	// entrance arch with a sign over the link road
	{
		const float ArchY = StuntPark.Max.Y + 600.0f;
		for (const float Side : { -1.0f, 1.0f })
		{
			AddBlock(TEXT("StuntArch"), RampRed, FVector(Centre.X + Side * 3300.0f, ArchY, 600.0f), FVector(120.0f, 120.0f, 1200.0f), 0.0f);
		}
		GetDecorISM(TEXT("StuntArchBeam"), CubeMesh, RampYellow, false, 0.0f, true)->AddInstance(
			FTransform(FRotator::ZeroRotator, FVector(Centre.X, ArchY, 1250.0f), FVector(68.0f, 1.4f, 2.6f)), false);
		if (!StuntSign && GetWorld() && GetWorld()->IsGameWorld())
		{
			StuntSign = NewObject<UTextRenderComponent>(this, TEXT("StuntSign"), RF_Transient);
			StuntSign->SetupAttachment(GetRootComponent());
			StuntSign->SetText(FText::FromString(TEXT("STUNT PARK")));
			StuntSign->SetHorizontalAlignment(EHTA_Center);
			StuntSign->SetVerticalAlignment(EVRTA_TextCenter);
			StuntSign->SetWorldSize(220.0f);
			StuntSign->SetTextRenderColor(FColor(20, 20, 24));
			// faces north, towards cars coming down the link road
			StuntSign->SetRelativeLocationAndRotation(FVector(Centre.X, ArchY + 75.0f, 1250.0f), FRotator(0.0f, 90.0f, 0.0f));
			StuntSign->RegisterComponent();
		}
	}

	UE_LOG(LogUltimateRacingV2, Log, TEXT("FreeRoam: stunt park built (%.0f x %.0f m) with kickers, mega jump, quarter pipes, barrel roll, humps"), Size.X / 100.0f, Size.Y / 100.0f);
}
