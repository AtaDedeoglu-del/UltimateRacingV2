// Ultimate Racing V2 - procedural free-roam world: city district, ring highway, access roads, countryside, coins.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "URFreeRoamWorld.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class AURRaceTrack;
class AURCoinPickup;

/**
 *  Generates an original city district on a street grid (deterministic from Seed), a ring highway around it with
 *  access roads, countryside with trees, a distant mountain range and collectible coins.
 *  All geometry uses instanced engine basic shapes so it is cheap to render and needs no external assets.
 */
UCLASS()
class AURFreeRoamWorld : public AActor
{
	GENERATED_BODY()

public:

	AURFreeRoamWorld();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(CallInEditor, Category = "World")
	void Generate();

	/** Where the player starts (world space) */
	FTransform GetSpawnTransform() const;

	/** Coins placed this session (excludes already collected ones once BeginPlay ran) */
	int32 GetNumCoinsRemaining() const;
	int32 GetNumCoinsTotal() const { return CoinLocations.Num(); }

	/** Location of any coin still in the world (tests, future map markers) */
	bool GetAnyCoinLocation(FVector& OutLocation) const;

	static AURFreeRoamWorld* Find(const UObject* WorldContext);

	/** City layout for the HUD map */
	float GetCityHalfSize() const;
	float GetHighwayHalfSize() const { return HighwayHalfSize; }

	/** City blocks (world space XY) and the sidewalk height, for pedestrians */
	void GetBlockRects(TArray<FBox2D>& OutBlocks) const;
	float GetSidewalkHeight() const;

	/** The highway loop (traffic drives on it) */
	AURRaceTrack* GetHighway() const { return Highway; }

	/** Stunt park: area (world XY) and run-up points in front of its features (world space, facing the feature) */
	FBox2D GetStuntParkArea() const;
	enum class EStuntFeature : uint8 { SmallKicker, MediumKicker, BigKicker, MegaJump, QuarterPipe, BarrelRoll, Rollercoaster, HumpRoad };
	FTransform GetStuntRunUp(EStuntFeature Feature, float RunUpDistance) const;

protected:

	UPROPERTY(EditAnywhere, Category = "World")
	int32 Seed = 2026;

	UPROPERTY(EditAnywhere, Category = "World|City", meta = (ClampMin = "2", ClampMax = "15"))
	int32 BlocksPerSide = 7;

	UPROPERTY(EditAnywhere, Category = "World|City")
	float BlockSize = 8000.0f;

	UPROPERTY(EditAnywhere, Category = "World|City")
	float StreetWidth = 2400.0f;

	UPROPERTY(EditAnywhere, Category = "World|Highway")
	float HighwayHalfSize = 90000.0f;

	UPROPERTY(EditAnywhere, Category = "World|Highway")
	float HighwayWidth = 2200.0f;

	UPROPERTY(EditAnywhere, Category = "World|Countryside")
	int32 NumTrees = 900;

	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> Ground;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UStaticMeshComponent> CityAsphalt;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> Sidewalks;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> Parks;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> RoadStrips;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> LaneMarks;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> StreetLights;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> Roofs;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> TreeTrunks;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> TreeCrowns;
	UPROPERTY(VisibleAnywhere, Category = "Components") TObjectPtr<UInstancedStaticMeshComponent> Mountains;
	UPROPERTY(VisibleAnywhere, Category = "Components") TArray<TObjectPtr<UInstancedStaticMeshComponent>> Buildings;

	UPROPERTY(EditAnywhere, Category = "World|Look") TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY(EditAnywhere, Category = "World|Look") TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY(EditAnywhere, Category = "World|Look") TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY(EditAnywhere, Category = "World|Look") TObjectPtr<UStaticMesh> ConeMesh;
	UPROPERTY(EditAnywhere, Category = "World|Look") TObjectPtr<UStaticMesh> SphereMesh;

	/** Extra colour groups created on demand (facades, trees, fields, snow caps ...) */
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> DecorISMs;

private:

	void BuildGroundAndCity();
	void BuildBuildings(FRandomStream& Random);
	void BuildStreetDetails();
	void BuildAccessRoads();
	void BuildCountryside(FRandomStream& Random);
	void PlanCoins(FRandomStream& Random);
	void SpawnHighway();
	void SpawnCoins();
	void Paint(UStaticMeshComponent* Mesh, const FLinearColor& Color);
	UInstancedStaticMeshComponent* GetDecorISM(const FString& Key, UStaticMesh* Mesh, const FLinearColor& Color, bool bCollision, float CullDistance, bool bShadows);
	UInstancedStaticMeshComponent* GetBuildingISM(int32 Palette);
	void AddTreeCrown(FRandomStream& Random, const FVector& Base, float Scale);
	/** Runtime-only detail: window bands, awnings, park trees and flowers, street trees */
	void BuildDecor();

	/** Ramps, a mega gap jump, quarter pipes, a barrel-roll ramp, rollercoaster humps (runtime only) */
	void BuildStuntPark();
	/** Removes trees / fields / hills inside an area (local XY) */
	void ClearArea(const FBox2D& Area);
	/** A tilted driveable slab starting at Start (local, ground XY) and StartHeight; returns the top end point */
	FVector AddSlab(const FString& Key, const FLinearColor& Color, const FVector2D& Start, float Yaw, float Pitch, float Roll,
		float Length, float Width, float StartHeight, float Thickness = 40.0f);
	/** A solid box between two heights (supports, walls) */
	void AddBlock(const FString& Key, const FLinearColor& Color, const FVector& Centre, const FVector& Size, float Yaw);

	UPROPERTY(Transient)
	TObjectPtr<class UTextRenderComponent> StuntSign;

	TArray<FBox> BuildingBoxes;

	float GetSpan() const { return BlocksPerSide * BlockSize + (BlocksPerSide + 1) * StreetWidth; }
	/** Centre of street line i (0..BlocksPerSide), local coordinate */
	float StreetCentre(int32 Index) const { return -GetSpan() * 0.5f + StreetWidth * 0.5f + Index * (BlockSize + StreetWidth); }

	UPROPERTY(Transient)
	TObjectPtr<AURRaceTrack> Highway;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AURCoinPickup>> Coins;

	TArray<FVector> CoinLocations;
	TArray<FBox2D> ParkBlocks;
	bool bGenerated = false;
	float CoinCheckTimer = 0.0f;
};
