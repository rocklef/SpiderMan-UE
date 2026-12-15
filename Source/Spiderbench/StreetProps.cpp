#include "StreetProps.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Math/RandomStream.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "PhysicsEngine/BodySetup.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"
#include "Engine/CollisionProfile.h"

namespace
{
	// one placed look: its parts (static meshes laid out as in their source file) and the point of that layout that
	// goes on the placement (the kit's footprint centre, cm in mesh space)
	struct FKit { TArray<FString> Parts; FVector Centre = FVector::ZeroVector; };
	struct FRule
	{
		FString Pool;
		TArray<FKit> Kits;
		float CullM = 300.f;
		bool bShadow = true;
		float YawAdd = 0.f;            // deg, on top of the placement's yaw
		bool bRandomYaw = false;
		int32 Count = 1;               // copies per placement (piles)
		float Scatter = 0.f;           // cm radius of a pile
		FVector2D Scale = FVector2D(1.f, 1.f);
		FVector2D Local = FVector2D::ZeroVector;   // cm offset in the placement frame: x along the curb, y toward the road
		bool bCollide = true;          // the kit's first (main) part blocks the player
	};

	FString HQ(const TCHAR* Folder, const TCHAR* Mesh) { return FString::Printf(TEXT("/Game/CityLife/PropsHQ/%s/%s/StaticMeshes/%s.%s"), Folder, Folder, Mesh, Mesh); }
	FString Old(const TCHAR* Name) { return FString::Printf(TEXT("/Game/CityLife/Props/%s/StaticMeshes/%s.%s"), Name, Name, Name); }
	FString OldB(const TCHAR* Name) { return FString::Printf(TEXT("/Game/CityLife/Props/props/StaticMeshes/%s.%s"), Name, Name); }
	FKit One(const FString& P) { FKit K; K.Parts.Add(P); return K; }
	FKit Kit(const TCHAR* Folder, std::initializer_list<const TCHAR*> Meshes, FVector Centre)
	{
		FKit K; K.Centre = Centre;
		for (const TCHAR* M : Meshes) K.Parts.Add(HQ(Folder, M));
		return K;
	}
	FRule R(const TCHAR* Pool, TArray<FKit> Kits, float CullM, bool bShadow = true)
	{
		FRule X; X.Pool = Pool; X.Kits = MoveTemp(Kits); X.CullM = CullM; X.bShadow = bShadow; return X;
	}

	TArray<FRule> Rules()
	{
		TArray<FRule> Out;
		// --- realistic scans (Patch / Poly Haven) ---
		Out.Add(R(TEXT("hydrant"), {
			Kit(TEXT("fireHydrant"), {TEXT("fire_hydrant"), TEXT("fire_hydrant_cap_01"), TEXT("fire_hydrant_cap_02"), TEXT("fire_hydrant_cap_03"), TEXT("fire_hydrant_chain")}, FVector(-29.6f, 0, 0)),
			Kit(TEXT("fireHydrant"), {TEXT("fire_hydrant_aged"), TEXT("fire_hydrant_cap_01_aged"), TEXT("fire_hydrant_cap_02_aged"), TEXT("fire_hydrant_cap_03_aged"), TEXT("fire_hydrant_chain_aged")}, FVector(30.4f, 0, 0)) }, 300.f));
		Out.Add(R(TEXT("trash"), {   // the can only: the file's open lid lies beside it
			Kit(TEXT("metalTrashCan"), {TEXT("metal_trash_can"), TEXT("metal_trash_can_handle_left"), TEXT("metal_trash_can_handle_right")}, FVector(56.35f, 0, 0)),
			Kit(TEXT("metalTrashCan"), {TEXT("metal_trash_can_rust"), TEXT("metal_trash_can_rust_handle_left"), TEXT("metal_trash_can_rust_handle_right")}, FVector(-43.55f, 0, 0)) }, 320.f));
		Out.Last().bRandomYaw = true;
		{
			FRule B = R(TEXT("bags"), { Kit(TEXT("trashbag"), {TEXT("trashbag")}, FVector::ZeroVector) }, 240.f);
			B.Count = 3; B.Scatter = 45.f; B.bRandomYaw = true; B.Scale = FVector2D(0.8f, 1.15f);
			Out.Add(B);
		}
		Out.Add(R(TEXT("bench"), {   // the backed two-seat bench of the modular seating kit (back on -Y, like the browser bench)
			Kit(TEXT("modularStreetSeating"), {TEXT("seat"), TEXT("seat_back"), TEXT("back_support_l"), TEXT("back_support_r"), TEXT("crossbar"),
				TEXT("legs_single"), TEXT("legs_double"), TEXT("suspended_support_01"), TEXT("arm_rest_01"), TEXT("arm_rest_02")}, FVector(-94.4f, 0, 0)) }, 260.f));
		Out.Add(R(TEXT("planter"), { Kit(TEXT("planterBox02"), {TEXT("planterBox02")}, FVector::ZeroVector) }, 260.f));
		Out.Add(R(TEXT("barrier"), { Kit(TEXT("concreteRoadBarrier02"), {TEXT("concreteRoadBarrier02")}, FVector::ZeroVector) }, 220.f));
		{
			FRule J = R(TEXT("shedjunk"), {
				Kit(TEXT("cardboardBox01"), {TEXT("cardboardBox01")}, FVector::ZeroVector),
				Kit(TEXT("woodenCrate01"), {TEXT("wooden_crate_01"), TEXT("wooden_crate_01_lid"), TEXT("wooden_crate_01_latch")}, FVector::ZeroVector),
				Kit(TEXT("plasticCrate01"), {TEXT("plasticCrate01")}, FVector::ZeroVector),
				Kit(TEXT("barrel01"), {TEXT("barrel01")}, FVector::ZeroVector),
				Kit(TEXT("propaneTank"), {TEXT("propaneTank")}, FVector::ZeroVector) }, 200.f);
			J.Count = 2; J.Scatter = 50.f; J.bRandomYaw = true;
			Out.Add(J);
		}
		{   // new: a signal-controller cabinet behind each traffic mast, doors to the sidewalk
			FRule U = R(TEXT("mast"), { Kit(TEXT("utilityBox02"), {TEXT("utilityBox02")}, FVector::ZeroVector) }, 300.f);
			U.YawAdd = 180.f; U.Local = FVector2D(-160.f, -90.f);
			Out.Add(U);
		}
		// --- modelled in Patch cloud Blender (Tools/blender/street_props.py), same footprint as the browser models ---
		auto B = [](const TCHAR* N) { return One(HQ(N, N)); };
		Out.Add(R(TEXT("lamp"), { One(Old(TEXT("lamppost"))) }, 460.f));   // (browser model until a lamp is modelled)
		Out.Add(R(TEXT("mast"), { B(TEXT("trafficMastHQ")) }, 560.f));
		Out.Add(R(TEXT("post"), { B(TEXT("trafficPostHQ")) }, 320.f));
		Out.Add(R(TEXT("news"), { B(TEXT("newsstandHQ")) }, 380.f));
		Out.Add(R(TEXT("cart"), { B(TEXT("hotdogCartHQ")) }, 360.f));
		Out.Add(R(TEXT("mailbox"), { B(TEXT("mailboxHQ")) }, 240.f));
		Out.Add(R(TEXT("kiosk"), { B(TEXT("linkKioskHQ")) }, 300.f));
		Out.Add(R(TEXT("busstop"), { B(TEXT("busStopSignHQ")) }, 250.f, false));
		Out.Add(R(TEXT("meter"), { B(TEXT("meterHQ")) }, 200.f, false));
		Out.Add(R(TEXT("newsbox"), { B(TEXT("newsboxesHQ")) }, 280.f, false));
		Out.Add(R(TEXT("shelter"), { B(TEXT("busShelterHQ")) }, 260.f));
		Out.Add(R(TEXT("bikerack"), { B(TEXT("bikeRackHQ")) }, 200.f, false));
		Out.Add(R(TEXT("stack"), { B(TEXT("steamStackHQ")) }, 420.f));
		Out.Add(R(TEXT("doorman"), { B(TEXT("doormanCanopyHQ0")), B(TEXT("doormanCanopyHQ1")), B(TEXT("doormanCanopyHQ2")) }, 300.f));
		Out.Add(R(TEXT("blade"), { B(TEXT("bladeSignHQ0")), B(TEXT("bladeSignHQ1")), B(TEXT("bladeSignHQ2")) }, 300.f, false));
		// --- the browser's own models (scaffold sheds, Blender-built browser props) ---
		struct FO { const TCHAR* Pool; FString Mesh; float Cull; bool bShadow; };
		const FO Olds[] = {
			{TEXT("shedtop"), Old(TEXT("shedTop")), 420.f, false}, {TEXT("shedsign"), Old(TEXT("shedSign")), 260.f, false},
			{TEXT("subway"), OldB(TEXT("subway")), 240.f, true}, {TEXT("subwaypit"), OldB(TEXT("subwaypit")), 160.f, false},
			{TEXT("dock"), OldB(TEXT("dock")), 140.f, false}, {TEXT("bike"), OldB(TEXT("bike")), 150.f, true},
			{TEXT("bikekiosk"), OldB(TEXT("bikekiosk")), 180.f, true}, {TEXT("shed"), OldB(TEXT("shed")), 420.f, true},
			{TEXT("cone"), OldB(TEXT("cone")), 200.f, false}, {TEXT("drum"), OldB(TEXT("drum")), 200.f, true},
			{TEXT("dumpster"), OldB(TEXT("dumpster")), 250.f, true}, {TEXT("rolloff"), OldB(TEXT("rolloff")), 250.f, true},
			{TEXT("payphone"), OldB(TEXT("payphone")), 250.f, true}, {TEXT("signpole"), OldB(TEXT("signpole")), 250.f, false},
		};
		for (const FO& O : Olds) Out.Add(R(O.Pool, { One(O.Mesh) }, O.Cull, O.bShadow));
		// no collision: litter, overhead signs / canopies and flat things underfoot
		for (FRule& X : Out)
			if (X.Pool == TEXT("bags") || X.Pool == TEXT("shedjunk") || X.Pool == TEXT("doorman") || X.Pool == TEXT("blade")
				|| X.Pool == TEXT("shedtop") || X.Pool == TEXT("shedsign") || X.Pool == TEXT("subwaypit") || X.Pool == TEXT("dock"))
				X.bCollide = false;
		return Out;
	}
}


// -CollProbe: does every imported city mesh block? Per category (/Game/City/<cat>): meshes, collision enabled, complex
// flag, and horizontal traces from outside the mesh bounds toward its centre (Visibility and Pawn) that hit that mesh.
static void ProbeCityCollision(UWorld* W)
{
	struct FS { int32 N = 0, Enabled = 0, Complex = 0, Rays = 0, HitVis = 0, HitPawn = 0; };
	TMap<FString, FS> Cat;
	for (TActorIterator<AStaticMeshActor> It(W); It; ++It)
	{
		UStaticMeshComponent* C = It->GetStaticMeshComponent();
		UStaticMesh* SM = C ? C->GetStaticMesh() : nullptr;
		if (!SM) continue;
		FString Path = SM->GetPathName();
		if (!Path.StartsWith(TEXT("/Game/City/"))) continue;
		FString K = Path.Mid(11); K = K.Left(K.Find(TEXT("/")));
		FS& S = Cat.FindOrAdd(K);
		++S.N;
		if (C->GetCollisionEnabled() != ECollisionEnabled::NoCollision) ++S.Enabled;
		if (SM->GetBodySetup() && SM->GetBodySetup()->CollisionTraceFlag == CTF_UseComplexAsSimple) ++S.Complex;
		const FBox B = C->Bounds.GetBox();
		FRandomStream R(S.N);
		for (int32 i = 0; i < 6; ++i)
		{
			const FVector In(R.FRandRange(B.Min.X, B.Max.X), R.FRandRange(B.Min.Y, B.Max.Y), FMath::Lerp(B.Min.Z, B.Max.Z, R.FRandRange(0.05f, 0.6f)));
			const FVector Dir = FRotator(0.f, R.FRandRange(0.f, 360.f), 0.f).Vector();
			const FVector From = In + Dir * (B.GetExtent().Size2D() * 2.f + 500.f);
			FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(CollProbe), true);
			++S.Rays;
			if (C->LineTraceComponent(H, From, In, Q)) { ++S.HitVis; }
			if (W->SweepSingleByChannel(H, From, In, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(30.f), Q) && H.GetComponent() == C) ++S.HitPawn;
		}
	}
	for (const TPair<FString, FS>& E : Cat)
		UE_LOG(LogTemp, Warning, TEXT("SB_COLL %-22s meshes=%d enabled=%d complex=%d rays=%d hitMesh=%d hitPawnSweep=%d"), *E.Key, E.Value.N, E.Value.Enabled, E.Value.Complex, E.Value.Rays, E.Value.HitVis, E.Value.HitPawn);
}

AStreetProps::AStreetProps()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Static);   // the prop HISMs are static: a movable parent refuses them
}

UHierarchicalInstancedStaticMeshComponent* AStreetProps::Comp(const FString& MeshPath, float CullM)
{
	if (TObjectPtr<UHierarchicalInstancedStaticMeshComponent>* C = Comps.Find(MeshPath)) return *C;
	UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *MeshPath);
	if (!SM) { UE_LOG(LogTemp, Warning, TEXT("SB_PROPS missing mesh %s"), *MeshPath); Comps.Add(MeshPath, nullptr); return nullptr; }
	UHierarchicalInstancedStaticMeshComponent* C = NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
	C->SetStaticMesh(SM);
	C->SetMobility(EComponentMobility::Movable);   // the boss fight smashes props off the street
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCullDistances(CullM * 80.f, CullM * 100.f);
	C->SetupAttachment(Root);
	C->RegisterComponent();
	Comps.Add(MeshPath, C);
	return C;
}

void AStreetProps::BeginPlay()
{
	Super::BeginPlay();
	if (FParse::Param(FCommandLine::Get(), TEXT("CollProbe"))) ProbeCityCollision(GetWorld());
	FString Text;
	const FString Path = FPaths::ProjectDir() / TEXT("Data/props_browser.json");
	TSharedPtr<FJsonObject> J;
	if (!FFileHelper::LoadFileToString(Text, *Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("SB_PROPS cannot read %s"), *Path);
		return;
	}
	TMap<FString, TPair<float, bool>> Look;   // mesh -> (cull m, shadow)
	TSet<FString> Collide;                    // meshes that block the player
	int32 Placed = 0;
	for (const FRule& Ru : Rules())
	{
		const TArray<TSharedPtr<FJsonValue>>* Items;
		if (!J->TryGetArrayField(Ru.Pool, Items)) continue;
		FRandomStream Rng(int32(GetTypeHash(Ru.Pool) ^ (Ru.Kits[0].Parts[0].Len() * 7919)));
		for (const TSharedPtr<FJsonValue>& V : *Items)
		{
			const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
			const FVector At(A[0]->AsNumber() * 100.f, A[2]->AsNumber() * 100.f, A[1]->AsNumber() * 100.f);
			const float Yaw = -FMath::RadiansToDegrees(float(A[3]->AsNumber()));
			const FRotator Frame(0.f, Yaw, 0.f);
			// placement frame: browser local +x (along the curb) = UE local +X, +z (toward the road) = UE local +Y
			const FVector Base = At + Frame.RotateVector(FVector(Ru.Local.X, Ru.Local.Y, 0.f));
			for (int32 c = 0; c < Ru.Count; ++c)
			{
				const FKit& K = Ru.Kits[Rng.RandRange(0, Ru.Kits.Num() - 1)];
				const float Y = (Ru.bRandomYaw ? Rng.FRandRange(0.f, 360.f) : Yaw + Ru.YawAdd);
				const float S = Rng.FRandRange(Ru.Scale.X, Ru.Scale.Y);
				FVector P = Base;
				if (Ru.Scatter > 0.f && Ru.Count > 1) P += FRotator(0.f, Rng.FRandRange(0.f, 360.f), 0.f).RotateVector(FVector(Rng.FRandRange(0.f, Ru.Scatter), 0.f, 0.f));
				const FRotator Rot(0.f, Y, 0.f);
				for (const FString& Part : K.Parts)
				{
						if (Ru.bCollide && &Part == &K.Parts[0]) Collide.Add(Part);
					// the part keeps its place in the kit; the kit's centre sits on the placement
					Pending.FindOrAdd(Part).Add(FTransform(Rot, P - Rot.RotateVector(K.Centre * S), FVector(S)));
					TPair<float, bool>& L = Look.FindOrAdd(Part, TPair<float, bool>(Ru.CullM, Ru.bShadow));
					L.Key = FMath::Max(L.Key, Ru.CullM);
				}
				++Placed;
			}
		}
	}
	int32 Inst = 0, Coll = 0;
	const double T0 = FPlatformTime::Seconds();
	for (TPair<FString, TArray<FTransform>>& E : Pending)
	{
		const TPair<float, bool>& L = Look[E.Key];
		if (UHierarchicalInstancedStaticMeshComponent* C = Comp(E.Key, L.Key))
		{
			C->SetCastShadow(L.Value);
			if (Collide.Contains(E.Key))
			{   // blocks the player (its box), but webs and the camera pass: no web anchors on a mailbox, no camera pops
				C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
				C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				C->SetCollisionObjectType(ECC_WorldDynamic);   // Rhino's capsule ignores WorldDynamic: he ploughs through street furniture, never snags or stands on it
				C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
				C->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
				++Coll;
			}
			C->AddInstances(E.Value, false, true);
			Inst += E.Value.Num();
		}
	}
	Pending.Empty();
	UE_LOG(LogTemp, Warning, TEXT("SB_PROPS placed %d props as %d instances in %d meshes (%d colliding) in %.1fs"), Placed, Inst, Comps.Num(), Coll, FPlatformTime::Seconds() - T0);
}

int32 AStreetProps::SmashAround(const FVector& P, float R, int32 Max, TArray<FSmashed>& Out)
{
	int32 N = 0;
	for (TPair<FString, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>>& E : Comps)
	{
		UHierarchicalInstancedStaticMeshComponent* C = E.Value;
		if (!C || N >= Max) continue;
		TArray<int32> Hit = C->GetInstancesOverlappingSphere(P, R, true);
		Hit.Sort([](int32 A, int32 B) { return A > B; });   // highest first: removals never shift one still to come
		for (int32 I : Hit)
		{
			if (N >= Max) break;
			FSmashed S;
			S.Mesh = C->GetStaticMesh();
			for (int32 s = 0; s < C->GetNumMaterials(); ++s) S.Mats.Add(C->GetMaterial(s));
			if (!C->GetInstanceTransform(I, S.T, true)) continue;
			C->RemoveInstance(I);
			Out.Add(S);
			++N;
		}
	}
	return N;
}
