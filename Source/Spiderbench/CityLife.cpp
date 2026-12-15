#include "CityLife.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Engine/World.h"

namespace
{
	// the browser game's Midtown mix (npc/traffic.js pickType): name, weight, big-road only
	struct FModelDef { const TCHAR* Name; float W; bool bBigOnly; };
	const FModelDef GModels[] = {
		{TEXT("bus"), 0.05f, true}, {TEXT("tour"), 0.02f, true}, {TEXT("truck"), 0.12f, false}, {TEXT("van"), 0.08f, false},
		{TEXT("taxi_hy"), 0.07f, false}, {TEXT("taxi_mv"), 0.06f, false}, {TEXT("taxi_gr"), 0.07f, false}, {TEXT("taxi"), 0.03f, false},
		{TEXT("sedan"), 0.08f, false}, {TEXT("sedan2"), 0.08f, false}, {TEXT("hatch"), 0.06f, false}, {TEXT("suv"), 0.08f, false},
		{TEXT("cross"), 0.08f, false}, {TEXT("suv2"), 0.11f, false}, {TEXT("pickup"), 0.07f, false},
	};
	// wheels per model (cm): front axle x, rear axle x, radius (= centre height), measured from the tyre geometry
	FVector WheelFor(const FString& M)
	{
		static const TMap<FString, FVector> W = {
			{TEXT("bus"), FVector(368.8f, -292.8f, 59.3f)}, {TEXT("cross"), FVector(138.f, -128.f, 35.f)}, {TEXT("hatch"), FVector(127.f, -136.f, 31.5f)},
			{TEXT("pickup"), FVector(195.f, -173.f, 40.f)}, {TEXT("sedan"), FVector(147.5f, -134.5f, 33.f)}, {TEXT("sedan2"), FVector(147.f, -131.f, 33.5f)},
			{TEXT("suv"), FVector(150.f, -137.f, 37.f)}, {TEXT("suv2"), FVector(162.5f, -132.5f, 40.f)}, {TEXT("taxi"), FVector(171.5f, -119.5f, 34.5f)},
			{TEXT("taxi_gr"), FVector(148.f, -134.f, 33.f)}, {TEXT("taxi_hy"), FVector(137.f, -133.f, 32.f)}, {TEXT("taxi_mv"), FVector(159.f, -144.f, 35.f)},
			{TEXT("tour"), FVector(341.5f, -310.f, 55.9f)}, {TEXT("truck"), FVector(241.5f, -259.f, 47.f)}, {TEXT("van"), FVector(207.f, -168.f, 36.f)}};
		const FVector* F = W.Find(M);
		return F ? *F : FVector::ZeroVector;
	}
	FLinearColor Lin(uint32 C) { return FLinearColor(FColor((C >> 16) & 255, (C >> 8) & 255, C & 255)); }
	FLinearColor PaintFor(const FString& Model)
	{
		const float R = FMath::FRand();
		if (Model == TEXT("taxi_gr")) return R < 0.3f ? Lin(0x9aae4c) : Lin(0xf5a900);
		if (Model.StartsWith(TEXT("taxi"))) return Lin(0xf5a900);
		if (Model == TEXT("tour")) return Lin(0xb3121a);
		if (Model == TEXT("bus")) return Lin(0xe4e4e0);
		if (Model == TEXT("truck") || Model == TEXT("van")) { const uint32 V[] = {0xd6d6d2, 0xcfccc4, 0xc9c9c7, 0xd9d7d0}; return Lin(V[FMath::RandRange(0, 3)]); }
		if ((Model == TEXT("suv2") && R < 0.7f) || (Model == TEXT("sedan2") && R < 0.4f) || (Model == TEXT("suv") && R < 0.3f)) return Lin(0x0d0e10);
		const uint32 P[] = {0xf2f2f0, 0xe6e6e3, 0x1a1a1c, 0x2b2d30, 0x8d9196, 0xb5b8bc, 0x5d6166, 0x1f2d4a, 0x6e1a1a, 0x9a2420, 0x2f4a3a, 0x7a6a55, 0x30475e, 0xc9c2b2};
		return Lin(P[FMath::RandRange(0, UE_ARRAY_COUNT(P) - 1)]);
	}
	// NYC signal phases (browser props.js phase / roads.js mapPhase)
	int32 GridPhase(float T, bool bAv)
	{
		const float C = FMath::Fmod(FMath::Fmod(T, 40.f) + 40.f, 40.f);
		if (bAv) return C < 22.f ? 2 : C < 25.f ? 1 : 0;
		return C < 26.f ? 0 : C < 37.f ? 2 : C < 39.f ? 1 : 0;
	}
	int32 MapPhase(float T, bool bAv)
	{
		const float C = FMath::Fmod(FMath::Fmod(T, 40.f) + 40.f, 40.f);
		return bAv ? (C < 18.f ? 2 : C < 20.f ? 1 : 0) : (C < 20.f ? 0 : C < 38.f ? 2 : 1);
	}
	const TCHAR* GWalk[] = {TEXT("walk_neutral_01"), TEXT("walk_stroll_01"), TEXT("walk_fast_01")};
	// m/s each clip's feet actually travel at (Asset Lab: root travel per cycle of Microsoft's FBX clips); playing a
	// person at any other speed makes the feet skate. Men / women differ (stride, cadence).
	const float GWalkSpeedM[] = {1.01f, 0.69f, 1.50f}, GWalkSpeedF[] = {1.21f, 0.93f, 1.53f};
	const float GRunSpeedM = 2.88f, GRunSpeedF = 2.77f;
}

ACityLife::ACityLife()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

FVector ACityLife::PlayerLoc() const
{
	const APawn* P = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	return P ? P->GetActorLocation() : FVector::ZeroVector;
}

bool ACityLife::LoadNetwork()
{
	FString Text;
	const FString Path = FPaths::ProjectDir() / TEXT("Data/citylife.json");
	if (!FFileHelper::LoadFileToString(Text, *Path)) { UE_LOG(LogTemp, Warning, TEXT("SB_LIFE no %s"), *Path); return false; }
	TSharedPtr<FJsonObject> J;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid()) return false;
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("lanes")))
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FLane L;
		const TArray<TSharedPtr<FJsonValue>>& A = O->GetArrayField(TEXT("a"));
		const TArray<TSharedPtr<FJsonValue>>& D = O->GetArrayField(TEXT("d"));
		L.A = FVector2D(A[0]->AsNumber(), A[1]->AsNumber()) * 100.f;
		L.Y0 = A[2]->AsNumber() * 100.f;
		L.D = FVector2D(D[0]->AsNumber(), D[1]->AsNumber()).GetSafeNormal();
		L.Len = O->GetNumberField(TEXT("len")) * 100.f;
		L.Y1 = O->GetNumberField(TEXT("y1")) * 100.f;
		L.Stop = O->GetNumberField(TEXT("stop")) * 100.f;
		L.Sig = (uint8)O->GetIntegerField(TEXT("sig"));
		O->TryGetNumberField(TEXT("node"), L.Node);
		const FString Kind = O->GetStringField(TEXT("kind"));
		L.bBig = Kind == TEXT("av") || Kind == TEXT("ws") || Kind.StartsWith(TEXT("dg")) || Kind == TEXT("br");
		for (const TSharedPtr<FJsonValue>& CV : O->GetArrayField(TEXT("out")))
		{
			const TSharedPtr<FJsonObject> CO = CV->AsObject();
			FConn C;
			C.To = CO->GetIntegerField(TEXT("to"));
			FString T; if (CO->TryGetStringField(TEXT("turn"), T) && T.Len()) C.Turn = T[0];
			const TArray<TSharedPtr<FJsonValue>>& P = CO->GetArrayField(TEXT("p"));
			for (int32 i = 0; i + 2 < P.Num(); i += 3)
			{
				const FVector Q(P[i]->AsNumber() * 100.f, P[i + 1]->AsNumber() * 100.f, P[i + 2]->AsNumber() * 100.f);
				C.Len += C.P.Num() ? FVector::Dist2D(C.P.Last(), Q) : 0.f;
				C.Cum.Add(C.Len);
				C.P.Add(Q);
			}
			if (C.P.Num() >= 2) L.Out.Add(MoveTemp(C));
		}
		Lanes.Add(MoveTemp(L));
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("loops")))
	{
		const TArray<TSharedPtr<FJsonValue>>& R = V->AsArray();
		FLoop L;
		L.Min = FVector2D(R[0]->AsNumber(), R[1]->AsNumber()) * 100.f;
		L.Max = FVector2D(R[2]->AsNumber(), R[3]->AsNumber()) * 100.f;
		Loops.Add(L);
	}
	return Lanes.Num() > 0;
}

void ACityLife::BeginPlay()
{
	Super::BeginPlay();
	FParse::Value(FCommandLine::Get(), TEXT("Cars="), NumCars);
	FParse::Value(FCommandLine::Get(), TEXT("Peds="), NumPeds);
	FParse::Value(FCommandLine::Get(), TEXT("PedYaw="), PedYaw);
	if (!LoadNetwork()) return;

	// road surface height: trace the asphalt at grid lane midpoints (not bridges) and take the median
	TArray<float> Zs;
	for (int32 i = 0; i < 200 && Zs.Num() < 25; ++i)
	{
		const FLane& L = Lanes[FMath::RandRange(0, Lanes.Num() - 1)];
		if (L.Y0 != 0.f || L.Y1 != 0.f) continue;
		const FVector2D M = L.A + L.D * L.Len * 0.5f;
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, FVector(M, 3000.f), FVector(M, -3000.f), ECC_Visibility) && FMath::Abs(H.ImpactPoint.Z) < 600.f)
			Zs.Add(H.ImpactPoint.Z);
	}
	if (Zs.Num()) { Zs.Sort(); GroundZ = Zs[Zs.Num() / 2]; }

	RefreshCandidates();
	SetupVehicles();
	SetupPeople();
	bReady = true;
	UE_LOG(LogTemp, Display, TEXT("SB_LIFE lanes=%d loops=%d groundZ=%.1f (%d hits) models=%d people=%d cars=%d peds=%d"),
		Lanes.Num(), Loops.Num(), GroundZ, Zs.Num(), Models.Num(), PeopleMeshes.Num(), Cars.Num(), Peds.Num());
}

// ------------------------------------------------------------------ traffic
// City Sample Vehicles (Epic, Fab): cars and vans, Nanite bodies. Paint is a material parameter, not per-instance data,
// so each type gets a few body meshes with their own paint (a Model each); glass, brake pads and the four wheels are
// shared per type and moved with the body, the wheels rolling about their own hubs (the meshes sit in car space).
bool ACityLife::SetupCitySampleVehicles()
{
	struct FDef { const TCHAR* Folder; const TCHAR* Key; float W; bool bVan; bool bOwnPaint = false; };
	const FDef Defs[] = {
		{TEXT("vehicle02_Car"), TEXT("vehCar_vehicle02"), 0.13f, false}, {TEXT("vehicle03_Car"), TEXT("vehCar_vehicle03"), 0.12f, false},
		{TEXT("vehicle05_Car"), TEXT("vehCar_vehicle05"), 0.12f, false}, {TEXT("vehicle06_Car"), TEXT("vehCar_vehicle06"), 0.11f, false},
		{TEXT("vehicle07_Car"), TEXT("vehCar_vehicle07"), 0.10f, false}, {TEXT("vehicle12_Car"), TEXT("vehCar_vehicle12"), 0.20f, false, true},   // the yellow cab (own livery)
		{TEXT("vehicle13_Car"), TEXT("vehCar_vehicle13"), 0.03f, false, true},   // the police car (own livery, light bar)
		{TEXT("vehicle01_Van"), TEXT("vehVan_vehicle01"), 0.09f, true},
		{TEXT("vehicle09_Van"), TEXT("vehVan_vehicle09"), 0.09f, true},
	};
	// the browser game's street mix (taxis are their own model)
	const uint32 CarPaint[] = {0xf2f2f0, 0x1a1a1c, 0x8d9196, 0x1f2d4a, 0x6e1a1a, 0x2f4a3a};
	const uint32 VanPaint[] = {0xf2f2f0, 0xd6d6d2, 0xb5b8bc, 0x2b2d30, 0x1f2d4a, 0x9a2420};
	auto Mesh = [](const FDef& D, const FString& N) { return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/CitySampleVehicles/%s/Mesh/%s.%s"), D.Folder, *N, *N)); };
	auto NewISM = [this](UStaticMesh* SM, const FString& Name, float Cull, bool bCollide)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, FName(*Name));
		C->SetStaticMesh(SM);
		C->SetMobility(EComponentMobility::Movable);
		C->SetHasPerInstancePrevTransforms(true);   // motion vectors: without them TSR smears every moving car
		C->SetCanEverAffectNavigation(false);
		if (bCollide)
		{   // he can land on the roofs (box collision per body, Tools/prep_csv_vehicles.py)
			C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			C->SetCollisionObjectType(ECC_WorldDynamic);
			C->SetCollisionResponseToAllChannels(ECR_Ignore);
			C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		}
		else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCullDistances(0, Cull);
		C->SetupAttachment(Root);
		C->RegisterComponent();
		PartComps.Add(C);
		return C;
	};
	float WSum = 0.f;
	for (const FDef& D : Defs)
	{
		UStaticMesh* Body = Mesh(D, FString::Printf(TEXT("SM_%s_No_Wheel"), D.Key));
		if (!Body) { UE_LOG(LogTemp, Warning, TEXT("SB_LIFE missing City Sample vehicle %s"), D.Folder); continue; }
		FVehType T;
		const TCHAR* WN[4] = {TEXT("Front_L"), TEXT("Front_R"), TEXT("Rear_L"), TEXT("Rear_R")};
		float MinZ = 0.f;
		bool bWheels = true;
		for (int32 w = 0; w < 4; ++w)
		{
			UStaticMesh* WM = Mesh(D, FString::Printf(TEXT("SM_Wheel_%s_%s"), WN[w], D.Key));
			if (!WM) { bWheels = false; break; }
			const FBox B = WM->GetBoundingBox();
			T.Hub[w] = B.GetCenter();
			T.R = (B.Max.Z - B.Min.Z) * 0.5f;
			MinZ = FMath::Min(MinZ, (float)B.Min.Z);
			T.Wheel[w] = NewISM(WM, FString::Printf(TEXT("Whl_%s_%d"), D.Key, w), 20000.f, false);
		}
		if (!bWheels) { UE_LOG(LogTemp, Warning, TEXT("SB_LIFE %s: wheels missing"), D.Folder); continue; }
		if (UStaticMesh* G = Mesh(D, FString::Printf(TEXT("SM_All_Trans_%s"), D.Key))) T.Rigid.Add(NewISM(G, FString::Printf(TEXT("Gls_%s"), D.Key), 30000.f, false));
		if (UStaticMesh* LB = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/CitySampleVehicles/%s/Mesh/Transparent/lightBar_01_trans.lightBar_01_trans"), D.Folder)))
			T.Rigid.Add(NewISM(LB, FString::Printf(TEXT("Bar_%s"), D.Key), 30000.f, false));
		for (const TCHAR* Side : {TEXT("L"), TEXT("R")})
			if (UStaticMesh* Br = Mesh(D, FString::Printf(TEXT("SM_Brake_Pad_%s_%s"), Side, D.Key))) T.Rigid.Add(NewISM(Br, FString::Printf(TEXT("Brk%s_%s"), Side, D.Key), 12000.f, false));
		const int32 Ti = Types.Add(T);
		// the paint slot: a material instance with a BaseColor parameter (MI_Veh_CarPaint)
		int32 PaintSlot = INDEX_NONE;
		for (int32 i = 0; i < Body->GetStaticMaterials().Num(); ++i)
			if (Body->GetStaticMaterials()[i].MaterialSlotName.ToString().Contains(TEXT("carPaint"))) PaintSlot = i;
		const uint32* Pal = D.bVan ? VanPaint : CarPaint;
		const int32 NV = D.bOwnPaint ? 1 : D.bVan ? UE_ARRAY_COUNT(VanPaint) : UE_ARRAY_COUNT(CarPaint);
		for (int32 v = 0; v < NV; ++v)
		{
			UInstancedStaticMeshComponent* C = NewISM(Body, FString::Printf(TEXT("Veh_%s_%d"), D.Key, v), 45000.f, true);
			if (PaintSlot != INDEX_NONE && !D.bOwnPaint)
			{   // baked paints (Tools/make_vehicle_paints.py: palette lookup off, BaseColor = Pal[v]); a runtime BaseColor
				// alone does nothing while the material's "Paint Variation" switch is on
				const FString PN = FString::Printf(TEXT("MI_%s_%d"), D.Key, v);
				if (UMaterialInterface* Mi = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/CityLife/VehiclePaint/%s.%s"), *PN, *PN)))
					C->SetMaterial(PaintSlot, Mi);
				else if (UMaterialInstanceDynamic* MID = C->CreateDynamicMaterialInstance(PaintSlot))
					MID->SetVectorParameterValue(TEXT("BaseColor"), Lin(Pal[v]));
			}
			Models.Add(C);
			ModelType.Add(Ti);
			ModelHalfLen.Add(Body->GetBounds().BoxExtent.X / 100.f);
			ModelLift.Add(FMath::Max(0.f, -MinZ));
			ModelExtent.Add(Body->GetBoundingBox().GetExtent());
			ModelExtent.Last().Z = Body->GetBoundingBox().Max.Z;
			ModelWheel.Add(FVector(0.f, 0.f, T.R));
			ModelBig.Add(false);
			WSum += D.W / NV;
			ModelWeight.Add(WSum);
		}
	}
	if (!Models.Num()) return false;
	for (float& W : ModelWeight) W /= WSum;
	UE_LOG(LogTemp, Display, TEXT("SB_LIFE City Sample Vehicles: %d types, %d paint variants"), Types.Num(), Models.Num());
	return true;
}

void ACityLife::SetupVehicles()
{
	float WSum = 0.f;
	const bool bCsv = !FParse::Param(FCommandLine::Get(), TEXT("OldCars")) && SetupCitySampleVehicles();   // -OldCars: the browser models
	if (!bCsv)
	for (const FModelDef& Def : GModels)
	{
		UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/CityLife/Vehicles/vehicles/StaticMeshes/%s.%s"), Def.Name, Def.Name));
		if (!SM)
		{   // fall back to a registry search (the importer's sub-folder layout)
			IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
			TArray<FAssetData> Found;
			AR.GetAssetsByPath(FName("/Game/CityLife/Vehicles"), Found, true);
			for (const FAssetData& A : Found) if (A.AssetName == FName(Def.Name) && A.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName()) SM = Cast<UStaticMesh>(A.GetAsset());
		}
		if (!SM) { UE_LOG(LogTemp, Warning, TEXT("SB_LIFE missing vehicle %s"), Def.Name); continue; }
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, FName(*FString::Printf(TEXT("Veh_%s"), Def.Name)));
		C->SetStaticMesh(SM);
		C->SetMobility(EComponentMobility::Movable);
		C->SetHasPerInstancePrevTransforms(true);   // motion vectors: without them TSR smears every moving car
		C->SetCanEverAffectNavigation(false);
		C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);   // he can land on the roofs (box collision per model)
		C->SetCollisionObjectType(ECC_WorldDynamic);
		C->SetCollisionResponseToAllChannels(ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		C->NumCustomDataFloats = 8;   // paint rgb, wheel spin angle, front / rear axle x, wheel radius, camera fade
		C->SetCullDistances(0, 45000);
		C->SetupAttachment(Root);
		C->RegisterComponent();
		Models.Add(C);
		ModelHalfLen.Add(SM->GetBounds().BoxExtent.X / 100.f);
		ModelLift.Add(FMath::Max(0.f, -SM->GetBoundingBox().Min.Z));   // Asset Lab: bus / tour bus 8.1 cm, truck 6.2 cm below the road
		ModelExtent.Add(SM->GetBoundingBox().GetExtent());
		ModelExtent.Last().Z = SM->GetBoundingBox().Max.Z;   // from the road (z 0) to the roof
		ModelWheel.Add(WheelFor(Def.Name));
		ModelBig.Add(Def.bBigOnly);
		ModelType.Add(-1);
		WSum += Def.W;
		ModelWeight.Add(WSum);
	}
	if (!Models.Num()) return;
	if (!bCsv) for (float& W : ModelWeight) W /= WSum;
	Cars.SetNum(NumCars);
	const FVector P = PlayerLoc();
	for (FCar& C : Cars) { C.Model = -1; PlaceCar(C, P, true); }
}

void ACityLife::PlaceCar(FCar& C, const FVector& Around, bool bAnywhere)
{
	// a lane near the player (outside a small bubble so nothing pops in under the camera), free around the spawn point
	// (spawns go where the camera can't see them: out of the view cone, behind a building, or far off)
	if (!LaneCand.Num()) return;
	const FVector Pl = PlayerLoc();
	for (int32 Try = 0; Try < 40; ++Try)
	{
		const int32 Li = LaneCand[FMath::RandRange(0, LaneCand.Num() - 1)];
		const FLane& L = Lanes[Li];
		const float S = FMath::FRandRange(300.f, FMath::Max(400.f, L.Stop - 600.f));
		const FVector Pos = LanePos(L, S);
		const float DP = FVector::Dist2D(Pos, Pl);
		if (FVector::Dist2D(Pos, Around) > CarRadius || DP > CarRadius * 1.5f) continue;
		if (ThreatT > 0.f && FVector::Dist2D(Pos, ThreatP) < 1200.f) continue;   // no new cars into the fight
		if (!bAnywhere && (DP < 2500.f || (DP < CarRadius * 1.15f && Seen(Pos, CarRadius * 1.5f)))) continue;
		bool bFree = true;
		for (const FCar& O : Cars) if (&O != &C && O.Model >= 0 && O.Conn < 0 && O.Lane == Li && FMath::Abs(O.S - S) < 1400.f) { bFree = false; break; }
		if (!bFree) continue;
		if (C.Model < 0)
		{   // first placement: a model for good (respawns keep it, so instance slots never move between meshes)
			const float R = FMath::FRand();
			int32 M = 0; while (M + 1 < ModelWeight.Num() && R > ModelWeight[M]) ++M;
			if (ModelBig[M] && !L.bBig) M = Models.Num() - 1;
			C.Model = M;
			C.Inst = Models[M]->AddInstance(FTransform(Pos), true);
			const FLinearColor Paint = PaintFor(Models[M]->GetStaticMesh()->GetName());
			const FVector Wh = ModelWheel[M];
			if (ModelType[M] < 0) Models[M]->SetCustomData(C.Inst, {Paint.R, Paint.G, Paint.B, 0.f, (float)Wh.X, (float)Wh.Y, (float)Wh.Z, 0.f});
			else
			{   // this car's slot in its type's shared parts (all added together, never removed: one index for all)
				FVehType& T = Types[ModelType[M]];
				for (UInstancedStaticMeshComponent* P : T.Rigid) P->AddInstance(FTransform(Pos), true);
				for (UInstancedStaticMeshComponent* P : T.Wheel) P->AddInstance(FTransform(Pos), true);
				C.PartInst = T.N++;
			}
			C.HalfLen = ModelHalfLen[M];
		}
		C.Lane = Li; C.Conn = -1; C.S = S;
		C.V0 = (L.bBig ? 12.5f : 9.f) * FMath::FRandRange(0.85f, 1.1f) * 100.f;
		C.V = C.V0 * 0.6f;
		C.Next = FMath::RandRange(0, L.Out.Num() - 1);
		C.Pos = Pos; C.Yaw = FMath::RadiansToDegrees(FMath::Atan2(L.D.Y, L.D.X));
		C.bTeleport = true;
		return;
	}
}

bool ACityLife::CarPose(int32 I, FVector& OutPos, float& OutYaw) const
{
	if (!Cars.Num()) return false;
	const FCar& C = Cars[(I * 37) % Cars.Num()];
	if (C.Model < 0) return false;
	OutPos = C.Pos; OutYaw = C.Yaw;
	return true;
}

int32 ACityLife::Light(uint8 Sig) const
{
	switch (Sig)
	{
	case 1: return GridPhase(Time, true);
	case 2: return GridPhase(Time, false);
	case 3: return MapPhase(Time, true);
	case 4: return MapPhase(Time, false);
	default: return 2;
	}
}

FVector ACityLife::LanePos(const FLane& L, float S) const
{
	const FVector2D P = L.A + L.D * S;
	return FVector(P, FMath::Lerp(L.Y0, L.Y1, FMath::Clamp(S / FMath::Max(L.Len, 1.f), 0.f, 1.f)) + GroundZ);
}

FVector ACityLife::ConnPos(const FConn& C, float S, float& OutYaw) const
{
	int32 i = 1;
	while (i < C.Cum.Num() - 1 && C.Cum[i] < S) ++i;
	const float F = FMath::Clamp((S - C.Cum[i - 1]) / FMath::Max(1.f, C.Cum[i] - C.Cum[i - 1]), 0.f, 1.f);
	const FVector D = C.P[i] - C.P[i - 1];
	OutYaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	return FMath::Lerp(C.P[i - 1], C.P[i], F) + FVector(0, 0, GroundZ);
}

void ACityLife::StepCars(float Dt)
{
	if (!Models.Num()) return;
	// who is where: cars on each lane body / each turn connector, for the leader search
	TMap<int64, TArray<int32>> Bucket;
	auto Key = [](int32 Lane, int32 Conn) { return (int64)Lane * 64 + (Conn + 1); };
	for (int32 i = 0; i < Cars.Num(); ++i) if (Cars[i].Model >= 0 && Cars[i].GoneT <= 0.f) Bucket.FindOrAdd(Key(Cars[i].Lane, Cars[i].Conn)).Add(i);
	auto Nearest = [&](int32 Lane, int32 Conn, float Above, int32 Self, float& OutS, float& OutV, float& OutH) -> bool
	{
		const TArray<int32>* B = Bucket.Find(Key(Lane, Conn));
		if (!B) return false;
		bool bAny = false; OutS = 1e9f;
		for (int32 j : *B) if (j != Self && Cars[j].S > Above && Cars[j].S < OutS) { OutS = Cars[j].S; OutV = Cars[j].V; OutH = Cars[j].HalfLen * 100.f; bAny = true; }
		return bAny;
	};
	// who is inside each intersection right now (driving one of its turn connectors)
	TMap<int32, TArray<int32>> InNode;
	for (int32 i = 0; i < Cars.Num(); ++i) if (Cars[i].Model >= 0 && Cars[i].GoneT <= 0.f && Cars[i].Conn >= 0) InNode.FindOrAdd(Lanes[Cars[i].Lane].Node).Add(i);
	auto Conflicts = [&](int32 LaneA, TCHAR TurnA, int32 j)
	{   // crossing directions always conflict; opposite directions conflict when one of them turns across (left / U)
		const FCar& B = Cars[j];
		if (B.Conn < 0 || !Lanes[B.Lane].Out.IsValidIndex(B.Conn)) return false;   // left the junction earlier this frame
		const float Dot = FVector2D::DotProduct(Lanes[LaneA].D, Lanes[B.Lane].D);
		if (Dot > 0.7f) return false;
		const TCHAR TurnB = Lanes[B.Lane].Out[B.Conn].Turn;
		if (Dot < -0.7f) return (TurnA == 'L' || TurnA == 'U') != (TurnB == 'L' || TurnB == 'U');
		return true;
	};
	const FVector Player = PlayerLoc();
	const float AMax = 160.f, BComf = 250.f, S0 = 250.f, THead = 1.3f;
	const APlayerCameraManager* CamMgr = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
	const FVector CamLoc = CamMgr ? CamMgr->GetCameraLocation() : FVector(0, 0, -1e7);
	bool bCamInside = false;
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		FCar& C = Cars[i];
		if (C.Model < 0) continue;
		if (C.GoneT > 0.f)
		{   // taken by the boss fight: off the road until it can come back somewhere out of sight
			C.GoneT -= Dt;
			if (C.GoneT > 0.f || CarBudget <= 0) { C.GoneT = FMath::Max(C.GoneT, 0.01f); continue; }
			--CarBudget;
			const FVector Was = C.Pos;
			C.Pos = FVector(1e9f);
			PlaceCar(C, CarCentre, false);
			if (C.Pos.X >= 1e8f) { C.Pos = Was; C.GoneT = 1.f; continue; }
			C.GoneT = 0.f;
		}
		{   // fell behind: re-place it ahead (far off, or out of sight)
			const float DP = FVector::Dist2D(C.Pos, Player);
			if ((DP > CarRadius * 1.5f || (DP > CarRadius * 1.15f && !Seen(C.Pos, CarRadius * 1.5f))) && CarBudget-- > 0) { PlaceCar(C, CarCentre, false); continue; }
		}
		const FLane& L = Lanes[C.Lane];
		const float H = C.HalfLen * 100.f;
		float Gap = 1e9f, VL = 0.f, LS, LV, LH;
		if (C.Conn < 0)
		{
			if (Nearest(C.Lane, -1, C.S, i, LS, LV, LH)) { Gap = LS - C.S - H - LH; VL = LV; }
			else if (C.Next >= 0)
			{
				const float Rem = L.Len - C.S;
				if (Nearest(C.Lane, C.Next, -1.f, i, LS, LV, LH)) { Gap = Rem + LS - H - LH; VL = LV; }
				else if (Nearest(L.Out[C.Next].To, -1, -1.f, i, LS, LV, LH)) { Gap = Rem + L.Out[C.Next].Len + LS - H - LH; VL = LV; }
			}
			if (L.Sig && C.S < L.Stop)
			{   // red: hold at the stop line; amber: stop only if there is room to
				const int32 Li = Light(L.Sig);
				const float ToStop = L.Stop - C.S - H;
				if (Li == 0 || (Li == 1 && ToStop > C.V * C.V / (2.f * 400.f))) if (ToStop < Gap) { Gap = ToStop; VL = 0.f; }
			}
			if (C.Next >= 0)
			{   // the intersection ahead: wait (at the stop line, or the box edge once past it) while a conflicting car is in
				// it, or while there is no room to clear it on the far side (don't block the box)
				const float ToEnd = L.Len - C.S - H;
				if (ToEnd < FMath::Max(900.f, C.V * C.V / (2.f * 400.f) + 400.f))
				{
					bool bWait = false;
					if (const TArray<int32>* Occ = InNode.Find(L.Node))
						for (int32 j : *Occ) if (Conflicts(C.Lane, L.Out[C.Next].Turn, j)) { bWait = true; break; }
					if (!bWait && Nearest(L.Out[C.Next].To, -1, -1.f, i, LS, LV, LH) && LS - LH < 2.f * H + 300.f && LV < 150.f) bWait = true;
					if (bWait && C.StopT < 6.f)   // waited long enough: go (breaks gridlock in dense traffic)
					{
						const float Hold = C.S < L.Stop ? L.Stop - C.S - H : ToEnd;
						if (Hold < Gap) { Gap = FMath::Max(Hold, 0.f); VL = 0.f; }
					}
				}
			}
		}
		else
		{
			const FConn& K = L.Out[C.Conn];
			if (Nearest(C.Lane, C.Conn, C.S, i, LS, LV, LH)) { Gap = LS - C.S - H - LH; VL = LV; }
			else if (Nearest(K.To, -1, -1.f, i, LS, LV, LH)) { Gap = K.Len - C.S + LS - H - LH; VL = LV; }
		}
		{   // Spider-Man standing in the road ahead (low, within the car's width): brake for him like a stopped car
			const FVector Rel = Player - C.Pos;
			const FVector2D Fwd(FMath::Cos(FMath::DegreesToRadians(C.Yaw)), FMath::Sin(FMath::DegreesToRadians(C.Yaw)));
			const float Ahead = Rel.X * Fwd.X + Rel.Y * Fwd.Y, Side = FMath::Abs(Rel.X * Fwd.Y - Rel.Y * Fwd.X);
			if (Rel.Z < 300.f && Ahead > 0.f && Ahead < 3000.f && Side < 180.f && Ahead - H - 80.f < Gap) { Gap = Ahead - H - 80.f; VL = 0.f; }
			if (CamLoc.Z < 600.f)
			{   // the camera at street level (behind him in the road): brake for it too, never drive through the lens
				const FVector R3 = CamLoc - C.Pos;
				const float A3 = R3.X * Fwd.X + R3.Y * Fwd.Y, S3 = FMath::Abs(R3.X * Fwd.Y - R3.Y * Fwd.X);
				if (A3 > 0.f && A3 < 3000.f && S3 < ModelExtent[C.Model].Y + 120.f && A3 - H - 200.f < Gap) { Gap = A3 - H - 200.f; VL = 0.f; }
			}
			for (const FVector& X : Crossers)
			{   // people on a crosswalk
				const FVector R2 = X - C.Pos;
				const float A2 = R2.X * Fwd.X + R2.Y * Fwd.Y, S2 = FMath::Abs(R2.X * Fwd.Y - R2.Y * Fwd.X);
				if (A2 > 0.f && A2 < 2500.f && S2 < 220.f && A2 - H - 150.f < Gap) { Gap = A2 - H - 150.f; VL = 0.f; }
			}
		}
		if (ThreatT > 0.f)
		{   // Rhino on the street: cars inside the danger zone stop dead, cars driving toward it stop short of it
			const FVector2D Fw(FMath::Cos(FMath::DegreesToRadians(C.Yaw)), FMath::Sin(FMath::DegreesToRadians(C.Yaw)));
			const FVector Rt = ThreatP - C.Pos;
			const float Dt2 = FVector::Dist2D(C.Pos, ThreatP), Toward = Rt.X * Fw.X + Rt.Y * Fw.Y;
			if (Dt2 < ThreatR) { Gap = 0.f; VL = 0.f; }
			else if (Dt2 < ThreatR + 1500.f && Toward > 0.f && Dt2 - ThreatR < Gap) { Gap = FMath::Max(Dt2 - ThreatR, 0.f); VL = 0.f; }
		}
		// IDM
		const float SStar = S0 + C.V * THead + C.V * (C.V - VL) / (2.f * FMath::Sqrt(AMax * BComf));
		float Acc = AMax * (1.f - FMath::Pow(C.V / C.V0, 4.f) - FMath::Square(FMath::Max(SStar, 0.f) / FMath::Max(Gap, 10.f)));
		Acc = FMath::Max(Acc, -900.f);
		C.V = FMath::Max(0.f, C.V + Acc * Dt);
		C.S += C.V * Dt;
		C.StopT = C.V < 50.f ? C.StopT + Dt : 0.f;
		if (C.StopT > 25.f && CarBudget > 0 && !Seen(C.Pos, CarRadius * 1.5f)) { --CarBudget; C.StopT = 0.f; PlaceCar(C, CarCentre, false); continue; }   // stuck for good, unseen: move it
		// advance through lane -> connector -> next lane
		if (C.Conn < 0 && C.S >= L.Len)
		{
			if (C.Next < 0) { PlaceCar(C, Player, false); continue; }
			C.S -= L.Len; C.Conn = C.Next;
		}
		if (C.Conn >= 0)
		{
			const FConn& K = Lanes[C.Lane].Out[C.Conn];
			if (C.S >= K.Len)
			{
				C.S -= K.Len; C.Lane = K.To; C.Conn = -1;
				const FLane& N = Lanes[C.Lane];
				C.Next = N.Out.Num() ? FMath::RandRange(0, N.Out.Num() - 1) : -1;
				C.V0 = (N.bBig ? 12.5f : 9.f) * FMath::FRandRange(0.85f, 1.1f) * 100.f;
			}
		}
		if (C.Conn < 0)
		{
			const FLane& N = Lanes[C.Lane];
			C.Pos = LanePos(N, C.S);
			C.Yaw = FMath::RadiansToDegrees(FMath::Atan2(N.D.Y, N.D.X));
		}
		else C.Pos = ConnPos(Lanes[C.Lane].Out[C.Conn], C.S, C.Yaw);
		const FTransform CarT(FRotator(0.f, C.Yaw, 0.f), C.Pos + FVector(0, 0, ModelLift[C.Model]));
		const bool bJump = C.bTeleport; C.bTeleport = false;
		auto Move = [bJump](UInstancedStaticMeshComponent* Ism, int32 Idx, const FTransform& NewT)
		{   // last frame's transform goes in as the previous one (the velocity TSR reprojects with); a respawn has none
			FTransform Old = NewT;
			if (!bJump) Ism->GetInstanceTransform(Idx, Old, true);
			Ism->BatchUpdateInstancesTransforms(Idx, TArray<FTransform>{ NewT }, TArray<FTransform>{ Old }, true, false, false);
		};
		Move(Models[C.Model], C.Inst, CarT);
		if (ModelType[C.Model] >= 0)
		{   // City Sample car: glass / brakes ride with the body, each wheel rolls about its own hub
			const FVehType& T = Types[ModelType[C.Model]];
			for (UInstancedStaticMeshComponent* P : T.Rigid) Move(P, C.PartInst, CarT);
			if (C.V > 1.f) C.Spin = FMath::Fmod(C.Spin + C.V * Dt / T.R, 2.f * PI);
			const FTransform Roll(FQuat(FVector::YAxisVector, C.Spin));
			for (int32 w = 0; w < 4; ++w)
				Move(T.Wheel[w], C.PartInst, FTransform(-T.Hub[w]) * Roll * FTransform(T.Hub[w]) * CarT);
		}
		else
		{   // the browser models: camera fade and wheel spin in the material
		{   // camera fade: is the camera inside this car's box (+40 cm)? then dither it out, else back in (0.2 s)
			const FVector Lc = FRotator(0.f, C.Yaw, 0.f).UnrotateVector(CamLoc - C.Pos);
			const FVector E = ModelExtent[C.Model];
			const bool bIn = FMath::Abs(Lc.X) < E.X + 40.f && FMath::Abs(Lc.Y) < E.Y + 40.f && Lc.Z > -40.f && Lc.Z < E.Z + 40.f;
			bCamInside |= FMath::Abs(Lc.X) < E.X && FMath::Abs(Lc.Y) < E.Y && Lc.Z > 0.f && Lc.Z < E.Z;
			const float Want = bIn ? 1.f : 0.f;
			if (Want != C.Fade || C.Fade > 0.f)
			{
				C.Fade = FMath::FInterpConstantTo(C.Fade, Want, Dt, 5.f);
				Models[C.Model]->SetCustomDataValue(C.Inst, 7, C.Fade, false);
			}
		}
		if (ModelWheel[C.Model].Z > 0.f && C.V > 1.f)
		{   // wheels roll with the distance driven
			C.Spin = FMath::Fmod(C.Spin + C.V * Dt / ModelWheel[C.Model].Z, 2.f * PI);
			Models[C.Model]->SetCustomDataValue(C.Inst, 3, C.Spin, false);
		}
		}
	}
	CamInsideFrames += bCamInside; ++LoggedFrames;
}

// ------------------------------------------------------------------ pedestrians
void ACityLife::ValidateLoops()
{
	// keep a block loop only where its sidewalk is really there: each edge midpoint hits ground near the road height
	// and has open sky above (not inside a building, a plaza structure or under a deck)
	TArray<FLoop> Good;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(LifeLoop), true);
	for (FLoop L : Loops)
	{
		const FVector2D C = (L.Min + L.Max) * 0.5f;
		const FVector2D Mids[] = {FVector2D(C.X, L.Min.Y), FVector2D(L.Max.X, C.Y), FVector2D(C.X, L.Max.Y), FVector2D(L.Min.X, C.Y)};
		int32 Ok = 0; float ZSum = 0.f;
		for (const FVector2D& M : Mids)
		{
			FHitResult H;
			if (!GetWorld()->LineTraceSingleByChannel(H, FVector(M, GroundZ + 400.f), FVector(M, GroundZ - 300.f), ECC_Visibility, Q)) continue;
			if (FMath::Abs(H.ImpactPoint.Z - GroundZ) > 60.f) continue;
			FHitResult Up;
			if (GetWorld()->LineTraceSingleByChannel(Up, FVector(M, GroundZ + 60.f), FVector(M, GroundZ + 1500.f), ECC_Visibility, Q)) continue;
			++Ok; ZSum += H.ImpactPoint.Z;
		}
		if (Ok >= 3) { L.Y = ZSum / Ok; Good.Add(L); }
	}
	UE_LOG(LogTemp, Display, TEXT("SB_LIFE sidewalk loops valid %d of %d"), Good.Num(), Loops.Num());
	Loops = MoveTemp(Good);
	// crossings: a corner of one block faces a corner of the next block straight across a street (10-45 m)
	Neigh.SetNum(Loops.Num() * 4);
	auto CornerPos = [](const FLoop& L, int32 K) { return K == 0 ? L.Min : K == 1 ? FVector2D(L.Max.X, L.Min.Y) : K == 2 ? L.Max : FVector2D(L.Min.X, L.Max.Y); };
	int32 Links = 0;
	for (int32 i = 0; i < Loops.Num(); ++i) for (int32 k = 0; k < 4; ++k)
	{
		const FVector2D A = CornerPos(Loops[i], k);
		for (int32 j = 0; j < Loops.Num(); ++j) if (j != i) for (int32 m = 0; m < 4; ++m)
		{
			const FVector2D D = CornerPos(Loops[j], m) - A;
			const bool bX = FMath::Abs(D.Y) < 300.f && FMath::Abs(D.X) > 1000.f && FMath::Abs(D.X) < 4500.f;
			const bool bY = FMath::Abs(D.X) < 300.f && FMath::Abs(D.Y) > 1000.f && FMath::Abs(D.Y) < 4500.f;
			if (bX || bY) { Neigh[i * 4 + k].Add(FIntPoint(j, m)); ++Links; }
		}
	}
	UE_LOG(LogTemp, Display, TEXT("SB_LIFE crosswalk links %d"), Links);
}

void ACityLife::SetupPeople()
{
	ValidateLoops();
	if (!Loops.Num()) return;
	IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
	AR.ScanPathsSynchronous({TEXT("/Game/CityLife/People")}, false);   // -game: the registry may still be scanning at BeginPlay
	TArray<FAssetData> Found;
	AR.GetAssetsByPath(FName("/Game/CityLife/People"), Found, true);
	for (const FAssetData& A : Found)
	{
		if (A.AssetClassPath != USkeletalMesh::StaticClass()->GetClassPathName()) continue;
		// only Microsoft's original FBX people (<avatar>/fbx): the GLB conversion twists heads and waists (Asset Lab)
		if (!A.PackagePath.ToString().EndsWith(TEXT("/fbx"))) continue;
		if (USkeletalMesh* SK = Cast<USkeletalMesh>(A.GetAsset()))
		{
			PeopleMeshes.Add(SK);
			bFemale.Add(A.AssetName.ToString().Contains(TEXT("female")));
		}
	}
	// each avatar has its own copy of the clips (<avatar>/Anims): 4 walks then 3 idles per mesh, its own sex's set
	for (int32 Mi = 0; Mi < PeopleMeshes.Num(); ++Mi)
	{
		const FString Dir = FPaths::GetPath(PeopleMeshes[Mi]->GetPackage()->GetName());   // .../<avatar>/fbx
		const TCHAR* Sx = bFemale[Mi] ? TEXT("f_") : TEXT("m_");
		auto Anim = [&](const FString& N) { return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s/Anims/A_%s.A_%s"), *Dir, *N, *N)); };
		for (const TCHAR* W : GWalk) WalkM.Add(Anim(FString(Sx) + W));
		static const TCHAR* IdF[] = {TEXT("f_idle_neutral_01"), TEXT("f_cell_phone_textmessage"), TEXT("f_idle_look_around_01")};
		static const TCHAR* IdM[] = {TEXT("m_idle_neutral_01"), TEXT("m_cell_phone_talk_01"), TEXT("m_idle_waiting_01")};
		for (int32 k = 0; k < 3; ++k) IdleM.Add(Anim(bFemale[Mi] ? IdF[k] : IdM[k]));
		RunM.Add(Anim(FString(Sx) + TEXT("run_neutral_01")));
		static const TCHAR* Ch[] = {TEXT("wave_01"), TEXT("cheer_01"), TEXT("cheer_03"), TEXT("claphands_01")};
		for (const TCHAR* C : Ch) CheerM.Add(Anim(FString(Sx) + C));
	}
	if (!PeopleMeshes.Num() || !WalkM[0]) { UE_LOG(LogTemp, Warning, TEXT("SB_LIFE no people assets")); return; }
	Peds.SetNum(NumPeds);
	const FVector P = PlayerLoc();
	for (FPed& Pd : Peds)
	{
		USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(this);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		C->bEnableUpdateRateOptimizations = true;
		C->bComponentUseFixedSkelBounds = true;
		C->SetCachedMaxDrawDistance(PedRadius * 1.4f);
		C->SetupAttachment(Root);
		C->RegisterComponent();
		Pd.Comp = C;
		PedComps.Add(C);
		PlacePed(Pd, P, true);
	}
}

FVector ACityLife::LoopPos(const FLoop& L, float U, float Lat, float& OutYaw) const
{
	// perimeter walk (cm): min.x,min.y -> max.x,min.y -> max.x,max.y -> min.x,max.y -> back; Lat > 0 toward the curb
	const float W = L.Max.X - L.Min.X, Hh = L.Max.Y - L.Min.Y, Per = 2.f * (W + Hh);
	U = FMath::Fmod(FMath::Fmod(U, Per) + Per, Per);
	FVector2D P, D, Out;
	if (U < W) { P = FVector2D(L.Min.X + U, L.Min.Y); D = FVector2D(1, 0); Out = FVector2D(0, -1); }
	else if (U < W + Hh) { P = FVector2D(L.Max.X, L.Min.Y + U - W); D = FVector2D(0, 1); Out = FVector2D(1, 0); }
	else if (U < 2.f * W + Hh) { P = FVector2D(L.Max.X - (U - W - Hh), L.Max.Y); D = FVector2D(-1, 0); Out = FVector2D(0, 1); }
	else { P = FVector2D(L.Min.X, L.Max.Y - (U - 2.f * W - Hh)); D = FVector2D(0, -1); Out = FVector2D(-1, 0); }
	OutYaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	return FVector(P + Out * Lat, L.Y);
}

bool ACityLife::SampleShopfront(int32 I, float F, float Lat, FVector& OutPos, FVector& OutToShop) const
{
	if (!Loops.Num()) return false;
	const FLoop& L = Loops[((I % Loops.Num()) + Loops.Num()) % Loops.Num()];
	const float Per = 2.f * ((L.Max.X - L.Min.X) + (L.Max.Y - L.Min.Y));
	float Yaw;
	OutPos = LoopPos(L, F * Per, Lat, Yaw);
	const FVector Base = LoopPos(L, F * Per, 0.f, Yaw);
	OutToShop = (Base - OutPos).GetSafeNormal2D();   // back across the sidewalk, toward the block's buildings
	if (Lat < 0.f) OutToShop = -OutToShop;
	return true;
}

float ACityLife::CornerU(const FLoop& L, int32 K) const
{
	const float W = L.Max.X - L.Min.X, Hh = L.Max.Y - L.Min.Y;
	return K == 0 ? 0.f : K == 1 ? W : K == 2 ? W + Hh : 2.f * W + Hh;
}

bool ACityLife::InView(const FVector& P, float MaxDist) const
{
	// spawns and respawns happen out of the camera's sight (no pop-in): inside the view cone and closer than MaxDist = seen
	const APlayerCameraManager* Cm = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
	if (!Cm) return false;
	const FVector To = P - Cm->GetCameraLocation();
	if (To.Size() > MaxDist) return false;
	const float HalfFov = FMath::DegreesToRadians(FMath::Min(Cm->GetFOVAngle() * 0.5f + 12.f, 89.f));
	return FVector::DotProduct(To.GetSafeNormal(), Cm->GetCameraRotation().Vector()) > FMath::Cos(HalfFov);
}

bool ACityLife::StreetClear(const FVector& A, const FVector& B) const
{   // no car heading toward this crosswalk within ~25 m
	for (const FCar& C : Cars)
	{
		if (C.Model < 0) continue;
		const FVector Q = FMath::ClosestPointOnSegment(FVector(C.Pos.X, C.Pos.Y, 0.f), FVector(A.X, A.Y, 0.f), FVector(B.X, B.Y, 0.f));
		const FVector To = Q - FVector(C.Pos.X, C.Pos.Y, 0.f);
		if (To.SizeSquared() < 2500.f * 2500.f && (To.SizeSquared() < 500.f * 500.f || FVector::DotProduct(To, FRotator(0.f, C.Yaw, 0.f).Vector()) > 0.f)) return false;
	}
	return true;
}

bool ACityLife::Seen(const FVector& P, float MaxDist) const
{
	if (!InView(P, MaxDist)) return false;
	const APlayerCameraManager* Cm = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(CityLifeSeen), false);
	Q.AddIgnoredActor(this);
	if (const APawn* Pw = UGameplayStatics::GetPlayerPawn(GetWorld(), 0)) Q.AddIgnoredActor(Pw);
	return !GetWorld()->LineTraceTestByChannel(Cm->GetCameraLocation(), P + FVector(0, 0, 120.f), ECC_Visibility, Q);
}

void ACityLife::RefreshCandidates()
{
	// spawn spots come from around where the player will be in a few seconds, so the streets ahead of a fast swing
	// fill up before he gets there (the old ring around him left the way ahead empty)
	const APawn* Pw = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
	const FVector Pl = Pw ? Pw->GetActorLocation() : FVector::ZeroVector;
	FVector V = Pw ? Pw->GetVelocity() : FVector::ZeroVector; V.Z = 0.f;
	auto Ahead = [&](float Lead, float R) { FVector O = V * Lead; if (O.Size2D() > R * 0.5f) O = O.GetSafeNormal2D() * R * 0.5f; return Pl + O; };
	const FVector PC = Ahead(2.5f, PedRadius), CC = Ahead(3.f, CarRadius);
	if (FVector::Dist2D(PC, PedCentre) > 1500.f)
	{
		PedCentre = PC; LoopCand.Reset();
		for (int32 i = 0; i < Loops.Num(); ++i)
		{
			const FLoop& L = Loops[i];
			const FVector2D Q(FMath::Clamp<double>(PC.X, L.Min.X, L.Max.X), FMath::Clamp<double>(PC.Y, L.Min.Y, L.Max.Y));
			if (FVector2D::Distance(Q, FVector2D(PC)) < PedRadius) LoopCand.Add(i);
		}
	}
	if (FVector::Dist2D(CC, CarCentre) > 3000.f)
	{
		CarCentre = CC; LaneCand.Reset();
		for (int32 i = 0; i < Lanes.Num(); ++i)
		{
			const FLane& L = Lanes[i];
			if (!L.Out.Num() || L.Len < 1500.f) continue;
			const FVector A(L.A, 0.f), B(L.A + L.D * L.Len, 0.f);
			if (FMath::PointDistToSegment(FVector(CC.X, CC.Y, 0.f), A, B) < CarRadius) LaneCand.Add(i);
		}
	}
}

void ACityLife::SetGait(FPed& P, bool bRun)
{
	UAnimSequence* A = bRun ? RunM[P.Mesh] : WalkM[P.Mesh * 3 + P.Walk];
	if (!A) A = WalkM[P.Mesh * 3];
	if (!A) return;
	P.Comp->PlayAnimation(A, true);
	const bool bF = bFemale.IsValidIndex(P.Mesh) && bFemale[P.Mesh];
	const float Clip = (bF ? GWalkSpeedF : GWalkSpeedM)[P.Walk] * 100.f;
	P.Comp->SetPlayRate(bRun ? 1.12f : P.BaseSpeed / Clip);
	P.Speed = bRun ? (bF ? GRunSpeedF : GRunSpeedM) * 112.f : P.BaseSpeed;
}

void ACityLife::PlacePed(FPed& P, const FVector& Around, bool bAnywhere)
{
	if (!LoopCand.Num()) return;
	const FVector Pl = PlayerLoc();
	for (int32 Try = 0; Try < 30; ++Try)
	{
		const int32 Li = LoopCand[FMath::RandRange(0, LoopCand.Num() - 1)];
		const FLoop& L = Loops[Li];
		const float Per = 2.f * ((L.Max.X - L.Min.X) + (L.Max.Y - L.Min.Y));
		const float U = FMath::FRand() * Per;
		float Yaw;
		const FVector Pos = LoopPos(L, U, 0.f, Yaw);
		const float DP = FVector::Dist2D(Pos, Pl);
		if (FVector::Dist2D(Pos, Around) > PedRadius || DP > PedRadius * 1.4f) continue;
		if (!bAnywhere && (DP < 1500.f || (DP < PedRadius * 1.15f && Seen(Pos, PedRadius * 1.4f)))) continue;
		P.ReactIn = 0.f; P.Cooldown = 0.f;
		P.Loop = Li; P.U = U; P.bCross = false; P.CheerT = 0.f;
		P.Dir = FMath::RandBool() ? 1.f : -1.f;
		P.Lat = FMath::FRandRange(-110.f, 110.f);
		P.bIdle = FMath::FRand() < 0.18f;
		if (!P.Comp->GetSkeletalMeshAsset())
		{   // a body for good: swapping meshes on every respawn hitches the frame
			P.Mesh = FMath::RandRange(0, PeopleMeshes.Num() - 1);
			P.Comp->SetSkeletalMesh(PeopleMeshes[P.Mesh]);
		}
		const int32 Mi = P.Mesh;
		P.Comp->SetWorldScale3D(FVector(FMath::FRandRange(0.93f, 1.07f)));   // height variety
		if (P.bIdle)
		{
			UAnimSequence* A = IdleM[Mi * 3 + FMath::RandRange(0, 2)];
			if (!A) A = WalkM[Mi * 3];
			if (!A) return;
			P.Comp->PlayAnimation(A, true);
			P.Comp->SetPosition(FMath::FRand() * A->GetPlayLength(), false);
			P.Speed = 0.f;
		}
		else
		{
			const int32 W = FMath::RandRange(0, 2);
			P.Walk = W;
			UAnimSequence* A = WalkM[Mi * 3 + W];
			if (!A) A = WalkM[Mi * 3];
			if (!A) return;
			const float Clip = (bFemale[Mi] ? GWalkSpeedF : GWalkSpeedM)[W] * 100.f;
			P.Speed = P.BaseSpeed = Clip * FMath::FRandRange(0.92f, 1.08f);   // a little variety; the play rate follows, so feet stay planted
			P.Comp->PlayAnimation(A, true);
			P.Comp->SetPlayRate(P.Speed / Clip);
			P.Comp->SetPosition(FMath::FRand() * A->GetPlayLength(), false);
		}
		return;
	}
}

void ACityLife::StepPeds(float Dt)
{
	if (!Loops.Num() || !PeopleMeshes.Num()) return;
	const FVector Player = PlayerLoc();
	Crossers.Reset();
	static float FanR = -1.f;
	if (FanR < 0.f) { FanR = 2500.f; FParse::Value(FCommandLine::Get(), TEXT("FanR="), FanR); }   // -FanR=<cm>: test override
	for (FPed& P : Peds)
	{
		if (!P.Comp) continue;
		const FLoop& L = Loops[P.Loop];
		float Yaw = 0.f;
		FVector Pos = P.bCross ? FMath::Lerp(P.CrossA, P.CrossB, FMath::Clamp(P.CrossT / FMath::Max(FVector::Dist2D(P.CrossA, P.CrossB), 1.f), 0.f, 1.f))
		                       : LoopPos(L, P.U, P.Lat, Yaw);
		const float DP = FVector::Dist2D(Pos, Player);
		if (const bool bSh = DP < 4000.f; P.Comp->CastShadow != bSh) P.Comp->SetCastShadow(bSh);   // shadows only near him
		if ((DP > PedRadius * 1.4f || (DP > PedRadius * 1.15f && !Seen(Pos, PedRadius * 1.4f))) && PedBudget-- > 0) { PlacePed(P, PedCentre, false); continue; }

		// He's a hero: people near him (on the street, or as he swings past low overhead) stop, turn to him and wave,
		// cheer or clap. The closest react first, about one in five just keeps walking, and each fan carries on after a
		// few seconds (then won't react again for a while, so the street doesn't freeze around him).
		if (ThreatT > 0.f && !P.bCross && P.FleeT <= 0.f && FVector::Dist2D(Pos, ThreatP) < ThreatR)
		{   // danger: stop cheering and run, away from it round the block
			P.CheerT = 0.f; P.ReactIn = 0.f; P.Cooldown = 15.f; P.bIdle = false;
			float Yd;
			const FVector Ahead = LoopPos(L, P.U + 150.f * P.Dir, P.Lat, Yd);
			if (FVector::DistSquared2D(Ahead, ThreatP) < FVector::DistSquared2D(Pos, ThreatP)) P.Dir = -P.Dir;
			P.FleeT = FMath::FRandRange(4.f, 7.f);
			SetGait(P, true);
		}
		if (P.FleeT > 0.f && (P.FleeT -= Dt) <= 0.f) { if (P.BaseSpeed <= 0.f) P.BaseSpeed = 130.f; SetGait(P, false); }
		const float Above = Player.Z - Pos.Z;
		P.Cooldown -= Dt;
		if (!P.bCross && P.FleeT <= 0.f && P.CheerT <= 0.f && P.ReactIn <= 0.f && P.Cooldown <= 0.f && DP < FanR && Above > -300.f && Above < 1500.f)
		{
			if (FMath::FRand() < 0.8f) P.ReactIn = FMath::Max(0.05f, DP / 2500.f + FMath::FRandRange(0.1f, 0.6f));
			else P.Cooldown = 8.f;
		}
		if (P.ReactIn > 0.f && (P.ReactIn -= Dt) <= 0.f && P.FleeT <= 0.f && !P.bCross && DP < FanR * 1.3f)
		{
			const float R = FMath::FRand();
			const int32 K = R < 0.4f ? 0 : R < 0.6f ? 1 : R < 0.8f ? 2 : 3;   // wave, cheer, cheer, clap
			UAnimSequence* A = CheerM.IsValidIndex(P.Mesh * 4 + K) ? CheerM[P.Mesh * 4 + K].Get() : nullptr;
			if (A)
			{
				P.Comp->PlayAnimation(A, true);
				P.Comp->SetPlayRate(1.f);
				P.CheerT = FMath::Clamp(A->GetPlayLength() * (A->GetPlayLength() < 2.5f ? 2.f : 1.f), 3.f, 6.f);
				P.CheerYaw = Yaw + (P.Dir < 0.f ? 180.f : 0.f);
			}
		}
		if (P.CheerT > 0.f)
		{   // stand and face him while cheering
			const float Want = FMath::RadiansToDegrees(FMath::Atan2(Player.Y - Pos.Y, Player.X - Pos.X));
			P.CheerYaw = FMath::FixedTurn(P.CheerYaw, Want, 300.f * Dt);
			P.Comp->SetWorldLocationAndRotation(Pos, FRotator(0.f, P.CheerYaw + PedYaw, 0.f));
			if ((P.CheerT -= Dt) <= 0.f)
			{
				P.Cooldown = FMath::FRandRange(12.f, 20.f);
				P.bIdle = false;
				if (P.BaseSpeed <= 0.f) P.BaseSpeed = 130.f;
				SetGait(P, false);
			}
			continue;
		}

		if (P.bCross)
		{   // on the crosswalk: straight across to the facing corner, then on round the next block
			const float Len = FVector::Dist2D(P.CrossA, P.CrossB);
			P.CrossT += P.Speed * Dt;
			Crossers.Add(Pos);
			Yaw = FMath::RadiansToDegrees(FMath::Atan2(P.CrossB.Y - P.CrossA.Y, P.CrossB.X - P.CrossA.X));
			if (P.CrossT >= Len) { P.bCross = false; P.Loop = P.NextLoop; P.U = P.NextU; P.Dir = FMath::RandBool() ? 1.f : -1.f; }
			P.Comp->SetWorldLocationAndRotation(Pos, FRotator(0.f, Yaw + PedYaw, 0.f));
			continue;
		}
		const float U0 = P.U;
		P.U += P.Speed * P.Dir * Dt;
		if (P.Speed > 0.f && Neigh.IsValidIndex(P.Loop * 4))
		{   // passing a corner: about a third of walkers cross the street there
			const float Per = 2.f * ((L.Max.X - L.Min.X) + (L.Max.Y - L.Min.Y));
			for (int32 k = 0; k < 4; ++k)
			{
				const float Cu = CornerU(L, k);
				auto Wrap = [Per](float X) { return FMath::Fmod(FMath::Fmod(X, Per) + Per, Per); };
				const float A0 = Wrap(U0 - Cu), A1 = Wrap(P.U - Cu);
				const bool bPassed = P.Dir > 0.f ? (A1 < A0 && A0 > Per * 0.5f) : (A1 > A0 && A0 < Per * 0.5f);
				const TArray<FIntPoint>& Nb = Neigh[P.Loop * 4 + k];
				if (!bPassed || !Nb.Num() || FMath::FRand() > 0.35f) continue;
				const FIntPoint T = Nb[FMath::RandRange(0, Nb.Num() - 1)];
				float Yd;
				P.CrossA = LoopPos(L, Cu, P.Lat, Yd);
				P.NextLoop = T.X; P.NextU = CornerU(Loops[T.X], T.Y);
				P.CrossB = LoopPos(Loops[T.X], P.NextU, P.Lat, Yd);
				if (!StreetClear(P.CrossA, P.CrossB)) continue;
				P.CrossT = 0.f; P.bCross = true;
				break;
			}
		}
		if (P.Dir < 0.f) Yaw += 180.f;
		P.Comp->SetWorldLocationAndRotation(Pos, FRotator(0.f, Yaw + PedYaw, 0.f));
	}
}

void ACityLife::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bReady) return;
	const float Dt = FMath::Min(DeltaTime, 0.05f);
	Time += Dt;
	RefreshCandidates();
	PedBudget = 12; CarBudget = 25;
	ThreatT -= Dt;
	StepCars(Dt);
	StepPeds(Dt);
	LogT += Dt;
	if (LogT > 5.f)
	{
		LogT = 0.f;
		static const bool bDbg = FParse::Param(FCommandLine::Get(), TEXT("SBDebug"));
		int32 RoofHits = 0, RoofTests = 0;   // collision check (-SBDebug): a pawn-channel trace dropped onto car roofs
		for (int32 k = 0; bDbg && k < Cars.Num() && RoofTests < 20; ++k)
		{
			if (Cars[k].Model < 0) continue;
			++RoofTests;
			FHitResult H;
			if (GetWorld()->LineTraceSingleByChannel(H, Cars[k].Pos + FVector(0, 0, 500.f), Cars[k].Pos, ECC_Pawn) && H.GetComponent() && H.GetComponent()->IsA<UInstancedStaticMeshComponent>()) ++RoofHits;
		}
		if (bDbg) UE_LOG(LogTemp, Display, TEXT("SB_LIFE roof collision %d/%d"), RoofHits, RoofTests);
		int32 Overlaps = 0;   // pairs of cars closer than 2.2 m (drove into / through each other)
		for (int32 a = 0; bDbg && a < Cars.Num(); ++a) for (int32 b = a + 1; b < Cars.Num(); ++b)
			if (Cars[a].Model >= 0 && Cars[b].Model >= 0 && FVector::DistSquared(Cars[a].Pos, Cars[b].Pos) < 220.f * 220.f) ++Overlaps;
		int32 Moving = 0; float VSum = 0.f;
		for (const FCar& C : Cars) if (C.Model >= 0) { VSum += C.V; if (C.V > 50.f) ++Moving; }
		const FVector Pl = PlayerLoc();
		int32 NearPeds = 0, Crossing = 0, Cheering = 0;
		for (const FPed& P : Peds) { Crossing += P.bCross; Cheering += P.CheerT > 0.f; }
		if (bDbg) UE_LOG(LogTemp, Display, TEXT("SB_LIFE peds crossing=%d cheering=%d | camera inside a car %d of %d frames"), Crossing, Cheering, CamInsideFrames, LoggedFrames);
		for (const FPed& P : Peds) if (P.Comp && FVector::Dist2D(P.Comp->GetComponentLocation(), Pl) < 6000.f) ++NearPeds;
		int32 NearCars = 0;
		for (const FCar& C : Cars) if (C.Model >= 0 && FVector::Dist2D(C.Pos, Pl) < 10000.f) ++NearCars;
		UE_LOG(LogTemp, Display, TEXT("SB_LIFE t=%.0f cars=%d moving=%d overlaps=%d meanV=%.1f m/s (within 100 m: %d) peds=%d (within 60 m: %d, cheering %d)"),
			Time, Cars.Num(), Moving, Overlaps, Cars.Num() ? VSum / Cars.Num() / 100.f : 0.f, NearCars, Peds.Num(), NearPeds, Cheering);
	}
}

// ------------------------------------------------------------------ the boss fight
float ACityLife::RoadDist(const FVector& P) const
{
	const FVector2D Q(P.X, P.Y);
	float Best = 1e9f;
	for (const FLane& L : Lanes)
	{
		const float S = FMath::Clamp(FVector2D::DotProduct(Q - L.A, L.D), 0.f, L.Len);
		Best = FMath::Min(Best, FVector2D::Distance(L.A + L.D * S, Q));
	}
	return Best;
}

bool ACityLife::RoadAhead(const FVector& Near, const FVector& Dir, float Ahead, FVector& Out) const
{
	const FVector2D Q(Near.X, Near.Y), W = FVector2D(Dir.X, Dir.Y).GetSafeNormal();
	int32 BestI = -1; float BestC = 1e9f, BestS = 0.f;
	for (int32 i = 0; i < Lanes.Num(); ++i)
	{
		const FLane& L = Lanes[i];
		if (L.Len < 400.f) continue;
		const float S = FMath::Clamp(FVector2D::DotProduct(Q - L.A, L.D), 0.f, L.Len);
		// the lane under him, preferring one that runs the way he wants to go and has road left in front
		const float C = FVector2D::Distance(L.A + L.D * S, Q) + (FVector2D::DotProduct(L.D, W) < 0.2f ? 1500.f : 0.f) + (L.Len - S < 300.f ? 800.f : 0.f);
		if (C < BestC) { BestC = C; BestI = i; BestS = S; }
	}
	if (BestI < 0 || BestC > 4000.f) return false;
	const FLane& L = Lanes[BestI];
	Out = LanePos(L, FMath::Min(BestS + Ahead, L.Len));
	return true;
}

bool ACityLife::NearestCar(const FVector& Near, float MaxD, FVector& Out) const
{
	float BestD = MaxD; bool bAny = false;
	for (const FCar& C : Cars)
	{
		if (C.Model < 0 || C.GoneT > 0.f || FMath::Abs(C.Pos.Z - Near.Z) > 600.f) continue;
		const float D = FVector::Dist2D(C.Pos, Near) + (ModelType[C.Model] < 0 ? 400.f : 0.f);
		if (D < BestD) { BestD = D; Out = C.Pos; bAny = true; }
	}
	return bAny;
}

bool ACityLife::GrabCar(const FVector& Near, float MaxD, FGrabbedCar& Out)
{
	int32 Best = -1; float BestD = MaxD;
	for (int32 i = 0; i < Cars.Num(); ++i)
	{
		const FCar& C = Cars[i];
		if (C.Model < 0 || C.GoneT > 0.f || FMath::Abs(C.Pos.Z - Near.Z) > 600.f) continue;
		const float D = FVector::Dist2D(C.Pos, Near) + (ModelType[C.Model] < 0 ? 400.f : 0.f);   // City Sample cars first
		if (D < BestD) { BestD = D; Best = i; }
	}
	if (Best < 0) return false;
	FCar& C = Cars[Best];
	Out.T = FTransform(FRotator(0.f, C.Yaw, 0.f), C.Pos + FVector(0, 0, ModelLift[C.Model]));
	Out.Meshes.Reset(); Out.Mats.Reset();
	const FTransform Hidden(FQuat::Identity, C.Pos - FVector(0, 0, 20000.f), FVector(0.001f));
	auto Take = [&](UInstancedStaticMeshComponent* Ism, int32 Idx)
	{   // its parts are all modelled in car space: one transform carries them (wheels at rest)
		if (!Ism || Idx < 0 || !Ism->GetStaticMesh()) return;
		Out.Meshes.Add(Ism->GetStaticMesh());
		TArray<UMaterialInterface*> M;
		for (int32 s = 0; s < Ism->GetNumMaterials(); ++s) M.Add(Ism->GetMaterial(s));
		Out.Mats.Add(M);
		Ism->UpdateInstanceTransform(Idx, Hidden, true, true, true);
	};
	Take(Models[C.Model], C.Inst);
	if (ModelType[C.Model] >= 0)
	{
		const FVehType& Ty = Types[ModelType[C.Model]];
		for (UInstancedStaticMeshComponent* P : Ty.Rigid) Take(P, C.PartInst);
		for (UInstancedStaticMeshComponent* Wh : Ty.Wheel) Take(Wh, C.PartInst);
	}
	C.GoneT = 10.f; C.V = 0.f; C.bTeleport = true;
	return true;
}

bool ACityLife::StreetPoint(const FVector& Near, float MinD, float MaxD, bool bBig, FVector& OutPos, FVector& OutDir) const
{
	TArray<int32> Cand;
	for (int32 i = 0; i < Lanes.Num(); ++i)
	{
		const FLane& L = Lanes[i];
		if (L.Len < 2500.f || (bBig && !L.bBig)) continue;
		const float D = FVector::Dist2D(LanePos(L, L.Len * 0.5f), Near);
		if (D >= MinD && D <= MaxD) Cand.Add(i);
	}
	if (!Cand.Num()) return bBig ? StreetPoint(Near, MinD, MaxD, false, OutPos, OutDir) : false;
	const FLane& L = Lanes[Cand[FMath::RandRange(0, Cand.Num() - 1)]];
	OutPos = LanePos(L, L.Len * 0.5f);
	OutDir = FVector(L.D, 0.f).GetSafeNormal();
	return true;
}
