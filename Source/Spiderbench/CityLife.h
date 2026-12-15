// City life on the imported browser city: traffic on the browser game's own road network (Data/citylife.json, exported
// from spiderbench/src/world/npc/roads.js: lanes, Bezier turn connectors, bridge heights, NYC signal phases) with IDM car
// following and red-light stops, drawn as one instanced mesh per vehicle model (/Game/CityLife/Vehicles, per-instance
// paint tint), and Rocketbox pedestrians walking the sidewalk loops around the blocks (/Game/CityLife/People).
// Only a ring around the player is alive: cars / people that fall too far behind are re-placed near him.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CityLife.generated.h"

class UInstancedStaticMeshComponent;
class USkeletalMeshComponent;
class USkeletalMesh;
class UAnimSequence;
class UStaticMesh;
class UMaterialInterface;

UCLASS()
class SPIDERBENCH_API ACityLife : public AActor
{
	GENERATED_BODY()

public:
	ACityLife();
	virtual void Tick(float DeltaTime) override;
	// a storefront to look at: a point on sidewalk loop (I mod loops) at perimeter fraction F, pushed Lat cm toward the
	// curb, and the direction from there to the buildings (inspection camera)
	bool SampleShopfront(int32 I, float F, float Lat, FVector& OutPos, FVector& OutToShop) const;
	// a moving car to look at (I mod cars, City Sample cars first): position and heading (inspection camera)
	bool CarPose(int32 I, FVector& OutPos, float& OutYaw) const;
	// the boss fight (BruteFight.h): take a car off the road (its meshes, materials and transform; it comes back later out
	// of sight), find one, find a street spot, and make people near a danger run
	struct FGrabbedCar { TArray<UStaticMesh*> Meshes; TArray<TArray<UMaterialInterface*>> Mats; FTransform T; };
	bool GrabCar(const FVector& Near, float MaxD, FGrabbedCar& Out);
	bool NearestCar(const FVector& Near, float MaxD, FVector& Out) const;
	bool StreetPoint(const FVector& Near, float MinD, float MaxD, bool bBig, FVector& OutPos, FVector& OutDir) const;
	bool RoadAhead(const FVector& Near, const FVector& Dir, float Ahead, FVector& Out) const;   // a point further down the nearest lane heading along Dir
	float RoadDist(const FVector& P) const;   // 2D distance to the nearest lane centre line
	void SetThreat(const FVector& P, float R, float Seconds) { ThreatP = P; ThreatR = R; ThreatT = Seconds; }

	UPROPERTY(EditAnywhere, Category = "Life") int32 NumCars = 360;
	UPROPERTY(EditAnywhere, Category = "Life") float CarRadius = 22000.f;   // cm around the player
	UPROPERTY(EditAnywhere, Category = "Life") int32 NumPeds = 300;
	UPROPERTY(EditAnywhere, Category = "Life") float PedRadius = 9000.f;

protected:
	virtual void BeginPlay() override;

private:
	struct FConn { int32 To = -1; TArray<FVector> P; TArray<float> Cum; float Len = 0.f; TCHAR Turn = 'S'; };
	struct FLane
	{
		FVector2D A, D; float Len = 0.f, Y0 = 0.f, Y1 = 0.f, Stop = 0.f;
		int32 Node = -1;   // the intersection this lane ends at
		uint8 Sig = 0;   // 0 none, 1 grid avenue, 2 grid street, 3 map avenue, 4 map street
		bool bBig = false;   // avenue / wide street: buses and trucks allowed
		TArray<FConn> Out;
	};
	struct FCar
	{
		int32 Lane = 0, Conn = -1, Next = -1;   // Conn >= 0: driving the turn connector Lane.Out[Conn]
		float S = 0.f, V = 0.f, V0 = 12.f, HalfLen = 2.5f, Spin = 0.f, Fade = 0.f;
		float StopT = 0.f;   // seconds standing still (gridlock breaker)
		int32 Model = 0, Inst = 0, PartInst = -1;   // PartInst: this car's slot in its type's glass / brake / wheel meshes
		FVector Pos = FVector::ZeroVector; float Yaw = 0.f;
		bool bTeleport = true;   // just placed: no previous transform (no motion vector) on its next update
		float GoneT = 0.f;       // > 0: taken by the boss fight, off the road
	};
	struct FLoop { FVector2D Min, Max; float Y = 0.f; };
	struct FPed
	{
		TObjectPtr<USkeletalMeshComponent> Comp = nullptr;
		int32 Loop = 0; float U = 0.f, Dir = 1.f, Lat = 0.f, Speed = 1.3f; bool bIdle = false;
		int32 Mesh = 0, Walk = 0; float BaseSpeed = 130.f;
		bool bCross = false; FVector CrossA = FVector::ZeroVector, CrossB = FVector::ZeroVector; float CrossT = 0.f;
		int32 NextLoop = 0; float NextU = 0.f;
		float CheerT = 0.f;   // > 0: waving / cheering / clapping at Spider-Man
		float ReactIn = 0.f;   // > 0: has seen him, starts cheering when this runs out (ripples outward from him)
		float Cooldown = 0.f;   // > 0: cheered recently, carries on walking
		float CheerYaw = 0.f;   // facing while cheering (turns toward him)
		float FleeT = 0.f;      // > 0: running from the danger
	};
	float CornerU(const FLoop& L, int32 K) const;
	bool InView(const FVector& P, float MaxDist) const;
	bool Seen(const FVector& P, float MaxDist) const;   // in the view cone and not hidden behind a building
	bool StreetClear(const FVector& A, const FVector& B) const;   // no car coming at this crosswalk
	void RefreshCandidates();   // sidewalk loops / lanes around where the player is heading (spawn spots)
	void SetGait(FPed& P, bool bRun);

	// City Sample Vehicles: one body mesh per paint variant (a Model), shared glass / brakes / 4 wheels per type
	struct FVehType { TArray<UInstancedStaticMeshComponent*> Rigid; UInstancedStaticMeshComponent* Wheel[4] = {}; FVector Hub[4]; float R = 35.f; int32 N = 0; };
	bool SetupCitySampleVehicles();
	bool LoadNetwork();
	void SetupVehicles();
	void SetupPeople();
	void ValidateLoops();
	void PlaceCar(FCar& C, const FVector& Around, bool bAnywhere);
	void StepCars(float Dt);
	void PlacePed(FPed& P, const FVector& Around, bool bAnywhere);
	void StepPeds(float Dt);
	int32 Light(uint8 Sig) const;   // 2 green, 1 amber, 0 red
	FVector LanePos(const FLane& L, float S) const;
	FVector ConnPos(const FConn& C, float S, float& OutYaw) const;
	FVector LoopPos(const FLoop& L, float U, float Lat, float& OutYaw) const;
	FVector PlayerLoc() const;

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Models;
	UPROPERTY() TArray<TObjectPtr<USkeletalMesh>> PeopleMeshes;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> WalkM;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> WalkF;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> IdleM;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> IdleF;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> RunM;   // per mesh: its run clip
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> CheerM;   // per mesh: wave, cheer 01, cheer 03, clap
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> PedComps;

	TArray<FLane> Lanes;
	TArray<FLoop> Loops;
	TArray<FCar> Cars;
	TArray<FPed> Peds;
	TArray<TArray<FIntPoint>> Neigh;   // per loop corner (loop*4+k): (loop, corner) straight across a street
	TArray<int32> LoopCand, LaneCand;   // spawn candidates near PedCentre / CarCentre
	FVector PedCentre = FVector(1e9), CarCentre = FVector(1e9);   // a little ahead of the player, along his velocity
	int32 PedBudget = 0, CarBudget = 0;   // respawns left this frame (bounds the visibility traces)
	TArray<FVector> Crossers;          // people on a crosswalk (cars yield to them)
	TArray<bool> bFemale;          // per PeopleMeshes entry
	TArray<FVehType> Types;
	TArray<int32> ModelType;   // per Model: its FVehType, -1 for the old browser models
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> PartComps;
	TArray<float> ModelHalfLen;
	TArray<float> ModelLift;   // cm: raises a model whose lowest point is below its pivot (tyres sinking into the road)
	TArray<FVector> ModelExtent;   // local bounding box half size (cm), for the camera fade
	int32 CamInsideFrames = 0, LoggedFrames = 0;
	TArray<FVector> ModelWheel;   // front axle x, rear axle x, wheel radius (cm; measured from vehicles.glb)
	TArray<bool> ModelBig;
	TArray<float> ModelWeight;
	float GroundZ = 0.f;           // road surface height offset (cm) found by tracing the asphalt
	float Time = 0.f, LogT = 0.f;
	float PedYaw = -90.f;          // mesh forward -> actor +X
	bool bReady = false;
	FVector ThreatP = FVector::ZeroVector; float ThreatR = 0.f, ThreatT = 0.f;
};
