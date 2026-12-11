// Ultimate Racing V2 - ambient life: pedestrians, cheering crowds, flags, billboards, hot-air balloons and birds.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "URAmbientLife.generated.h"

class UInstancedStaticMeshComponent;
class USkeletalMeshComponent;
class USkeletalMesh;
class UAnimSequence;
class UStaticMesh;
class UMaterialInterface;
class AURRaceTrack;
class AURFreeRoamWorld;

/**
 *  Makes the generated worlds feel inhabited. Everything is instanced engine basic shapes animated from C++
 *  (no skeletal meshes or external assets needed):
 *  - free roam: pedestrians walking around every city block
 *  - race tracks: extra grandstands with a crowd that bobs and jumps when cars pass, flags along the track, trackside boards
 *  - free roam: a crowd in bleachers along the stunt park
 *  - both: hot-air balloons drifting overhead and flocks of birds
 *  Animation updates are throttled (~30 Hz) and limited to what is near the camera.
 *  Real people: the people closest to the camera are swapped for skinned, animated mannequins (Epic's UE template
 *  characters) tinted in their clothes colour - walking pedestrians, idling or jumping fans. Everyone further away stays
 *  an instanced shape, so the crowd can be thousands strong for the cost of a small pool of skeletal meshes.
 */
UCLASS()
class AURAmbientLife : public AActor
{
	GENERATED_BODY()

public:

	AURAmbientLife();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Spawns one into the world if there is none */
	static AURAmbientLife* Ensure(const UObject* WorldContext);

	int32 GetNumPedestrians() const { return Pedestrians.Num(); }
	int32 GetNumSpectators() const { return Spectators.Num(); }
	int32 GetNumRealPeopleShown() const;

protected:

	UPROPERTY(EditAnywhere, Category = "Life") int32 PedestriansPerBlock = 9;
	UPROPERTY(EditAnywhere, Category = "Life") int32 NumBalloons = 6;
	UPROPERTY(EditAnywhere, Category = "Life") int32 NumFlocks = 4;

	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY() TObjectPtr<UStaticMesh> SphereMesh;

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Groups;

	/** Skinned people near the camera */
	/** Animated skeletal people near the camera (fewer on tablets / phones) */
	UPROPERTY(EditAnywhere, Category = "Life") int32 NumRealPeople = (PLATFORM_IOS || PLATFORM_ANDROID) ? 24 : 60;
	UPROPERTY(EditAnywhere, Category = "Life") float RealPeopleRange = 7000.0f;

	UPROPERTY() TArray<TObjectPtr<USkeletalMesh>> PeopleMeshes;
	UPROPERTY() TObjectPtr<UAnimSequence> IdleAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> WalkAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> CheerAnim;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> RealPeople;

private:

	/** A body part instance: which group and which instance index */
	struct FPart
	{
		UInstancedStaticMeshComponent* Group = nullptr;
		int32 Instance = INDEX_NONE;
		FVector Offset = FVector::ZeroVector;	// local to the owner (person / balloon / bird)
		FVector Scale = FVector::OneVector;
	};

	struct FPedestrian
	{
		FBox2D Path;		// rectangle walked around (world XY)
		float T = 0.0f;		// distance along the perimeter
		float Speed = 120.0f;	// cm/s, negative walks the other way
		float Phase = 0.0f;
		float Z = 0.0f;
		float Height = 1.0f;
		int32 Shirt = 0;
		int32 Slot = INDEX_NONE;	// real person slot while near the camera
		TArray<FPart, TInlineAllocator<3>> Parts;
	};

	struct FSpectator
	{
		FVector Base;
		float Yaw = 0.0f;
		float Phase = 0.0f;
		float Excitement = 0.0f;
		float Height = 1.0f;
		int32 Shirt = 0;
		int32 Slot = INDEX_NONE;
		TArray<FPart, TInlineAllocator<3>> Parts;
	};

	struct FRealSlot
	{
		bool bFan = false;
		int32 Owner = INDEX_NONE;	// index into Pedestrians or Spectators
		int32 AnimState = -1;		// 0 idle, 1 walk, 2 cheer
	};

	struct FFlag
	{
		FVector Top;
		float Yaw = 0.0f;
		float Phase = 0.0f;
		FPart Cloth;
	};

	struct FFloater	// balloon or bird
	{
		FVector Centre;
		float Radius = 0.0f;
		float Angle = 0.0f;
		float AngularSpeed = 0.0f;
		float Bob = 0.0f;
		float Phase = 0.0f;
		bool bBird = false;
		TArray<FPart, TInlineAllocator<3>> Parts;
	};

	UInstancedStaticMeshComponent* GetGroup(const FString& Key, UStaticMesh* Mesh, const FLinearColor& Color, bool bShadows, float CullDistance = 0.0f);
	FPart AddPart(UInstancedStaticMeshComponent* Group, const FVector& Offset, const FVector& Scale);

	void BuildPedestrians(AURFreeRoamWorld* World);
	void BuildTrackside(AURRaceTrack* Track);
	void BuildStand(AURRaceTrack* Track, float StartDistance, float Length, float Side, bool bBuildStructure, int32 StyleIndex);
	void AddSpectator(const FVector& Base, float Yaw, FRandomStream& Random);
	void BuildSky(const FVector& Centre, float Spread);
	/** Tiered seating with fans facing along -Out; Centre is the front edge at ground level */
	void BuildBleacher(const FVector& Centre, const FVector& Forward, const FVector& Out, float Length, bool bBuildStructure, int32 StyleIndex);
	void BuildStuntCrowd(AURFreeRoamWorld* World);

	/** Real people pool: create the components, (re)assign them to the nearest people */
	void CreateRealPeople();
	void AssignRealPeople(float Time, const FVector& ViewLocation, const FVector& ViewDirection);
	void ReleaseSlot(int32 SlotIndex);
	void PlaySlotAnim(int32 SlotIndex, int32 State, float PlayRate, float Phase);
	FTransform GetPedestrianFrame(const FPedestrian& Ped, float Time, float* OutStride = nullptr) const;
	void HidePart(const FPart& Part);

	void UpdatePedestrians(float Time, float DeltaSeconds, const FVector& ViewLocation);
	void UpdateSpectators(float Time, float DeltaSeconds, const FVector& ViewLocation);
	void UpdateFlags(float Time);
	void UpdateFloaters(float Time, float DeltaSeconds);

	void SetPart(const FPart& Part, const FTransform& Frame, const FVector& ExtraOffset = FVector::ZeroVector, const FRotator& ExtraRotation = FRotator::ZeroRotator);
	void FlushGroups();

	TArray<FPedestrian> Pedestrians;
	TArray<FSpectator> Spectators;
	TArray<FFlag> Flags;
	TArray<FFloater> Floaters;

	TArray<FRealSlot> Slots;
	float AssignTimer = 0.0f;

	TSet<UInstancedStaticMeshComponent*> DirtyGroups;
	TArray<FVector> CarLocations;
	float CarRefreshTimer = 0.0f;
	float UpdateTimer = 0.0f;
	bool bBuilt = false;
};
