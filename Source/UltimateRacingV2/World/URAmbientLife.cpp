// Ultimate Racing V2 - ambient life: pedestrians, cheering crowds, flags, billboards, hot-air balloons and birds.

#include "World/URAmbientLife.h"
#include "World/URFreeRoamWorld.h"
#include "Race/URRaceTrack.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Misc/CommandLine.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"
#include "UltimateRacingV2.h"

namespace URLife
{
	static const FLinearColor Clothes[] =
	{
		FLinearColor(0.80f, 0.06f, 0.05f), FLinearColor(0.95f, 0.70f, 0.03f), FLinearColor(0.03f, 0.30f, 0.80f),
		FLinearColor(0.85f, 0.85f, 0.82f), FLinearColor(0.08f, 0.50f, 0.15f), FLinearColor(0.80f, 0.20f, 0.50f),
		FLinearColor(0.95f, 0.35f, 0.03f), FLinearColor(0.05f, 0.05f, 0.06f), FLinearColor(0.10f, 0.55f, 0.60f),
	};
	static const FLinearColor Trousers[] =
	{
		FLinearColor(0.03f, 0.06f, 0.16f), FLinearColor(0.03f, 0.03f, 0.035f), FLinearColor(0.35f, 0.28f, 0.16f),
	};
	static const FLinearColor Skin[] =
	{
		FLinearColor(0.70f, 0.45f, 0.32f), FLinearColor(0.45f, 0.26f, 0.15f), FLinearColor(0.22f, 0.11f, 0.06f), FLinearColor(0.80f, 0.58f, 0.44f),
	};
	static const FLinearColor Accents[] =
	{
		FLinearColor(0.85f, 0.04f, 0.03f), FLinearColor(0.95f, 0.65f, 0.02f), FLinearColor(0.02f, 0.30f, 0.85f),
		FLinearColor(0.05f, 0.55f, 0.12f), FLinearColor(0.80f, 0.10f, 0.45f), FLinearColor(0.95f, 0.30f, 0.02f), FLinearColor(0.9f, 0.9f, 0.9f),
	};
	static constexpr float WindYaw = 55.0f;	// flags all stream the same way
	static constexpr float UpdateInterval = 1.0f / 30.0f;
}

AURAmbientLife::AURAmbientLife()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BasicMaterial(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	BaseMaterial = BasicMaterial.Object;
	CubeMesh = Cube.Object;
	CylinderMesh = Cylinder.Object;
	SphereMesh = Sphere.Object;

	// Epic's UE5 template mannequins (Content/Characters/Mannequins, shipped with the engine for use in UE projects)
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Manny(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Quinn(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Walk(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Walk/MF_Unarmed_Walk_Fwd.MF_Unarmed_Walk_Fwd"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Cheer(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jump/MM_Jump.MM_Jump"));
	for (USkeletalMesh* Mesh : { Manny.Object, Quinn.Object })
	{
		if (Mesh)
		{
			PeopleMeshes.Add(Mesh);
		}
	}
	IdleAnim = Idle.Object;
	WalkAnim = Walk.Object;
	CheerAnim = Cheer.Object;
}

int32 AURAmbientLife::GetNumRealPeopleShown() const
{
	int32 Count = 0;
	for (const FRealSlot& Slot : Slots)
	{
		Count += Slot.Owner != INDEX_NONE ? 1 : 0;
	}
	return Count;
}

void AURAmbientLife::CreateRealPeople()
{
	if (PeopleMeshes.Num() == 0 || !IdleAnim || !WalkAnim || NumRealPeople <= 0 || (Pedestrians.Num() == 0 && Spectators.Num() == 0)
		|| FParse::Param(FCommandLine::Get(), TEXT("URNoRealPeople")))	// A/B performance measurements
	{
		return;
	}
	for (int32 Index = 0; Index < NumRealPeople; ++Index)
	{
		USkeletalMeshComponent* Person = NewObject<USkeletalMeshComponent>(this, *FString::Printf(TEXT("Person%d"), Index), RF_Transient);
		Person->SetupAttachment(GetRootComponent());
		Person->SetSkeletalMesh(PeopleMeshes[Index % PeopleMeshes.Num()]);
		Person->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Person->SetGenerateOverlapEvents(false);
		Person->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Person->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		Person->bEnableUpdateRateOptimizations = true;
		Person->SetCastShadow(true);
		Person->SetVisibility(false);
		Person->SetComponentTickEnabled(false);
		Person->RegisterComponent();
		for (int32 Material = 0; Material < Person->GetNumMaterials(); ++Material)
		{
			Person->CreateDynamicMaterialInstance(Material);
		}
		RealPeople.Add(Person);
	}
	Slots.SetNum(RealPeople.Num());
}

void AURAmbientLife::HidePart(const FPart& Part)
{
	if (!Part.Group || Part.Instance == INDEX_NONE)
	{
		return;
	}
	Part.Group->UpdateInstanceTransform(Part.Instance, FTransform(FQuat::Identity, FVector(0.0f, 0.0f, -100000.0f), FVector::ZeroVector), true, false, true);
	DirtyGroups.Add(Part.Group);
}

void AURAmbientLife::ReleaseSlot(int32 SlotIndex)
{
	FRealSlot& Slot = Slots[SlotIndex];
	if (Slot.Owner == INDEX_NONE)
	{
		return;
	}
	if (Slot.bFan)
	{
		Spectators[Slot.Owner].Slot = INDEX_NONE;
	}
	else
	{
		Pedestrians[Slot.Owner].Slot = INDEX_NONE;
	}
	Slot.Owner = INDEX_NONE;
	Slot.AnimState = -1;
	USkeletalMeshComponent* Person = RealPeople[SlotIndex];
	Person->SetVisibility(false);
	Person->SetComponentTickEnabled(false);
}

void AURAmbientLife::PlaySlotAnim(int32 SlotIndex, int32 State, float PlayRate, float Phase)
{
	FRealSlot& Slot = Slots[SlotIndex];
	USkeletalMeshComponent* Person = RealPeople[SlotIndex];
	if (Slot.AnimState != State)
	{
		UAnimSequence* Anim = State == 1 ? WalkAnim : (State == 2 && CheerAnim ? CheerAnim : IdleAnim);
		Person->PlayAnimation(Anim, true);
		// start everyone at a different point of the loop so the crowd doesn't move in lock-step
		Person->SetPosition(FMath::Fmod(Phase, 1.0f) * Anim->GetPlayLength(), false);
		Slot.AnimState = State;
	}
	Person->SetPlayRate(PlayRate);
}

void AURAmbientLife::AssignRealPeople(float Time, const FVector& ViewLocation, const FVector& ViewDirection)
{
	if (RealPeople.Num() == 0)
	{
		return;
	}

	// nearest people to the camera (fans and pedestrians compete for the same pool)
	// people behind or beside the camera count as further away: the pool goes to the ones on screen
	struct FCandidate { float DistSq; bool bFan; int32 Index; };
	TArray<FCandidate, TInlineAllocator<256>> Candidates;
	const float RangeSq = FMath::Square(RealPeopleRange);
	const FVector Look = ViewDirection.GetSafeNormal2D();
	auto Score = [&ViewLocation, &Look](const FVector& Where)
	{
		const FVector Delta = Where - ViewLocation;
		const float DistSq = Delta.SizeSquared();
		const float Facing = FVector::DotProduct(Delta.GetSafeNormal2D(), Look);	// 1 straight ahead, 0 beside, -1 behind
		return DistSq * (Facing > 0.5f ? 1.0f : (Facing > 0.0f ? 2.5f : 6.0f));
	};
	for (int32 Index = 0; Index < Spectators.Num(); ++Index)
	{
		const float DistSq = FVector::DistSquared(Spectators[Index].Base, ViewLocation);
		if (DistSq < RangeSq)
		{
			Candidates.Add({ Score(Spectators[Index].Base), true, Index });
		}
	}
	for (int32 Index = 0; Index < Pedestrians.Num(); ++Index)
	{
		const FPedestrian& Ped = Pedestrians[Index];
		// cheap reject by the block the person walks around
		const FVector2D Centre = Ped.Path.GetCenter();
		if (FVector2D::DistSquared(Centre, FVector2D(ViewLocation)) > FMath::Square(RealPeopleRange + Ped.Path.GetSize().GetMax()))
		{
			continue;
		}
		const FVector Where = GetPedestrianFrame(Ped, Time).GetLocation();
		if (FVector::DistSquared(Where, ViewLocation) < RangeSq)
		{
			Candidates.Add({ Score(Where), false, Index });
		}
	}
	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.DistSq < B.DistSq; });
	if (Candidates.Num() > RealPeople.Num())
	{
		Candidates.SetNum(RealPeople.Num());
	}

	// free slots whose person is no longer among the nearest
	for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
	{
		const FRealSlot& Slot = Slots[SlotIndex];
		if (Slot.Owner == INDEX_NONE)
		{
			continue;
		}
		const bool bKeep = Candidates.ContainsByPredicate([&Slot](const FCandidate& C) { return C.bFan == Slot.bFan && C.Index == Slot.Owner; });
		if (!bKeep)
		{
			ReleaseSlot(SlotIndex);
		}
	}

	// give free slots to the newcomers
	int32 FreeSlot = 0;
	for (const FCandidate& Candidate : Candidates)
	{
		int32& PersonSlot = Candidate.bFan ? Spectators[Candidate.Index].Slot : Pedestrians[Candidate.Index].Slot;
		if (PersonSlot != INDEX_NONE)
		{
			continue;
		}
		while (FreeSlot < Slots.Num() && Slots[FreeSlot].Owner != INDEX_NONE)
		{
			++FreeSlot;
		}
		if (FreeSlot >= Slots.Num())
		{
			break;
		}
		FRealSlot& Slot = Slots[FreeSlot];
		Slot.bFan = Candidate.bFan;
		Slot.Owner = Candidate.Index;
		Slot.AnimState = -1;
		PersonSlot = FreeSlot;

		const int32 Shirt = Candidate.bFan ? Spectators[Candidate.Index].Shirt : Pedestrians[Candidate.Index].Shirt;
		const float Height = Candidate.bFan ? Spectators[Candidate.Index].Height : Pedestrians[Candidate.Index].Height;
		USkeletalMeshComponent* Person = RealPeople[FreeSlot];
		for (int32 Material = 0; Material < Person->GetNumMaterials(); ++Material)
		{
			if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Person->GetMaterial(Material)))
			{
				MID->SetVectorParameterValue(TEXT("Paint Tint"), URLife::Clothes[Shirt % UE_ARRAY_COUNT(URLife::Clothes)]);
			}
		}
		Person->SetRelativeScale3D(FVector(Height));
		Person->SetVisibility(true);
		Person->SetComponentTickEnabled(true);

		// the stand-in shapes disappear while the real person is shown
		for (const FPart& Part : Candidate.bFan ? Spectators[Candidate.Index].Parts : Pedestrians[Candidate.Index].Parts)
		{
			HidePart(Part);
		}
		++FreeSlot;
	}
}

AURAmbientLife* AURAmbientLife::Ensure(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	for (TActorIterator<AURAmbientLife> It(World); It; ++It)
	{
		return *It;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return World->SpawnActor<AURAmbientLife>(AURAmbientLife::StaticClass(), FTransform::Identity, Params);
}

void AURAmbientLife::BeginPlay()
{
	Super::BeginPlay();
	// the world / track build themselves in BeginPlay too: build on the first tick when they are ready
}

UInstancedStaticMeshComponent* AURAmbientLife::GetGroup(const FString& Key, UStaticMesh* Mesh, const FLinearColor& Color, bool bShadows, float CullDistance)
{
	if (TObjectPtr<UInstancedStaticMeshComponent>* Found = Groups.Find(Key))
	{
		return *Found;
	}
	UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this, *Key, RF_Transient);
	ISM->SetupAttachment(GetRootComponent());
	ISM->SetMobility(EComponentMobility::Movable);
	ISM->SetStaticMesh(Mesh);
	ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ISM->SetCastShadow(bShadows);
	if (CullDistance > 0.0f)
	{
		ISM->SetCullDistances(0, CullDistance);
	}
	if (BaseMaterial)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		ISM->SetMaterial(0, MID);
	}
	ISM->RegisterComponent();
	Groups.Add(Key, ISM);
	return ISM;
}

AURAmbientLife::FPart AURAmbientLife::AddPart(UInstancedStaticMeshComponent* Group, const FVector& Offset, const FVector& Scale)
{
	FPart Part;
	Part.Group = Group;
	Part.Offset = Offset;
	Part.Scale = Scale;
	Part.Instance = Group->AddInstance(FTransform(FRotator::ZeroRotator, Offset, Scale), true);
	return Part;
}

void AURAmbientLife::SetPart(const FPart& Part, const FTransform& Frame, const FVector& ExtraOffset, const FRotator& ExtraRotation)
{
	if (!Part.Group || Part.Instance == INDEX_NONE)
	{
		return;
	}
	const FTransform Local(ExtraRotation, Part.Offset + ExtraOffset, Part.Scale);
	Part.Group->UpdateInstanceTransform(Part.Instance, Local * Frame, true, false, true);
	DirtyGroups.Add(Part.Group);
}

void AURAmbientLife::FlushGroups()
{
	for (UInstancedStaticMeshComponent* Group : DirtyGroups)
	{
		Group->MarkRenderStateDirty();
	}
	DirtyGroups.Reset();
}

// ------------------------------------------------------------------------------------------------
// building
// ------------------------------------------------------------------------------------------------

void AURAmbientLife::BuildPedestrians(AURFreeRoamWorld* FreeRoam)
{
	using namespace URLife;

	TArray<FBox2D> Blocks;
	FreeRoam->GetBlockRects(Blocks);
	const float Z = FreeRoam->GetSidewalkHeight();
	FRandomStream Random(4711);

	for (const FBox2D& Block : Blocks)
	{
		const FBox2D Path(Block.Min + FVector2D(360.0f, 360.0f), Block.Max - FVector2D(360.0f, 360.0f));
		const float Perimeter = 2.0f * (Path.GetSize().X + Path.GetSize().Y);
		for (int32 Index = 0; Index < PedestriansPerBlock; ++Index)
		{
			FPedestrian& Ped = Pedestrians.AddDefaulted_GetRef();
			Ped.Path = Path;
			Ped.T = Random.FRandRange(0.0f, Perimeter);
			Ped.Speed = Random.FRandRange(90.0f, 160.0f) * (Random.FRand() < 0.5f ? -1.0f : 1.0f);
			Ped.Phase = Random.FRandRange(0.0f, 10.0f);
			Ped.Z = Z;
			Ped.Height = Random.FRandRange(0.88f, 1.08f);
			const float H = Ped.Height;

			const int32 Shirt = Random.RandRange(0, UE_ARRAY_COUNT(Clothes) - 1);
			const int32 Leg = Random.RandRange(0, UE_ARRAY_COUNT(Trousers) - 1);
			const int32 Face = Random.RandRange(0, UE_ARRAY_COUNT(Skin) - 1);
			Ped.Shirt = Shirt;
			Ped.Parts.Add(AddPart(GetGroup(FString::Printf(TEXT("PedLegs%d"), Leg), CylinderMesh, Trousers[Leg], false, 30000.0f), FVector(0, 0, 45.0f * H), FVector(0.30f, 0.36f, 0.9f * H)));
			Ped.Parts.Add(AddPart(GetGroup(FString::Printf(TEXT("PedShirt%d"), Shirt), CubeMesh, Clothes[Shirt], true, 30000.0f), FVector(0, 0, 122.0f * H), FVector(0.26f, 0.46f, 0.64f * H)));
			Ped.Parts.Add(AddPart(GetGroup(FString::Printf(TEXT("PedHead%d"), Face), SphereMesh, Skin[Face], false, 30000.0f), FVector(0, 0, 167.0f * H), FVector(0.24f, 0.22f, 0.27f)));
		}
	}
}

void AURAmbientLife::AddSpectator(const FVector& Base, float Yaw, FRandomStream& Random)
{
	using namespace URLife;

	FSpectator& Fan = Spectators.AddDefaulted_GetRef();
	Fan.Base = Base;
	Fan.Yaw = Yaw + Random.FRandRange(-15.0f, 15.0f);
	Fan.Phase = Random.FRandRange(0.0f, 20.0f);
	Fan.Excitement = 0.1f;
	const float H = Random.FRandRange(0.9f, 1.05f);
	const int32 Shirt = Random.RandRange(0, UE_ARRAY_COUNT(Clothes) - 1);
	const int32 Face = Random.RandRange(0, UE_ARRAY_COUNT(Skin) - 1);
	Fan.Height = H;
	Fan.Shirt = Shirt;
	Fan.Parts.Add(AddPart(GetGroup(FString::Printf(TEXT("FanShirt%d"), Shirt), CubeMesh, Clothes[Shirt], false, 60000.0f), FVector(0, 0, 95.0f * H), FVector(0.28f, 0.48f, 0.9f * H)));
	Fan.Parts.Add(AddPart(GetGroup(FString::Printf(TEXT("FanHead%d"), Face), SphereMesh, Skin[Face], false, 60000.0f), FVector(0, 0, 155.0f * H), FVector(0.25f, 0.23f, 0.28f)));
	// a raised arm / scarf in a team colour on some fans
	if (Random.FRand() < 0.45f)
	{
		const int32 Team = Random.RandRange(0, UE_ARRAY_COUNT(Accents) - 2);
		Fan.Parts.Add(AddPart(GetGroup(FString::Printf(TEXT("FanArm%d"), Team), CubeMesh, Accents[Team], false, 60000.0f), FVector(0, 18.0f, 175.0f * H), FVector(0.08f, 0.08f, 0.55f)));
	}
}

void AURAmbientLife::BuildStand(AURRaceTrack* Track, float StartDistance, float Length, float Side, bool bBuildStructure, int32 StyleIndex)
{
	using namespace URLife;

	const float Mid = StartDistance + Length * 0.5f;
	const FVector Centre = Track->GetLocationAtDistance(Mid);
	const FVector Forward = Track->GetDirectionAtDistance(Mid).GetSafeNormal2D();
	const FVector Right(-Forward.Y, Forward.X, 0.0f);
	const FVector Out = Right * Side;			// away from the track
	const float Offset = Track->GetCorridorHalfWidth() + 900.0f;
	BuildBleacher(Centre + Out * Offset, Forward, Out, Length, bBuildStructure, StyleIndex);
}

void AURAmbientLife::BuildBleacher(const FVector& FrontCentre, const FVector& Forward, const FVector& Out, float Length, bool bBuildStructure, int32 StyleIndex)
{
	using namespace URLife;

	FRandomStream Random(1234 + StyleIndex * 77);
	const FVector Centre = FrontCentre;
	const float Offset = 0.0f;
	const float FaceYaw = (-Out).Rotation().Yaw;	// spectators look at the action
	const FRotator StandYaw(0.0f, Forward.Rotation().Yaw, 0.0f);
	const int32 NumTiers = 4;

	static const FLinearColor StandColors[] = { FLinearColor(0.02f, 0.18f, 0.60f), FLinearColor(0.65f, 0.05f, 0.04f), FLinearColor(0.75f, 0.55f, 0.02f), FLinearColor(0.03f, 0.40f, 0.20f) };
	const FLinearColor StandColor = StandColors[StyleIndex % UE_ARRAY_COUNT(StandColors)];

	for (int32 Tier = 0; Tier < NumTiers; ++Tier)
	{
		const float TierHeight = 150.0f * (Tier + 1);
		const FVector TierCentre = Centre + Out * (Offset + Tier * 400.0f);
		if (bBuildStructure)
		{
			GetGroup(FString::Printf(TEXT("Stand%d"), StyleIndex % 4), CubeMesh, StandColor, true)->AddInstance(
				FTransform(StandYaw, TierCentre + FVector(0, 0, TierHeight * 0.5f), FVector(Length / 100.0f, 4.0f, TierHeight / 100.0f)), true);
		}
		for (float S = -Length * 0.5f + 80.0f; S < Length * 0.5f - 80.0f; S += Random.FRandRange(85.0f, 120.0f))
		{
			if (Random.FRand() < 0.12f)
			{
				continue;	// empty seat
			}
			AddSpectator(TierCentre + Forward * S + Out * Random.FRandRange(-60.0f, 60.0f) + FVector(0, 0, TierHeight), FaceYaw, Random);
		}
	}

	if (bBuildStructure)
	{
		// roof on pillars at the back
		const FVector RoofCentre = Centre + Out * (Offset + 600.0f) + FVector(0, 0, 1050.0f);
		GetGroup(TEXT("StandRoof"), CubeMesh, FLinearColor(0.85f, 0.85f, 0.85f), true)->AddInstance(
			FTransform(FRotator(0.0f, StandYaw.Yaw, 0.0f), RoofCentre, FVector(Length / 100.0f, 19.0f, 0.3f)), true);
		for (float S = -Length * 0.5f + 100.0f; S <= Length * 0.5f; S += 1500.0f)
		{
			GetGroup(TEXT("StandPillar"), CylinderMesh, FLinearColor(0.2f, 0.2f, 0.22f), true)->AddInstance(
				FTransform(FRotator::ZeroRotator, Centre + Forward * S + Out * (Offset + 1500.0f) + FVector(0, 0, 525.0f), FVector(0.35f, 0.35f, 10.5f)), true);
		}
	}
}

void AURAmbientLife::BuildStuntCrowd(AURFreeRoamWorld* FreeRoam)
{
	// two bleachers on the north side of the stunt park, either side of the entrance road, watching the kicker lane
	const FBox2D Park = FreeRoam->GetStuntParkArea();
	const FTransform World = FreeRoam->GetActorTransform();
	const FVector Forward = World.TransformVectorNoScale(FVector::ForwardVector);
	const FVector Out = World.TransformVectorNoScale(FVector::RightVector);
	const float FrontY = Park.Max.Y - 3200.0f;
	const float EntranceX = Park.GetCenter().X;
	const int32 Before = Spectators.Num();
	BuildBleacher(FVector(EntranceX - 12000.0f, FrontY, 0.0f), Forward, Out, 11000.0f, true, 5);
	BuildBleacher(FVector(EntranceX + 12000.0f, FrontY, 0.0f), Forward, Out, 11000.0f, true, 6);
	UE_LOG(LogUltimateRacingV2, Log, TEXT("AmbientLife: %d fans at the stunt park"), Spectators.Num() - Before);
}

void AURAmbientLife::BuildTrackside(AURRaceTrack* Track)
{
	using namespace URLife;

	const float Length = Track->GetTrackLength();
	const float Corridor = Track->GetCorridorHalfWidth();

	// crowd on the existing main grandstand (built by the track, left of the main straight)
	BuildStand(Track, 4000.0f, 9000.0f, -1.0f, false, 0);

	// is a rectangle beside the track clear of every other part of the circuit?
	auto IsClear = [Track, Corridor](const FVector& Point, float Margin = 600.0f)
	{
		const float D = Track->GetDistanceAtLocation(Point);
		return FMath::Abs(Track->GetLateralOffset(Point, D)) > Corridor + Margin;
	};

	// extra grandstands where the track is straight enough and there is room
	int32 Built = 0;
	const float StandLength = 6000.0f;
	for (const float Fraction : { 0.30f, 0.48f, 0.66f, 0.84f, 0.40f, 0.75f })
	{
		if (Built >= 4)
		{
			break;
		}
		const float Start = Length * Fraction;
		if (Start < 15000.0f && Start + StandLength > 2000.0f)
		{
			continue;	// main straight already has one
		}
		const FVector DirA = Track->GetDirectionAtDistance(Start);
		const FVector DirB = Track->GetDirectionAtDistance(Start + StandLength);
		if (FVector::DotProduct(DirA, DirB) < 0.93f)
		{
			continue;
		}
		for (const float Side : { 1.0f, -1.0f })
		{
			const float Mid = Start + StandLength * 0.5f;
			const FVector Centre = Track->GetLocationAtDistance(Mid);
			const FVector Forward = Track->GetDirectionAtDistance(Mid).GetSafeNormal2D();
			const FVector Out = FVector(-Forward.Y, Forward.X, 0.0f) * Side;
			bool bClear = true;
			for (const float S : { -0.5f, -0.25f, 0.0f, 0.25f, 0.5f })
			{
				for (const float Depth : { 900.0f, 1700.0f, 2500.0f })
				{
					bClear &= IsClear(Centre + Forward * (S * StandLength) + Out * (Corridor + Depth));
				}
			}
			if (bClear)
			{
				BuildStand(Track, Start, StandLength, Side, true, Built + 1);
				++Built;
				break;
			}
		}
	}

	// flags on poles and trackside boards
	FRandomStream Random(99);
	int32 FlagIndex = 0;
	for (float D = 600.0f; D < Length; D += 14000.0f)
	{
		const float Side = (FlagIndex % 2 == 0) ? 1.0f : -1.0f;
		const FVector Centre = Track->GetLocationAtDistance(D);
		const FVector Out = Track->GetRightAtDistance(D).GetSafeNormal2D() * Side;
		const FVector Base = Centre + Out * (Corridor + 250.0f);
		if (!IsClear(Base + Out * 100.0f, 200.0f))
		{
			++FlagIndex;
			continue;
		}
		GetGroup(TEXT("FlagPole"), CylinderMesh, FLinearColor(0.8f, 0.8f, 0.8f), true, 80000.0f)->AddInstance(
			FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, 400.0f), FVector(0.1f, 0.1f, 8.0f)), true);
		const int32 Colour = FlagIndex % (UE_ARRAY_COUNT(Accents));
		FFlag& Flag = Flags.AddDefaulted_GetRef();
		Flag.Top = Base + FVector(0, 0, 740.0f);
		Flag.Phase = Random.FRandRange(0.0f, 10.0f);
		Flag.Cloth = AddPart(GetGroup(FString::Printf(TEXT("Flag%d"), Colour), CubeMesh, Accents[Colour], true, 80000.0f), FVector(80.0f, 0, 0), FVector(1.6f, 0.03f, 1.0f));
		++FlagIndex;
	}

	int32 BoardIndex = 0;
	for (float D = 1800.0f; D < Length; D += 22000.0f)
	{
		const float Side = (BoardIndex % 2 == 0) ? -1.0f : 1.0f;
		const FVector Centre = Track->GetLocationAtDistance(D);
		const FVector Forward = Track->GetDirectionAtDistance(D).GetSafeNormal2D();
		const FVector Out = FVector(-Forward.Y, Forward.X, 0.0f) * Side;
		const FVector Base = Centre + Out * (Corridor + 450.0f);
		++BoardIndex;
		if (!IsClear(Base + Forward * 500.0f, 300.0f) || !IsClear(Base - Forward * 500.0f, 300.0f))
		{
			continue;
		}
		const FRotator Yaw(0.0f, Forward.Rotation().Yaw, 0.0f);
		const int32 Colour = BoardIndex % (UE_ARRAY_COUNT(Accents) - 1);
		GetGroup(FString::Printf(TEXT("Board%d"), Colour), CubeMesh, Accents[Colour], true, 120000.0f)->AddInstance(
			FTransform(Yaw, Base + FVector(0, 0, 190.0f), FVector(10.0f, 0.25f, 2.6f)), true);
		// white stripe "lettering" panel facing the track
		GetGroup(TEXT("BoardStripe"), CubeMesh, FLinearColor(0.9f, 0.9f, 0.9f), false, 60000.0f)->AddInstance(
			FTransform(Yaw, Base - Out * 16.0f + FVector(0, 0, 190.0f), FVector(7.0f, 0.05f, 0.7f)), true);
	}

	UE_LOG(LogUltimateRacingV2, Log, TEXT("AmbientLife: %d spectators, %d extra grandstands, %d flags"), Spectators.Num(), Built, Flags.Num());
}

void AURAmbientLife::BuildSky(const FVector& Centre, float Spread)
{
	using namespace URLife;

	FRandomStream Random(2026);
	for (int32 Index = 0; Index < NumBalloons; ++Index)
	{
		FFloater& Balloon = Floaters.AddDefaulted_GetRef();
		Balloon.Centre = Centre + FVector(Random.FRandRange(-Spread, Spread) * 0.5f, Random.FRandRange(-Spread, Spread) * 0.5f, Random.FRandRange(14000.0f, 38000.0f));
		Balloon.Radius = Random.FRandRange(10000.0f, 40000.0f);
		Balloon.Angle = Random.FRandRange(0.0f, 2.0f * PI);
		Balloon.AngularSpeed = Random.FRandRange(0.006f, 0.014f) * (Random.FRand() < 0.5f ? -1.0f : 1.0f);
		Balloon.Bob = Random.FRandRange(150.0f, 400.0f);
		Balloon.Phase = Random.FRandRange(0.0f, 10.0f);

		const int32 Main = Index % (UE_ARRAY_COUNT(Accents) - 1);
		const int32 Band = (Index * 3 + 2) % UE_ARRAY_COUNT(Accents);
		Balloon.Parts.Add(AddPart(GetGroup(FString::Printf(TEXT("Balloon%d"), Main), SphereMesh, Accents[Main], true), FVector(0, 0, 0), FVector(16.0f, 16.0f, 19.0f)));
		Balloon.Parts.Add(AddPart(GetGroup(FString::Printf(TEXT("BalloonBand%d"), Band), SphereMesh, Accents[Band], false), FVector(0, 0, 120.0f), FVector(16.3f, 16.3f, 5.0f)));
		Balloon.Parts.Add(AddPart(GetGroup(TEXT("BalloonBasket"), CubeMesh, FLinearColor(0.25f, 0.13f, 0.05f), true), FVector(0, 0, -1250.0f), FVector(1.8f, 1.8f, 1.3f)));
	}

	for (int32 Flock = 0; Flock < NumFlocks; ++Flock)
	{
		const FVector FlockCentre = Centre + FVector(Random.FRandRange(-Spread, Spread) * 0.3f, Random.FRandRange(-Spread, Spread) * 0.3f, Random.FRandRange(2500.0f, 6000.0f));
		const float FlockRadius = Random.FRandRange(2500.0f, 6000.0f);
		const float FlockSpeed = Random.FRandRange(0.18f, 0.3f) * (Random.FRand() < 0.5f ? -1.0f : 1.0f);
		for (int32 Bird = 0; Bird < 9; ++Bird)
		{
			FFloater& B = Floaters.AddDefaulted_GetRef();
			B.bBird = true;
			B.Centre = FlockCentre + FVector(Random.FRandRange(-500.0f, 500.0f), Random.FRandRange(-500.0f, 500.0f), Random.FRandRange(-300.0f, 300.0f));
			B.Radius = FlockRadius + Random.FRandRange(-400.0f, 400.0f);
			B.Angle = Random.FRandRange(0.0f, 0.6f);
			B.AngularSpeed = FlockSpeed;
			B.Bob = Random.FRandRange(50.0f, 150.0f);
			B.Phase = Random.FRandRange(0.0f, 10.0f);
			UInstancedStaticMeshComponent* Dark = GetGroup(TEXT("Birds"), CubeMesh, FLinearColor(0.03f, 0.03f, 0.035f), false, 40000.0f);
			B.Parts.Add(AddPart(Dark, FVector::ZeroVector, FVector(0.32f, 0.08f, 0.07f)));
			B.Parts.Add(AddPart(Dark, FVector(0, 22.0f, 0), FVector(0.14f, 0.42f, 0.015f)));
			B.Parts.Add(AddPart(Dark, FVector(0, -22.0f, 0), FVector(0.14f, 0.42f, 0.015f)));
		}
	}
}

// ------------------------------------------------------------------------------------------------
// animation
// ------------------------------------------------------------------------------------------------

void AURAmbientLife::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bBuilt)
	{
		if (AURFreeRoamWorld* FreeRoam = AURFreeRoamWorld::Find(this))
		{
			BuildPedestrians(FreeRoam);
			BuildStuntCrowd(FreeRoam);
			BuildSky(FreeRoam->GetActorLocation(), 160000.0f);
			UE_LOG(LogUltimateRacingV2, Log, TEXT("AmbientLife: %d pedestrians, %d balloons and birds"), Pedestrians.Num(), Floaters.Num());
		}
		else if (AURRaceTrack* Track = AURRaceTrack::FindTrack(this))
		{
			if (Track->GetTrackLength() <= 0.0f)
			{
				return;	// not built yet
			}
			BuildTrackside(Track);
			FVector Centre = FVector::ZeroVector;
			for (int32 Index = 0; Index < 8; ++Index)
			{
				Centre += Track->GetLocationAtDistance(Track->GetTrackLength() * Index / 8.0f) / 8.0f;
			}
			BuildSky(Centre, 90000.0f);
		}
		bBuilt = true;
		CreateRealPeople();
		UE_LOG(LogUltimateRacingV2, Log, TEXT("AmbientLife: %d animated people near the camera (pool)"), RealPeople.Num());
		FlushGroups();
	}

	UpdateTimer -= DeltaSeconds;
	if (UpdateTimer > 0.0f)
	{
		return;
	}
	const float Step = URLife::UpdateInterval - UpdateTimer;
	UpdateTimer = URLife::UpdateInterval;

	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	const FVector ViewLocation = Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
	const float Time = GetWorld()->GetTimeSeconds();

	CarRefreshTimer -= Step;
	if (CarRefreshTimer <= 0.0f)
	{
		CarRefreshTimer = 0.25f;
		CarLocations.Reset();
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			CarLocations.Add(It->GetActorLocation());
		}
	}

	AssignTimer -= Step;
	if (AssignTimer <= 0.0f)
	{
		AssignTimer = 0.25f;
		AssignRealPeople(Time, ViewLocation, Camera ? Camera->GetCameraRotation().Vector() : FVector::ForwardVector);
	}

	UpdatePedestrians(Time, Step, ViewLocation);
	UpdateSpectators(Time, Step, ViewLocation);
	UpdateFlags(Time);
	UpdateFloaters(Time, Step);
	FlushGroups();
}

FTransform AURAmbientLife::GetPedestrianFrame(const FPedestrian& Ped, float Time, float* OutStride) const
{
	const FVector2D Size = Ped.Path.GetSize();

	// point on the rectangle
	float T = Ped.T;
	FVector2D P;
	FVector2D Dir;
	if (T < Size.X)                   { P = FVector2D(Ped.Path.Min.X + T, Ped.Path.Min.Y);                     Dir = FVector2D(1, 0); }
	else if ((T -= Size.X) < Size.Y)  { P = FVector2D(Ped.Path.Max.X, Ped.Path.Min.Y + T);                     Dir = FVector2D(0, 1); }
	else if ((T -= Size.Y) < Size.X)  { P = FVector2D(Ped.Path.Max.X - T, Ped.Path.Max.Y);                     Dir = FVector2D(-1, 0); }
	else                              { T -= Size.X; P = FVector2D(Ped.Path.Min.X, Ped.Path.Max.Y - T);        Dir = FVector2D(0, -1); }
	if (Ped.Speed < 0.0f)
	{
		Dir = -Dir;
	}
	const float Stride = Time * FMath::Abs(Ped.Speed) * 0.055f + Ped.Phase;
	if (OutStride)
	{
		*OutStride = Stride;
	}
	return FTransform(FRotator(0.0f, FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)), 0.0f), FVector(P, Ped.Z));
}

void AURAmbientLife::UpdatePedestrians(float Time, float DeltaSeconds, const FVector& ViewLocation)
{
	// the mannequin walk cycle covers about this much ground per second at play rate 1
	static constexpr float WalkAnimSpeed = 150.0f;

	for (FPedestrian& Ped : Pedestrians)
	{
		const FVector2D Size = Ped.Path.GetSize();
		const float Perimeter = 2.0f * (Size.X + Size.Y);

		Ped.T = FMath::Fmod(Ped.T + Ped.Speed * DeltaSeconds + Perimeter, Perimeter);

		// only animate people the camera can see
		const FVector2D Centre = Ped.Path.GetCenter();
		if (FVector2D::DistSquared(Centre, FVector2D(ViewLocation)) > FMath::Square(30000.0f + Size.X))
		{
			continue;
		}

		float Stride = 0.0f;
		FTransform Frame = GetPedestrianFrame(Ped, Time, &Stride);
		if (Ped.Slot != INDEX_NONE)
		{
			// real person: the mesh faces +Y, so turn it to walk along the frame's X
			RealPeople[Ped.Slot]->SetWorldLocationAndRotation(Frame.GetLocation(), FRotator(0.0f, Frame.Rotator().Yaw - 90.0f, 0.0f));
			PlaySlotAnim(Ped.Slot, 1, FMath::Abs(Ped.Speed) / WalkAnimSpeed, Ped.Phase * 0.37f);
			continue;
		}
		Frame.AddToTranslation(FVector(0.0f, 0.0f, FMath::Abs(FMath::Sin(Stride)) * 3.5f));
		const FRotator Sway(0.0f, 0.0f, FMath::Sin(Stride) * 3.0f);
		for (const FPart& Part : Ped.Parts)
		{
			SetPart(Part, Frame, FVector::ZeroVector, Sway);
		}
	}
}

void AURAmbientLife::UpdateSpectators(float Time, float DeltaSeconds, const FVector& ViewLocation)
{
	for (FSpectator& Fan : Spectators)
	{
		if (FVector::DistSquared(Fan.Base, ViewLocation) > FMath::Square(45000.0f))
		{
			continue;
		}

		// cheer when a car is close
		float Target = 0.12f;
		for (const FVector& Car : CarLocations)
		{
			const float DistSq = FVector::DistSquared2D(Car, Fan.Base);
			if (DistSq < FMath::Square(9000.0f))
			{
				Target = FMath::Max(Target, 1.0f - FMath::Sqrt(DistSq) / 9000.0f);
			}
		}
		Fan.Excitement = FMath::FInterpTo(Fan.Excitement, Target, DeltaSeconds, Target > Fan.Excitement ? 6.0f : 0.8f);

		if (Fan.Slot != INDEX_NONE)
		{
			// real fan: idles and looks around, jumps up and down when the cars come by
			const float LookYaw = Fan.Yaw + FMath::Sin(Time * 0.5f + Fan.Phase) * 14.0f;
			RealPeople[Fan.Slot]->SetWorldLocationAndRotation(Fan.Base, FRotator(0.0f, LookYaw - 90.0f, 0.0f));
			const bool bCheer = Fan.Excitement > 0.35f && CheerAnim;
			PlaySlotAnim(Fan.Slot, bCheer ? 2 : 0, bCheer ? FMath::Lerp(0.9f, 1.3f, FMath::Frac(Fan.Phase)) : FMath::Lerp(0.8f, 1.1f, FMath::Frac(Fan.Phase)), Fan.Phase * 0.53f);
			continue;
		}

		const float Rate = FMath::Lerp(2.0f, 9.0f, Fan.Excitement);
		const float Jump = FMath::Max(0.0f, FMath::Sin(Time * Rate + Fan.Phase)) * FMath::Lerp(2.0f, 38.0f, Fan.Excitement);
		const FTransform Frame(FRotator(0.0f, Fan.Yaw + FMath::Sin(Time * 0.7f + Fan.Phase) * 10.0f, 0.0f), Fan.Base + FVector(0, 0, Jump));
		for (int32 Index = 0; Index < Fan.Parts.Num(); ++Index)
		{
			// arm waves faster when excited
			const FRotator Wave = Index == 2 ? FRotator(0.0f, 0.0f, FMath::Sin(Time * Rate * 1.3f + Fan.Phase) * FMath::Lerp(10.0f, 40.0f, Fan.Excitement)) : FRotator::ZeroRotator;
			SetPart(Fan.Parts[Index], Frame, FVector::ZeroVector, Wave);
		}
	}
}

void AURAmbientLife::UpdateFlags(float Time)
{
	for (FFlag& Flag : Flags)
	{
		const float Flutter = FMath::Sin(Time * 3.1f + Flag.Phase) * 14.0f + FMath::Sin(Time * 7.3f + Flag.Phase * 2.0f) * 5.0f;
		const FTransform Frame(FRotator(0.0f, URLife::WindYaw + Flutter, 0.0f), Flag.Top);
		SetPart(Flag.Cloth, Frame, FVector::ZeroVector, FRotator(FMath::Sin(Time * 5.0f + Flag.Phase) * 4.0f, 0.0f, 0.0f));
	}
}

void AURAmbientLife::UpdateFloaters(float Time, float DeltaSeconds)
{
	for (FFloater& Floater : Floaters)
	{
		Floater.Angle += Floater.AngularSpeed * DeltaSeconds;
		const FVector Offset(FMath::Cos(Floater.Angle) * Floater.Radius, FMath::Sin(Floater.Angle) * Floater.Radius, FMath::Sin(Time * 0.3f + Floater.Phase) * Floater.Bob);
		if (!Floater.bBird)
		{
			const FTransform Frame(FRotator(0.0f, Time * 3.0f + Floater.Phase * 30.0f, 0.0f), Floater.Centre + Offset);
			for (const FPart& Part : Floater.Parts)
			{
				SetPart(Part, Frame);
			}
			continue;
		}

		// birds fly tangent to their circle and flap
		const float Heading = FMath::RadiansToDegrees(Floater.Angle) + (Floater.AngularSpeed > 0.0f ? 90.0f : -90.0f);
		const FTransform Frame(FRotator(0.0f, Heading, Floater.AngularSpeed > 0.0f ? -12.0f : 12.0f), Floater.Centre + Offset);
		const float Flap = FMath::Sin(Time * 14.0f + Floater.Phase) * 35.0f;
		SetPart(Floater.Parts[0], Frame);
		SetPart(Floater.Parts[1], Frame, FVector::ZeroVector, FRotator(0.0f, 0.0f, Flap));
		SetPart(Floater.Parts[2], Frame, FVector::ZeroVector, FRotator(0.0f, 0.0f, -Flap));
	}
}
