// Ultimate Racing V2 - spline-driven race circuit.

#include "Race/URRaceTrack.h"
#include "Components/SplineComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"
#include "UltimateRacingV2.h"

namespace URTrack
{
	/** Default layout of "Velocity Park Circuit" in metres (closed loop, ~2.2 km) */
	static const FVector2D DefaultLayoutMeters[] =
	{
		{ -200.0,   0.0 }, {  150.0,   0.0 }, {  330.0,  20.0 }, {  420.0, 110.0 },
		{  430.0, 230.0 }, {  360.0, 320.0 }, {  250.0, 330.0 }, {  180.0, 260.0 },
		{  100.0, 280.0 }, {   20.0, 360.0 }, {  -80.0, 380.0 }, { -190.0, 330.0 },
		{ -230.0, 240.0 }, { -180.0, 170.0 }, { -260.0, 110.0 }, { -330.0,  60.0 },
		{ -300.0,   5.0 }
	};

	struct FMeshBuffers
	{
		TArray<FVector> Vertices;
		TArray<int32> Triangles;
		TArray<FVector> Normals;
		TArray<FVector2D> UVs;
		TArray<FLinearColor> Colors;
		TArray<FProcMeshTangent> Tangents;

		int32 AddVertex(const FVector& Position, const FVector2D& UV, const FVector& Tangent)
		{
			Normals.Add(FVector::UpVector);
			UVs.Add(UV);
			Colors.Add(FLinearColor::White);
			Tangents.Add(FProcMeshTangent(Tangent, false));
			return Vertices.Add(Position);
		}

		/** Adds an upward-facing quad; corners in order around the quad (either direction) */
		void AddUpQuad(int32 V0, int32 V1, int32 V2, int32 V3)
		{
			// Unreal front faces: for triangle (A,B,C) the normal is (C-A) x (B-A)
			const FVector Normal = FVector::CrossProduct(Vertices[V3] - Vertices[V0], Vertices[V1] - Vertices[V0]);
			if (Normal.Z >= 0.0f)
			{
				Triangles.Append({ V0, V1, V3, V1, V2, V3 });
			}
			else
			{
				Triangles.Append({ V0, V3, V1, V1, V3, V2 });
			}
		}
	};
}

AURRaceTrack::AURRaceTrack()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Spline = CreateDefaultSubobject<USplineComponent>(TEXT("Centre Line"));
	Spline->SetupAttachment(Root);
	Spline->SetClosedLoop(true);

	RoadMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Road"));
	RoadMesh->SetupAttachment(Root);
	RoadMesh->bUseComplexAsSimpleCollision = true;
	RoadMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	BarriersA = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Barriers A"));
	BarriersA->SetupAttachment(Root);
	BarriersA->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	BarriersB = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Barriers B"));
	BarriersB->SetupAttachment(Root);
	BarriersB->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	Structures = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Structures"));
	Structures->SetupAttachment(Root);
	Structures->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ground"));
	Ground->SetupAttachment(Root);
	Ground->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	BaseMaterial = BasicMaterial.Object;
	CubeMesh = Cube.Object;

	EnsureDefaultLayout();
}

AURRaceTrack* AURRaceTrack::FindTrack(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}

	for (TActorIterator<AURRaceTrack> It(const_cast<UWorld*>(World)); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void AURRaceTrack::EnsureDefaultLayout()
{
	if (Spline->GetNumberOfSplinePoints() >= 3)
	{
		return;
	}

	Spline->ClearSplinePoints(false);
	for (const FVector2D& Point : URTrack::DefaultLayoutMeters)
	{
		Spline->AddSplinePoint(FVector(Point.X * 100.0, Point.Y * 100.0, 0.0), ESplineCoordinateSpace::Local, false);
	}
	Spline->SetClosedLoop(true, false);
	Spline->UpdateSpline();
}

void AURRaceTrack::ConfigureLayout(const FString& InName, const TArray<FVector>& LocalPoints, float InRoadWidth, float InRunoffWidth, bool bInBuildStructures, bool bInBuildGround, bool bInBuildBarriers)
{
	bBuildBarriers = bInBuildBarriers;
	if (LocalPoints.Num() < 3)
	{
		return;
	}
	TrackName = InName;
	RoadWidth = InRoadWidth;
	RunoffWidth = InRunoffWidth;
	bBuildStructures = bInBuildStructures;
	bBuildGround = bInBuildGround;

	Spline->ClearSplinePoints(false);
	for (const FVector& Point : LocalPoints)
	{
		Spline->AddSplinePoint(Point, ESplineCoordinateSpace::Local, false);
	}
	Spline->SetClosedLoop(true, false);
	Spline->UpdateSpline();
	BuildTrack();
}

namespace URTrack
{
	/** "Harbour Loop": fast, flowing sweepers (~3.1 km) */
	static const FVector2D HarbourLoopMeters[] =
	{
		{ -300.0,   0.0 }, {  100.0,   0.0 }, {  350.0, -10.0 }, {  520.0,  60.0 },
		{  580.0, 200.0 }, {  520.0, 340.0 }, {  380.0, 400.0 }, {  150.0, 410.0 },
		{ -100.0, 420.0 }, { -320.0, 380.0 }, { -460.0, 280.0 }, { -490.0, 140.0 },
		{ -420.0,  30.0 }
	};

	/** "Canyon Ridge": technical, tight hairpins and esses (~2.6 km) */
	static const FVector2D CanyonRidgeMeters[] =
	{
		{ -150.0,   0.0 }, {  200.0,   0.0 }, {  300.0,  40.0 }, {  320.0, 140.0 },
		{  250.0, 200.0 }, {  150.0, 190.0 }, {   90.0, 250.0 }, {  140.0, 340.0 },
		{   60.0, 420.0 }, {  -80.0, 420.0 }, { -160.0, 340.0 }, { -110.0, 250.0 },
		{ -220.0, 200.0 }, { -320.0, 230.0 }, { -400.0, 160.0 }, { -370.0,  60.0 },
		{ -280.0,  10.0 }
	};

	/** "Drag Strip": 1.3 km dead-straight launch run (start line at the first point), long return loop */
	static const FVector2D DragStripMeters[] =
	{
		{    0.0,   0.0 }, {  400.0,   0.0 }, {  900.0,   0.0 }, { 1300.0,   0.0 },
		{ 1440.0,  70.0 }, { 1480.0, 180.0 }, { 1440.0, 290.0 }, { 1300.0, 360.0 },
		{  700.0, 360.0 }, {  100.0, 360.0 }, { -400.0, 360.0 }, { -540.0, 290.0 },
		{ -580.0, 180.0 }, { -540.0,  70.0 }, { -400.0,   0.0 }
	};
}

int32 AURRaceTrack::GetNumPresetLayouts()
{
	return 3;
}

FString AURRaceTrack::GetPresetLayoutName(int32 Index)
{
	switch (Index)
	{
	case 1:  return TEXT("Harbour Loop");
	case 2:  return TEXT("Canyon Ridge");
	case DragStripLayout: return TEXT("Drag Strip");
	default: return TEXT("Velocity Park Circuit");
	}
}

void AURRaceTrack::ApplyPresetLayout(int32 Index)
{
	TConstArrayView<FVector2D> Points;
	switch (Index)
	{
	case 1:  Points = MakeArrayView(URTrack::HarbourLoopMeters); break;
	case 2:  Points = MakeArrayView(URTrack::CanyonRidgeMeters); break;
	case DragStripLayout: Points = MakeArrayView(URTrack::DragStripMeters); break;
	default: Points = MakeArrayView(URTrack::DefaultLayoutMeters); break;
	}
	TArray<FVector> Local;
	for (const FVector2D& Point : Points)
	{
		Local.Add(FVector(Point.X * 100.0, Point.Y * 100.0, 0.0));
	}
	ConfigureLayout(GetPresetLayoutName(Index), Local, RoadWidth, RunoffWidth, true, true, true);
}

void AURRaceTrack::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	BuildTrack();
}

void AURRaceTrack::BeginPlay()
{
	Super::BeginPlay();

	// procedural geometry and racing data are not cooked: build at runtime unless the game mode already did
	if (!bBuilt)
	{
		BuildTrack();
	}
}

void AURRaceTrack::BuildTrack()
{
	EnsureDefaultLayout();
	Spline->SetClosedLoop(true);

	TrackLength = Spline->GetSplineLength();
	if (TrackLength < 1000.0f)
	{
		UE_LOG(LogUltimateRacingV2, Warning, TEXT("%s: spline too short to build a track"), *GetName());
		return;
	}

	BuildRoad();
	BuildBarriers();
	BuildStructures();
	BuildGround();
	BuildRacingData();

	bBuilt = true;
}

UMaterialInstanceDynamic* AURRaceTrack::MakeColorMaterial(const FLinearColor& Color)
{
	if (!BaseMaterial)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	return Material;
}

void AURRaceTrack::BuildRoad()
{
	using namespace URTrack;

	const int32 NumSegments = FMath::Max(16, FMath::CeilToInt(TrackLength / SampleSpacing));
	const float Step = TrackLength / NumSegments;
	const float HalfRoad = RoadWidth * 0.5f;

	struct FSample { FVector Centre; FVector Right; FVector Forward; float Distance; };
	TArray<FSample> Samples;
	Samples.Reserve(NumSegments + 1);
	for (int32 Index = 0; Index <= NumSegments; ++Index)
	{
		const float Distance = (Index == NumSegments) ? 0.0f : Index * Step;
		FSample& Sample = Samples.AddDefaulted_GetRef();
		Sample.Centre = Spline->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local);
		Sample.Forward = Spline->GetDirectionAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::Local).GetSafeNormal2D();
		Sample.Right = FVector(-Sample.Forward.Y, Sample.Forward.X, 0.0f);
		Sample.Distance = Index * Step;
	}

	// builds a strip between two lateral offsets for the segments accepted by the filter
	auto BuildStrip = [&Samples, NumSegments](FMeshBuffers& Buffers, float InnerOffset, float OuterOffset, float Height, TFunctionRef<bool(int32)> Filter)
	{
		for (int32 Segment = 0; Segment < NumSegments; ++Segment)
		{
			if (!Filter(Segment))
			{
				continue;
			}
			const FSample& A = Samples[Segment];
			const FSample& B = Samples[Segment + 1];
			const FVector Lift(0.0f, 0.0f, Height);
			const float Width = (OuterOffset - InnerOffset) * 0.01f;

			const int32 V0 = Buffers.AddVertex(A.Centre + A.Right * InnerOffset + Lift, FVector2D(0.0f, A.Distance * 0.01f), A.Forward);
			const int32 V1 = Buffers.AddVertex(B.Centre + B.Right * InnerOffset + Lift, FVector2D(0.0f, B.Distance * 0.01f), B.Forward);
			const int32 V2 = Buffers.AddVertex(B.Centre + B.Right * OuterOffset + Lift, FVector2D(Width, B.Distance * 0.01f), B.Forward);
			const int32 V3 = Buffers.AddVertex(A.Centre + A.Right * OuterOffset + Lift, FVector2D(Width, A.Distance * 0.01f), A.Forward);
			Buffers.AddUpQuad(V0, V1, V2, V3);
		}
	};

	RoadMesh->ClearAllMeshSections();

	// section 0: asphalt
	FMeshBuffers Asphalt;
	BuildStrip(Asphalt, -HalfRoad, HalfRoad, 2.0f, [](int32) { return true; });
	RoadMesh->CreateMeshSection_LinearColor(0, Asphalt.Vertices, Asphalt.Triangles, Asphalt.Normals, Asphalt.UVs, Asphalt.Colors, Asphalt.Tangents, true);
	RoadMesh->SetMaterial(0, MakeColorMaterial(AsphaltColor));

	// sections 1/2: alternating red / white kerbs on both edges
	FMeshBuffers KerbRed;
	FMeshBuffers KerbWhite;
	auto IsRed = [](int32 Segment) { return (Segment % 2) == 0; };
	auto IsWhite = [](int32 Segment) { return (Segment % 2) == 1; };
	BuildStrip(KerbRed, -HalfRoad - KerbWidth, -HalfRoad, 4.0f, IsRed);
	BuildStrip(KerbRed, HalfRoad, HalfRoad + KerbWidth, 4.0f, IsRed);
	BuildStrip(KerbWhite, -HalfRoad - KerbWidth, -HalfRoad, 4.0f, IsWhite);
	BuildStrip(KerbWhite, HalfRoad, HalfRoad + KerbWidth, 4.0f, IsWhite);
	RoadMesh->CreateMeshSection_LinearColor(1, KerbRed.Vertices, KerbRed.Triangles, KerbRed.Normals, KerbRed.UVs, KerbRed.Colors, KerbRed.Tangents, true);
	RoadMesh->CreateMeshSection_LinearColor(2, KerbWhite.Vertices, KerbWhite.Triangles, KerbWhite.Normals, KerbWhite.UVs, KerbWhite.Colors, KerbWhite.Tangents, true);
	RoadMesh->SetMaterial(1, MakeColorMaterial(KerbRedColor));
	RoadMesh->SetMaterial(2, MakeColorMaterial(KerbWhiteColor));

	// section 3: start / finish line (painted, no collision)
	FMeshBuffers Line;
	{
		const FVector Centre = Spline->GetLocationAtDistanceAlongSpline(0.0f, ESplineCoordinateSpace::Local);
		const FVector Forward = Spline->GetDirectionAtDistanceAlongSpline(0.0f, ESplineCoordinateSpace::Local).GetSafeNormal2D();
		const FVector Right(-Forward.Y, Forward.X, 0.0f);
		const FVector Lift(0.0f, 0.0f, 3.0f);
		const int32 V0 = Line.AddVertex(Centre - Forward * 60.0f - Right * HalfRoad + Lift, FVector2D(0, 0), Forward);
		const int32 V1 = Line.AddVertex(Centre + Forward * 60.0f - Right * HalfRoad + Lift, FVector2D(0, 1), Forward);
		const int32 V2 = Line.AddVertex(Centre + Forward * 60.0f + Right * HalfRoad + Lift, FVector2D(1, 1), Forward);
		const int32 V3 = Line.AddVertex(Centre - Forward * 60.0f + Right * HalfRoad + Lift, FVector2D(1, 0), Forward);
		Line.AddUpQuad(V0, V1, V2, V3);
	}
	RoadMesh->CreateMeshSection_LinearColor(3, Line.Vertices, Line.Triangles, Line.Normals, Line.UVs, Line.Colors, Line.Tangents, false);
	RoadMesh->SetMaterial(3, MakeColorMaterial(FLinearColor(0.9f, 0.9f, 0.9f)));
}

void AURRaceTrack::BuildBarriers()
{
	BarriersA->ClearInstances();
	BarriersB->ClearInstances();

	if (!bBuildBarriers || !CubeMesh)
	{
		return;
	}

	BarriersA->SetStaticMesh(CubeMesh);
	BarriersB->SetStaticMesh(CubeMesh);
	BarriersA->SetMaterial(0, MakeColorMaterial(BarrierColorA));
	BarriersB->SetMaterial(0, MakeColorMaterial(BarrierColorB));

	const int32 NumSegments = FMath::Max(8, FMath::CeilToInt(TrackLength / BarrierSegmentLength));
	const float Step = TrackLength / NumSegments;
	const float Offset = RoadWidth * 0.5f + KerbWidth + RunoffWidth;

	for (const float Side : { -1.0f, 1.0f })
	{
		for (int32 Segment = 0; Segment < NumSegments; ++Segment)
		{
			const float D0 = Segment * Step;
			const float D1 = (Segment + 1) * Step;

			auto OffsetPoint = [this, Side, Offset](float Distance)
			{
				const FVector Centre = Spline->GetLocationAtDistanceAlongSpline(WrapDistance(Distance), ESplineCoordinateSpace::Local);
				const FVector Forward = Spline->GetDirectionAtDistanceAlongSpline(WrapDistance(Distance), ESplineCoordinateSpace::Local).GetSafeNormal2D();
				return Centre + FVector(-Forward.Y, Forward.X, 0.0f) * Offset * Side;
			};

			const FVector P0 = OffsetPoint(D0);
			const FVector P1 = OffsetPoint(D1);
			const FVector Delta = P1 - P0;
			const float Length = Delta.Size2D();
			if (Length < 1.0f)
			{
				continue;
			}

			FTransform Instance;
			Instance.SetLocation((P0 + P1) * 0.5f + FVector(0.0f, 0.0f, BarrierHeight * 0.5f));
			Instance.SetRotation(FRotator(0.0f, Delta.Rotation().Yaw, 0.0f).Quaternion());
			Instance.SetScale3D(FVector((Length + 15.0f) / 100.0f, BarrierThickness / 100.0f, BarrierHeight / 100.0f));

			((Segment / 2) % 2 == 0 ? BarriersA : BarriersB)->AddInstance(Instance, false);
		}
	}
}

void AURRaceTrack::BuildStructures()
{
	Structures->ClearInstances();
	if (!CubeMesh || !bBuildStructures)
	{
		return;
	}

	Structures->SetStaticMesh(CubeMesh);
	Structures->SetMaterial(0, MakeColorMaterial(StructureColor));

	const FVector Centre = Spline->GetLocationAtDistanceAlongSpline(0.0f, ESplineCoordinateSpace::Local);
	const FVector Forward = Spline->GetDirectionAtDistanceAlongSpline(0.0f, ESplineCoordinateSpace::Local).GetSafeNormal2D();
	const FVector Right(-Forward.Y, Forward.X, 0.0f);
	const FRotator Yaw(0.0f, Forward.Rotation().Yaw, 0.0f);

	// start / finish gantry
	const float PillarOffset = RoadWidth * 0.5f + KerbWidth + 250.0f;
	const float GantryHeight = 750.0f;
	for (const float Side : { -1.0f, 1.0f })
	{
		Structures->AddInstance(FTransform(Yaw, Centre + Right * PillarOffset * Side + FVector(0, 0, GantryHeight * 0.5f), FVector(0.8f, 0.8f, GantryHeight / 100.0f)), false);
	}
	Structures->AddInstance(FTransform(Yaw, Centre + FVector(0, 0, GantryHeight - 60.0f), FVector(1.2f, (PillarOffset * 2.0f + 80.0f) / 100.0f, 1.2f)), false);

	// grandstand along the main straight, outside the left barrier
	const float StandOffset = RoadWidth * 0.5f + KerbWidth + RunoffWidth + 900.0f;
	const float StandStart = 4000.0f;
	const float StandLength = 9000.0f;
	const FVector StandCentre = Spline->GetLocationAtDistanceAlongSpline(StandStart + StandLength * 0.5f, ESplineCoordinateSpace::Local);
	const FVector StandForward = Spline->GetDirectionAtDistanceAlongSpline(StandStart + StandLength * 0.5f, ESplineCoordinateSpace::Local).GetSafeNormal2D();
	const FVector StandRight(-StandForward.Y, StandForward.X, 0.0f);
	const FRotator StandYaw(0.0f, StandForward.Rotation().Yaw, 0.0f);
	for (int32 Tier = 0; Tier < 4; ++Tier)
	{
		const float TierHeight = 150.0f * (Tier + 1);
		const FVector Location = StandCentre - StandRight * (StandOffset + Tier * 400.0f) + FVector(0, 0, TierHeight * 0.5f);
		Structures->AddInstance(FTransform(StandYaw, Location, FVector(StandLength / 100.0f, 4.0f, TierHeight / 100.0f)), false);
	}
}

void AURRaceTrack::BuildGround()
{
	Ground->SetVisibility(bBuildGround);
	Ground->SetCollisionEnabled(bBuildGround ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (!bBuildGround || !CubeMesh)
	{
		return;
	}

	FBox Bounds(ForceInit);
	const int32 NumPoints = Spline->GetNumberOfSplinePoints();
	for (int32 Index = 0; Index < NumPoints; ++Index)
	{
		Bounds += Spline->GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::Local);
	}
	Bounds = Bounds.ExpandBy(FVector(GroundMargin, GroundMargin, 0.0f));

	const FVector Size = Bounds.GetSize();
	const FVector Centre = Bounds.GetCenter();

	Ground->SetStaticMesh(CubeMesh);
	Ground->SetMaterial(0, MakeColorMaterial(GrassColor));
	Ground->SetRelativeLocation(FVector(Centre.X, Centre.Y, Bounds.Min.Z - 50.0f));
	Ground->SetRelativeScale3D(FVector(Size.X / 100.0f, Size.Y / 100.0f, 1.0f));
}

void AURRaceTrack::BuildRacingData()
{
	// checkpoints, evenly spaced; checkpoint 0 is the start / finish line
	Checkpoints.Reset();
	const int32 NumCheckpoints = FMath::Max(6, FMath::RoundToInt(TrackLength / CheckpointSpacing));
	for (int32 Index = 0; Index < NumCheckpoints; ++Index)
	{
		const float Distance = TrackLength * Index / NumCheckpoints;
		FURCheckpoint& Checkpoint = Checkpoints.AddDefaulted_GetRef();
		Checkpoint.Distance = Distance;
		Checkpoint.Location = GetLocationAtDistance(Distance);
		Checkpoint.Forward = GetDirectionAtDistance(Distance);
		Checkpoint.Right = GetRightAtDistance(Distance);
		Checkpoint.HalfWidth = GetCorridorHalfWidth();
	}

	// curvature profile for AI speed planning
	CurvatureSamples.Reset();
	const int32 NumCurvature = FMath::Max(8, FMath::CeilToInt(TrackLength / CurvatureStep));
	CurvatureStep = TrackLength / NumCurvature;
	TArray<float> Raw;
	Raw.SetNum(NumCurvature);
	for (int32 Index = 0; Index < NumCurvature; ++Index)
	{
		const float Distance = Index * CurvatureStep;
		const FVector A = GetDirectionAtDistance(Distance - CurvatureStep * 0.5f);
		const FVector B = GetDirectionAtDistance(Distance + CurvatureStep * 0.5f);
		const float Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(A, B), -1.0f, 1.0f));
		Raw[Index] = Angle / CurvatureStep;
	}
	CurvatureSamples.SetNum(NumCurvature);
	for (int32 Index = 0; Index < NumCurvature; ++Index)
	{
		const float Prev = Raw[(Index - 1 + NumCurvature) % NumCurvature];
		const float Next = Raw[(Index + 1) % NumCurvature];
		CurvatureSamples[Index] = (Prev + Raw[Index] * 2.0f + Next) * 0.25f;
	}

	// minimap polyline
	MinimapPoints.Reset();
	const int32 NumMapPoints = FMath::Max(32, FMath::CeilToInt(TrackLength / 2000.0f));
	for (int32 Index = 0; Index <= NumMapPoints; ++Index)
	{
		const FVector Location = GetLocationAtDistance(TrackLength * Index / NumMapPoints);
		MinimapPoints.Add(FVector2D(Location.X, Location.Y));
	}
}

float AURRaceTrack::WrapDistance(float Distance) const
{
	if (TrackLength <= 0.0f)
	{
		return Distance;
	}
	Distance = FMath::Fmod(Distance, TrackLength);
	return Distance < 0.0f ? Distance + TrackLength : Distance;
}

float AURRaceTrack::GetDistanceAtLocation(const FVector& WorldLocation) const
{
	const float Key = Spline->FindInputKeyClosestToWorldLocation(WorldLocation);
	return WrapDistance(Spline->GetDistanceAlongSplineAtSplineInputKey(Key));
}

FVector AURRaceTrack::GetLocationAtDistance(float Distance) const
{
	return Spline->GetLocationAtDistanceAlongSpline(WrapDistance(Distance), ESplineCoordinateSpace::World);
}

FVector AURRaceTrack::GetDirectionAtDistance(float Distance) const
{
	return Spline->GetDirectionAtDistanceAlongSpline(WrapDistance(Distance), ESplineCoordinateSpace::World).GetSafeNormal2D();
}

FVector AURRaceTrack::GetRightAtDistance(float Distance) const
{
	const FVector Forward = GetDirectionAtDistance(Distance);
	return FVector(-Forward.Y, Forward.X, 0.0f);
}

float AURRaceTrack::GetLateralOffset(const FVector& WorldLocation, float Distance) const
{
	return FVector::DotProduct(WorldLocation - GetLocationAtDistance(Distance), GetRightAtDistance(Distance));
}

float AURRaceTrack::GetCurvatureAtDistance(float Distance) const
{
	const int32 Num = CurvatureSamples.Num();
	if (Num == 0)
	{
		return 0.0f;
	}
	const float Position = WrapDistance(Distance) / CurvatureStep;
	const int32 Index0 = FMath::FloorToInt(Position) % Num;
	const int32 Index1 = (Index0 + 1) % Num;
	return FMath::Lerp(CurvatureSamples[Index0], CurvatureSamples[Index1], FMath::Frac(Position));
}

FTransform AURRaceTrack::GetGridTransform(int32 Slot) const
{
	const int32 Row = Slot / 2;
	const int32 Column = Slot % 2;
	float Back = GridFirstRowOffset + Row * GridRowSpacing + Column * GridRowSpacing * 0.5f;
	float Lateral = (Column == 0 ? -1.0f : 1.0f) * RoadWidth * 0.22f;
	if (bSideBySideGrid)
	{
		// up to 4 lanes across the strip, all on the line: slot 0/1 inside, 2/3 outside
		static const float Lanes[] = { -0.5f, 0.5f, -1.5f, 1.5f };
		Back = 300.0f;
		Lateral = Lanes[Slot % 4] * RoadWidth * 0.22f;
	}
	const float Distance = WrapDistance(-Back);

	const FVector Location = GetLocationAtDistance(Distance) + GetRightAtDistance(Distance) * Lateral + FVector(0.0f, 0.0f, 60.0f);
	const FRotator Rotation(0.0f, GetDirectionAtDistance(Distance).Rotation().Yaw, 0.0f);
	return FTransform(Rotation, Location);
}

void AURRaceTrack::AddFinishGantry(float Distance)
{
	if (!CubeMesh)
	{
		return;
	}

	auto MakeISM = [this](const FLinearColor& Color, bool bCollision)
	{
		UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this, NAME_None, RF_Transient);
		ISM->SetupAttachment(Root);
		ISM->SetStaticMesh(CubeMesh);
		ISM->SetMaterial(0, MakeColorMaterial(Color));
		if (bCollision)
		{
			ISM->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		}
		else
		{
			ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			ISM->SetCastShadow(false);
		}
		ISM->RegisterComponent();
		FinishGantries.Add(ISM);
		return ISM;
	};
	const FLinearColor DarkColor(0.012f, 0.012f, 0.014f);
	const FLinearColor LightColor(0.8f, 0.8f, 0.8f);
	UInstancedStaticMeshComponent* Dark = MakeISM(DarkColor, true);
	UInstancedStaticMeshComponent* Light = MakeISM(LightColor, true);
	UInstancedStaticMeshComponent* LineDark = MakeISM(DarkColor, false);
	UInstancedStaticMeshComponent* LineLight = MakeISM(LightColor, false);

	// world-space track data -> component space of the track actor
	const FTransform& ActorXf = GetActorTransform();
	const FVector Centre = ActorXf.InverseTransformPosition(GetLocationAtDistance(Distance));
	const FVector Forward = ActorXf.InverseTransformVectorNoScale(GetDirectionAtDistance(Distance));
	const FVector Right(-Forward.Y, Forward.X, 0.0f);
	const FRotator Yaw(0.0f, Forward.Rotation().Yaw, 0.0f);

	const float PillarOffset = RoadWidth * 0.5f + KerbWidth + 250.0f;
	const float Height = 700.0f;
	for (const float Side : { -1.0f, 1.0f })
	{
		Dark->AddInstance(FTransform(Yaw, Centre + Right * PillarOffset * Side + FVector(0, 0, Height * 0.5f), FVector(0.8f, 0.8f, Height / 100.0f)), false);
	}

	// chequered banner: two rows of alternating squares
	const float Span = PillarOffset * 2.0f;
	const float Square = 100.0f;
	const int32 Columns = FMath::FloorToInt(Span / Square);
	for (int32 Row = 0; Row < 2; ++Row)
	{
		for (int32 Column = 0; Column < Columns; ++Column)
		{
			const float Lateral = -Span * 0.5f + (Column + 0.5f) * Square;
			const FVector Location = Centre + Right * Lateral + FVector(0, 0, Height - 40.0f - Row * Square);
			((Row + Column) % 2 == 0 ? Dark : Light)->AddInstance(FTransform(Yaw, Location, FVector(0.3f, Square / 100.0f, Square / 100.0f)), false);
		}
	}

	// painted finish line on the road (chequered, no collision)
	for (int32 Row = 0; Row < 2; ++Row)
	{
		const int32 Squares = FMath::FloorToInt(RoadWidth / 70.0f);
		for (int32 Column = 0; Column < Squares; ++Column)
		{
			const float Lateral = -RoadWidth * 0.5f + (Column + 0.5f) * 70.0f;
			const FVector Location = Centre + Forward * ((Row - 0.5f) * 70.0f) + Right * Lateral + FVector(0, 0, 3.0f);
			UInstancedStaticMeshComponent* Target = (Row + Column) % 2 == 0 ? LineDark : LineLight;
			Target->AddInstance(FTransform(Yaw, Location, FVector(0.7f, 0.7f, 0.02f)), false);
		}
	}
}

bool AURRaceTrack::GetResetTransform(const FVector& Location, FTransform& OutTransform) const
{
	if (!bBuilt)
	{
		return false;
	}

	const float Distance = GetDistanceAtLocation(Location);
	const FVector Centre = GetLocationAtDistance(Distance);
	if (FVector::Dist2D(Centre, Location) > GetCorridorHalfWidth() + 5000.0f)
	{
		return false;
	}

	const float MaxLateral = RoadWidth * 0.5f - 250.0f;
	const float Lateral = FMath::Clamp(GetLateralOffset(Location, Distance), -MaxLateral, MaxLateral);
	const FVector ResetLocation = Centre + GetRightAtDistance(Distance) * Lateral + FVector(0.0f, 0.0f, 80.0f);
	OutTransform = FTransform(FRotator(0.0f, GetDirectionAtDistance(Distance).Rotation().Yaw, 0.0f), ResetLocation);
	return true;
}
