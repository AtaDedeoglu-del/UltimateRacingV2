// Ultimate Racing V2 - spline-driven race circuit.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "URRaceTrack.generated.h"

class USplineComponent;
class UProceduralMeshComponent;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** A timing gate across the track */
USTRUCT(BlueprintType)
struct FURCheckpoint
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Checkpoint")
	FVector Location = FVector::ZeroVector;

	/** Direction of travel through the gate */
	UPROPERTY(BlueprintReadOnly, Category = "Checkpoint")
	FVector Forward = FVector::ForwardVector;

	UPROPERTY(BlueprintReadOnly, Category = "Checkpoint")
	FVector Right = FVector::RightVector;

	/** Half width of the gate (road + kerbs + run-off) */
	UPROPERTY(BlueprintReadOnly, Category = "Checkpoint")
	float HalfWidth = 1000.0f;

	/** Distance along the spline */
	UPROPERTY(BlueprintReadOnly, Category = "Checkpoint")
	float Distance = 0.0f;
};

/**
 *  A closed-loop race circuit defined by a spline.
 *  Builds the road surface, kerbs, start line, barriers, start gantry and ground at runtime (and in the editor
 *  for preview), and provides checkpoints, grid slots, curvature and track queries for racing, AI and HUD.
 *  Edit the spline points in the editor to change the layout.
 */
UCLASS()
class AURRaceTrack : public AActor
{
	GENERATED_BODY()

public:

	AURRaceTrack();

	/** First track in the world (nullptr if none) */
	static AURRaceTrack* FindTrack(const UObject* WorldContext);

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	/** Regenerates geometry and track data from the spline */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Track")
	void BuildTrack();

	// ---- queries (world space, distances in cm) ----

	UFUNCTION(BlueprintPure, Category = "Track")
	float GetTrackLength() const { return TrackLength; }

	UFUNCTION(BlueprintPure, Category = "Track")
	FString GetTrackName() const { return TrackName; }

	float GetHalfRoadWidth() const { return RoadWidth * 0.5f; }

	/** Half width of the drivable corridor (road + kerbs + run-off) */
	float GetCorridorHalfWidth() const { return RoadWidth * 0.5f + KerbWidth + RunoffWidth; }

	float WrapDistance(float Distance) const;
	float GetDistanceAtLocation(const FVector& WorldLocation) const;
	FVector GetLocationAtDistance(float Distance) const;
	FVector GetDirectionAtDistance(float Distance) const;
	FVector GetRightAtDistance(float Distance) const;

	/** Signed lateral offset of a point from the centre line at the closest distance */
	float GetLateralOffset(const FVector& WorldLocation, float Distance) const;

	/** Curvature (1/cm) at a distance, smoothed */
	float GetCurvatureAtDistance(float Distance) const;

	/** Starting grid position (0 = pole) */
	FTransform GetGridTransform(int32 Slot) const;

	/** Closest safe reset transform on the racing surface, false if Location is far from the track */
	bool GetResetTransform(const FVector& Location, FTransform& OutTransform) const;

	const TArray<FURCheckpoint>& GetCheckpoints() const { return Checkpoints; }

	/** World XY points along the centre line for the minimap */
	const TArray<FVector2D>& GetMinimapPoints() const { return MinimapPoints; }

	USplineComponent* GetSpline() const { return Spline; }

	/**
	 *  Replaces the layout at runtime (free roam highway, future circuits) and rebuilds.
	 *  Points are local-space centre-line positions in cm; the loop is closed automatically.
	 */
	void ConfigureLayout(const FString& InName, const TArray<FVector>& LocalPoints, float InRoadWidth, float InRunoffWidth, bool bInBuildStructures, bool bInBuildGround, bool bInBuildBarriers);

	/** Built-in circuits: 0 Velocity Park, 1 Harbour Loop, 2 Canyon Ridge */
	static int32 GetNumPresetLayouts();
	static FString GetPresetLayoutName(int32 Index);
	/** Rebuilds this track as one of the built-in circuits (keeps road/runoff widths) */
	void ApplyPresetLayout(int32 Index);

	/** Layout index of the drag strip (not in the circuit list: only the Drag event uses it) */
	static constexpr int32 DragStripLayout = 3;

	/** All grid slots on the first row, side by side (drag racing) */
	void SetSideBySideGrid(bool bEnable) { bSideBySideGrid = bEnable; }

	/** Builds a chequered finish gantry across the road at a track distance (sprint / drag finish) */
	void AddFinishGantry(float Distance);

protected:

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> Root;

	/** Centre line of the circuit (closed loop) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USplineComponent> Spline;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UProceduralMeshComponent> RoadMesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> BarriersA;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> BarriersB;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UInstancedStaticMeshComponent> Structures;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Ground;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Track")
	FString TrackName = TEXT("Velocity Park Circuit");

	UPROPERTY(EditAnywhere, Category = "Track|Layout")
	float RoadWidth = 1400.0f;

	UPROPERTY(EditAnywhere, Category = "Track|Layout")
	float KerbWidth = 120.0f;

	/** Grass between the kerbs and the barriers */
	UPROPERTY(EditAnywhere, Category = "Track|Layout")
	float RunoffWidth = 900.0f;

	/** Road mesh resolution */
	UPROPERTY(EditAnywhere, Category = "Track|Layout", meta = (ClampMin = "100"))
	float SampleSpacing = 300.0f;

	/** Approximate spacing between timing checkpoints */
	UPROPERTY(EditAnywhere, Category = "Track|Racing", meta = (ClampMin = "2000"))
	float CheckpointSpacing = 25000.0f;

	UPROPERTY(EditAnywhere, Category = "Track|Racing")
	float GridFirstRowOffset = 1000.0f;

	UPROPERTY(EditAnywhere, Category = "Track|Racing")
	float GridRowSpacing = 1600.0f;

	UPROPERTY(EditAnywhere, Category = "Track|Barriers")
	bool bBuildBarriers = true;

	UPROPERTY(EditAnywhere, Category = "Track|Barriers")
	float BarrierHeight = 110.0f;

	UPROPERTY(EditAnywhere, Category = "Track|Barriers")
	float BarrierThickness = 60.0f;

	UPROPERTY(EditAnywhere, Category = "Track|Barriers")
	float BarrierSegmentLength = 600.0f;

	UPROPERTY(EditAnywhere, Category = "Track|Ground")
	bool bBuildGround = true;

	/** Start gantry and grandstand */
	UPROPERTY(EditAnywhere, Category = "Track|Look")
	bool bBuildStructures = true;

	UPROPERTY(EditAnywhere, Category = "Track|Ground")
	float GroundMargin = 120000.0f;

	UPROPERTY(EditAnywhere, Category = "Track|Look")
	FLinearColor AsphaltColor = FLinearColor(0.035f, 0.036f, 0.04f);

	UPROPERTY(EditAnywhere, Category = "Track|Look")
	FLinearColor KerbRedColor = FLinearColor(0.75f, 0.03f, 0.02f);

	UPROPERTY(EditAnywhere, Category = "Track|Look")
	FLinearColor KerbWhiteColor = FLinearColor(0.75f, 0.75f, 0.75f);

	UPROPERTY(EditAnywhere, Category = "Track|Look")
	FLinearColor GrassColor = FLinearColor(0.05f, 0.13f, 0.03f);

	UPROPERTY(EditAnywhere, Category = "Track|Look")
	FLinearColor BarrierColorA = FLinearColor(0.7f, 0.7f, 0.68f);

	UPROPERTY(EditAnywhere, Category = "Track|Look")
	FLinearColor BarrierColorB = FLinearColor(0.55f, 0.04f, 0.03f);

	UPROPERTY(EditAnywhere, Category = "Track|Look")
	FLinearColor StructureColor = FLinearColor(0.02f, 0.16f, 0.55f);

	/** Base material with a "Color" vector parameter */
	UPROPERTY(EditAnywhere, Category = "Track|Look")
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY(EditAnywhere, Category = "Track|Look")
	TObjectPtr<UStaticMesh> CubeMesh;

private:

	void EnsureDefaultLayout();
	void BuildRoad();
	void BuildBarriers();
	void BuildStructures();
	void BuildGround();
	void BuildRacingData();
	UMaterialInstanceDynamic* MakeColorMaterial(const FLinearColor& Color);

	float TrackLength = 0.0f;
	TArray<FURCheckpoint> Checkpoints;
	TArray<float> CurvatureSamples;
	float CurvatureStep = 500.0f;
	TArray<FVector2D> MinimapPoints;
	bool bBuilt = false;
	bool bSideBySideGrid = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> FinishGantries;
};
