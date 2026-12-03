#include "LabDirector.h"
#include "CineCameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "UObject/ConstructorHelpers.h"
#include "HAL/IConsoleManager.h"
#include "PhysicsEngine/BodySetup.h"

namespace
{
	FVector LabWheel(const FString& M)
	{   // same table as CityLife (front axle x, rear axle x, radius cm)
		static const TMap<FString, FVector> W = {
			{TEXT("bus"), FVector(368.8f, -292.8f, 59.3f)}, {TEXT("cross"), FVector(138.f, -128.f, 35.f)}, {TEXT("hatch"), FVector(127.f, -136.f, 31.5f)},
			{TEXT("pickup"), FVector(195.f, -173.f, 40.f)}, {TEXT("sedan"), FVector(147.5f, -134.5f, 33.f)}, {TEXT("sedan2"), FVector(147.f, -131.f, 33.5f)},
			{TEXT("suv"), FVector(150.f, -137.f, 37.f)}, {TEXT("suv2"), FVector(162.5f, -132.5f, 40.f)}, {TEXT("taxi"), FVector(171.5f, -119.5f, 34.5f)},
			{TEXT("taxi_gr"), FVector(148.f, -134.f, 33.f)}, {TEXT("taxi_hy"), FVector(137.f, -133.f, 32.f)}, {TEXT("taxi_mv"), FVector(159.f, -144.f, 35.f)},
			{TEXT("tour"), FVector(341.5f, -310.f, 55.9f)}, {TEXT("truck"), FVector(241.5f, -259.f, 47.f)}, {TEXT("van"), FVector(207.f, -168.f, 36.f)}};
		const FVector* F = W.Find(M);
		return F ? *F : FVector::ZeroVector;
	}
	const FLinearColor GPaints[] = {FLinearColor(0.75f, 0.06f, 0.05f), FLinearColor(0.9f, 0.9f, 0.88f), FLinearColor(0.02f, 0.02f, 0.025f),
		FLinearColor(0.35f, 0.37f, 0.4f), FLinearColor(0.05f, 0.12f, 0.35f), FLinearColor(0.91f, 0.4f, 0.0f)};
}

ALabDirector::ALabDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cyl(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	auto Shape = [&](const TCHAR* N, UStaticMesh* M, const FVector& Loc, const FRotator& Rot, const FVector& Scale)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(N);
		C->SetupAttachment(Root);
		C->SetStaticMesh(M);
		C->SetRelativeLocation(Loc); C->SetRelativeRotation(Rot); C->SetRelativeScale3D(Scale);
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		return C;
	};
	// the studio: 60 m grid floor, a white cyclorama behind the subject (camera on -X looking +X), the 1.8 m pole
	Floor = Shape(TEXT("Floor"), Cube.Object, FVector(0, 0, -5.f), FRotator::ZeroRotator, FVector(60.f, 60.f, 0.1f));
	Wall = Shape(TEXT("Wall"), Cube.Object, FVector(1600.f, 0, 1000.f), FRotator::ZeroRotator, FVector(0.2f, 60.f, 20.f));
	Cove = Shape(TEXT("Cove"), Cyl.Object, FVector(1090.f, 0, 500.f), FRotator(0.f, 0.f, 90.f), FVector(10.f, 10.f, 60.f));
	Pole = Shape(TEXT("Pole"), Cyl.Object, FVector(0, -260.f, 85.f), FRotator::ZeroRotator, FVector(0.07f, 0.07f, 1.7f));
	PoleTop = Shape(TEXT("PoleTop"), Cyl.Object, FVector(0, -260.f, 175.f), FRotator::ZeroRotator, FVector(0.08f, 0.08f, 0.1f));
	Cove->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Key = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Key"));
	Key->SetupAttachment(Root);
	Key->SetMobility(EComponentMobility::Movable);
	Key->SetRelativeRotation(FRotator(-42.f, 35.f, 0.f));
	Key->SetIntensity(6.f);
	Rim = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Rim"));
	Rim->SetupAttachment(Root);
	Rim->SetMobility(EComponentMobility::Movable);
	Rim->SetRelativeRotation(FRotator(-28.f, 200.f, 0.f));
	Rim->SetIntensity(2.5f);
	Rim->SetCastShadows(false);
	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(Root);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->bRealTimeCapture = true;
	Sky->SetIntensity(1.4f);
	Post = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Post"));
	Post->SetupAttachment(Root);
	Post->bUnbound = true;
	FPostProcessSettings& P = Post->Settings;
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0.f;   // stills: never smear a wheel / a limb
	P.bOverride_BloomIntensity = true; P.BloomIntensity = 0.2f;
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = 0.f;
	P.bOverride_AutoExposureMinBrightness = true; P.AutoExposureMinBrightness = 1.f;   // a fixed, repeatable exposure
	P.bOverride_AutoExposureMaxBrightness = true; P.AutoExposureMaxBrightness = 1.f;

	Cam = CreateDefaultSubobject<UCineCameraComponent>(TEXT("Cam"));
	Cam->SetupAttachment(Root);
	Cam->Filmback.SensorWidth = 23.76f; Cam->Filmback.SensorHeight = 13.365f;
	Cam->FocusSettings.FocusMethod = ECameraFocusMethod::DoNotOverride;
	Cam->CurrentAperture = 16.f;

	PersonComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Person"));
	PersonComp->SetupAttachment(Root);
	PersonComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	PersonComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PropComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Prop"));
	PropComp->SetupAttachment(Root);
	PropComp->SetMobility(EComponentMobility::Movable);
	PropComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CarComp = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Car"));
	CarComp->SetupAttachment(Root);
	CarComp->SetMobility(EComponentMobility::Movable);
	CarComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CarComp->NumCustomDataFloats = 8;
}

void ALabDirector::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AssetLab/M_LabFloor.M_LabFloor"))) Floor->SetMaterial(0, M);
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AssetLab/M_LabWhite.M_LabWhite"))) { Wall->SetMaterial(0, M); Cove->SetMaterial(0, M); Pole->SetMaterial(0, M); }
	if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AssetLab/M_LabRed.M_LabRed"))) PoleTop->SetMaterial(0, M);
	NightMPC = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/City/MPC_City.MPC_City"));
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.FullyLoadUsedTextures"))) V->Set(1);
	OutDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("AssetLab/shots"));
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectSavedDir() / TEXT("AssetLab/measure.json"))))
		FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Measure);
	BuildShots();
	UE_LOG(LogTemp, Display, TEXT("SB_LAB %d shots (%d people, %d statics), measure.json %s"), Shots.Num(), People.Num(), Statics.Num(), Measure.IsValid() ? TEXT("loaded") : TEXT("MISSING"));
}

void ALabDirector::BuildShots()
{
	FString Only, Pick;
	FParse::Value(FCommandLine::Get(), TEXT("LabOnly="), Only);
	FParse::Value(FCommandLine::Get(), TEXT("LabPick="), Pick, false);   // (false: the list has commas)   // -LabPick=a,b,c: only assets with these names
	TArray<FString> Picks; Pick.ParseIntoArray(Picks, TEXT(","));
	auto Picked = [&](const FString& N) { return Picks.Num() == 0 || Picks.Contains(N); };
	IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
	AR.ScanPathsSynchronous({TEXT("/Game/CityLife")}, true);
	TArray<FAssetData> Found;
	FString PeopleDir = TEXT("/Game/CityLife/People");
	FParse::Value(FCommandLine::Get(), TEXT("LabPeople="), PeopleDir);   // -LabPeople=<content folder> (e.g. a test import)
	AR.ScanPathsSynchronous({PeopleDir}, true);
	AR.GetAssetsByPath(FName(*PeopleDir), Found, true);
	Found.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackagePath.LexicalLess(B.PackagePath); });
	for (const FAssetData& A : Found)
	{
		if (A.AssetClassPath != USkeletalMesh::StaticClass()->GetClassPathName()) continue;
		if (PeopleDir == TEXT("/Game/CityLife/People") && !A.PackagePath.ToString().EndsWith(TEXT("/fbx"))) continue;   // FBX people only
		FPerson P;
		P.Mesh = Cast<USkeletalMesh>(A.GetAsset());
		TArray<FString> Parts; A.PackagePath.ToString().ParseIntoArray(Parts, TEXT("/"));
		P.Name = Parts.Num() > 3 ? Parts[3] : A.AssetName.ToString();
		TArray<FAssetData> Clips;
		AR.GetAssetsByPath(A.PackagePath, Clips, true);   // the clips under the mesh's own folder   // every clip under the person's folder
		Clips.RemoveAll([](const FAssetData& C) { return C.AssetClassPath != UAnimSequence::StaticClass()->GetClassPathName(); });
		Clips.Sort([](const FAssetData& X, const FAssetData& Y) { return X.AssetName.LexicalLess(Y.AssetName); });
		for (const FAssetData& C : Clips) if (UAnimSequence* S = Cast<UAnimSequence>(C.GetAsset())) { P.Clips.Add(S); KeepAlive.Add(S); }
		if (P.Mesh) KeepAlive.Add(P.Mesh);
		if (P.Mesh && Picked(P.Name)) People.Add(P);
	}
	FString ColJson = TEXT("{");
	for (const TCHAR* Dir : {TEXT("/Game/CityLife/Vehicles"), TEXT("/Game/CityLife/Props")})
	{
		TArray<FAssetData> S;
		AR.GetAssetsByPath(FName(Dir), S, true);
		int32 NMesh = 0; for (const FAssetData& A : S) NMesh += A.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName();
		UE_LOG(LogTemp, Display, TEXT("SB_LAB %s: %d assets, %d static meshes, first=%s class=%s"), Dir, S.Num(), NMesh,
			S.Num() ? *S[0].AssetName.ToString() : TEXT("-"), S.Num() ? *S[0].AssetClassPath.ToString() : TEXT("-"));
		S.Sort([](const FAssetData& A, const FAssetData& B) { return A.AssetName.LexicalLess(B.AssetName); });
		for (const FAssetData& A : S)
			if (A.AssetClassPath == UStaticMesh::StaticClass()->GetClassPathName())
			{
				FStatic X; X.Mesh = Cast<UStaticMesh>(A.GetAsset()); X.Name = A.AssetName.ToString();
				if (X.Mesh)
				{   // collision shapes, measured for every mesh (Python cannot read the body setup's shape lists)
					const UBodySetup* B = X.Mesh->GetBodySetup();
					ColJson += FString::Printf(TEXT("%s\"%s\": %d"), ColJson.Len() > 1 ? TEXT(", ") : TEXT(""), *X.Name,
						B ? B->AggGeom.BoxElems.Num() + B->AggGeom.ConvexElems.Num() + B->AggGeom.SphylElems.Num() + B->AggGeom.SphereElems.Num() : 0);
				}
				X.bVehicle = FString(Dir).Contains(TEXT("Vehicles")); X.Wheel = LabWheel(X.Name);
				if (X.Mesh && Picked(X.Name)) { Statics.Add(X); KeepAlive.Add(X.Mesh); }
			}
	}
	FFileHelper::SaveStringToFile(ColJson + TEXT("}"), *(FPaths::ProjectSavedDir() / TEXT("AssetLab/collision.json")));
	auto ClipMeasure = [&](const FString& Person, const FString& Clip) -> TSharedPtr<FJsonObject>
	{
		const TSharedPtr<FJsonObject>* Pp; const TSharedPtr<FJsonObject>* Cl; const TSharedPtr<FJsonObject>* One;
		if (Measure.IsValid() && Measure->TryGetObjectField(TEXT("people"), Pp) && (*Pp)->TryGetObjectField(Person, Cl)
			&& (*Cl)->TryGetObjectField(TEXT("clips"), One) && (*One)->HasField(Clip)) return (*One)->GetObjectField(Clip);
		return nullptr;
	};
	static const TCHAR* Turn[] = {TEXT("front"), TEXT("side"), TEXT("back"), TEXT("side2")};
	static const float TurnYaw[] = {180.f, 90.f, 0.f, 270.f};
	if (Only.IsEmpty() || Only == TEXT("people"))
		for (int32 i = 0; i < People.Num(); ++i)
		{
			const FPerson& P = People[i];
			UAnimSequence* Idle = nullptr;
			FString TurnClip = TEXT("idle_neutral");
			FParse::Value(FCommandLine::Get(), TEXT("LabTurnClip="), TurnClip);   // -LabTurnClip=<part of a clip name> for the turntable pose
			for (UAnimSequence* S : P.Clips) if (S->GetName().Contains(TurnClip)) Idle = S;
			for (int32 k = 0; k < 4; ++k)
			{
				FShot S; S.Kind = EKind::Person; S.Asset = i; S.Cat = TEXT("people"); S.Name = P.Name; S.Tag = FString::Printf(TEXT("turn_%s"), Turn[k]);
				S.Yaw = TurnYaw[k]; S.Clip = Idle ? Idle->GetFName() : NAME_None; S.ClipT = 0.5f; S.bFirst = k == 0;
				Shots.Add(S);
			}
			FString KneeClip, ArmClip; float KneeT = 0.f, ArmT = 0.f, KneeMin = 1e9f, ArmMax = -1e9f;
			for (UAnimSequence* C : P.Clips)
			{
				const FString N = C->GetName().RightChop(2);
				FShot S; S.Kind = EKind::Person; S.Asset = i; S.Cat = TEXT("people"); S.Name = P.Name; S.Tag = FString(TEXT("clip_")) + N;
				S.Yaw = 90.f; S.Clip = C->GetFName(); S.ClipT = C->GetPlayLength() * 0.3f;
				Shots.Add(S);
				if (TSharedPtr<FJsonObject> M = ClipMeasure(P.Name, N))
				{
					double Km = 0, Kt = 0, Hm = 0, Ht = 0;
					if (M->TryGetNumberField(TEXT("knee_min_deg"), Km) && M->TryGetNumberField(TEXT("knee_t"), Kt) && Km < KneeMin) { KneeMin = Km; KneeT = Kt; KneeClip = C->GetName(); }
					if (M->TryGetNumberField(TEXT("hand_max_cm"), Hm) && M->TryGetNumberField(TEXT("hand_t"), Ht) && Hm > ArmMax) { ArmMax = Hm; ArmT = Ht; ArmClip = C->GetName(); }
				}
			}
			if (!KneeClip.IsEmpty())
			{
				FShot S; S.Kind = EKind::Person; S.Asset = i; S.Cat = TEXT("people"); S.Name = P.Name; S.Tag = TEXT("deform_knees");
				S.Yaw = 140.f; S.Clip = FName(*KneeClip); S.ClipT = KneeT; S.Cam = 1; Shots.Add(S);
			}
			if (!ArmClip.IsEmpty())
			{
				FShot S; S.Kind = EKind::Person; S.Asset = i; S.Cat = TEXT("people"); S.Name = P.Name; S.Tag = TEXT("deform_arms");
				S.Yaw = 160.f; S.Clip = FName(*ArmClip); S.ClipT = ArmT; S.Cam = 2; Shots.Add(S);
			}
		}
	for (int32 i = 0; i < Statics.Num(); ++i)
	{
		const FStatic& X = Statics[i];
		const FString Cat = X.bVehicle ? TEXT("vehicles") : TEXT("props");
		if (!Only.IsEmpty() && Only != Cat) continue;
		for (int32 k = 0; k < 4; ++k)
		{
			FShot S; S.Kind = X.bVehicle ? EKind::Vehicle : EKind::Prop; S.Asset = i; S.Cat = Cat; S.Name = X.Name;
			S.Tag = FString::Printf(TEXT("turn_%s"), Turn[k]); S.Yaw = TurnYaw[k] + 30.f * (k == 0); S.bFirst = k == 0;
			Shots.Add(S);
		}
		FShot L; L.Kind = X.bVehicle ? EKind::Vehicle : EKind::Prop; L.Asset = i; L.Cat = Cat; L.Name = X.Name;
		L.Tag = TEXT("lights_on"); L.Yaw = 150.f; L.Night = 1.f; L.Cam = 4; Shots.Add(L);
		if (X.bVehicle)
		{
			for (float A : {0.f, 0.9f})
			{
				FShot W = L; W.Tag = FString::Printf(TEXT("wheel_%03d"), FMath::RoundToInt(FMath::RadiansToDegrees(A))); W.Night = 0.f; W.Cam = 3; W.Yaw = 0.f; W.WheelAngle = A;
				Shots.Add(W);
			}
			FShot Pn = L; Pn.Tag = TEXT("paints"); Pn.Night = 0.f; Pn.Cam = 0; Pn.Yaw = 90.f; Pn.bPaints = true; Shots.Add(Pn);
		}
	}
}

void ALabDirector::Setup(const FShot& S)
{
	if (NightMPC) UKismetMaterialLibrary::SetScalarParameterValue(this, NightMPC, FName(TEXT("NightK")), S.Night);
	Key->SetIntensity(S.Night > 0.5f ? 1.2f : 6.f);
	Rim->SetIntensity(S.Night > 0.5f ? 0.6f : 2.5f);
	Sky->SetIntensity(S.Night > 0.5f ? 0.4f : 1.4f);
	PersonComp->SetVisibility(S.Kind == EKind::Person);
	PropComp->SetVisibility(S.Kind == EKind::Prop);
	CarComp->SetVisibility(S.Kind == EKind::Vehicle);
	FBox Box(ForceInit);
	if (S.Kind == EKind::Person)
	{
		const FPerson& P = People[S.Asset];
		if (PersonComp->GetSkeletalMeshAsset() != P.Mesh) PersonComp->SetSkeletalMesh(P.Mesh);
		PersonComp->SetRelativeRotation(FRotator(0.f, S.Yaw - 90.f, 0.f));   // PedYaw -90: mesh forward -> actor +X
		UAnimSequence* A = nullptr;
		for (UAnimSequence* C : P.Clips) if (C->GetFName() == S.Clip) A = C;
		if (A)
		{
			PersonComp->PlayAnimation(A, false);
			PersonComp->SetPosition(S.ClipT, false);
			PersonComp->SetPlayRate(0.f);
		}
		Box = FBox(FVector(-40, -40, 0), FVector(40, 40, 180));
	}
	else
	{
		const FStatic& X = Statics[S.Asset];
		Box = X.Mesh->GetBoundingBox();
		if (S.Kind == EKind::Prop)
		{
			PropComp->SetStaticMesh(X.Mesh);
			PropComp->SetRelativeRotation(FRotator(0.f, S.Yaw, 0.f));
		}
		else
		{
			CarComp->ClearInstances();
			if (CarComp->GetStaticMesh() != X.Mesh) CarComp->SetStaticMesh(X.Mesh);
			const int32 N = S.bPaints ? 6 : 1;
			for (int32 k = 0; k < N; ++k)
			{
				const float Off = (k - (N - 1) * 0.5f) * (Box.GetSize().Y + 90.f);   // the lineup runs across the frame (Y)
				const int32 I = CarComp->AddInstance(FTransform(FRotator(0.f, S.Yaw, 0.f), FVector(0, Off, FMath::Max(0.f, -X.Mesh->GetBoundingBox().Min.Z))), false);   // same lift as the city
				const bool bTaxi = X.Name.StartsWith(TEXT("taxi"));
				const FLinearColor Pc = (!S.bPaints && bTaxi) ? FLinearColor(0.91f, 0.4f, 0.0f) : GPaints[(S.bPaints ? k : 0) % 6];
				CarComp->SetCustomData(I, {Pc.R, Pc.G, Pc.B, S.WheelAngle, (float)X.Wheel.X, (float)X.Wheel.Y, (float)X.Wheel.Z, 0.f}, true);
			}
			if (S.bPaints) { const float Wd = (Box.GetSize().Y + 90.f) * 3.f; Box = FBox(FVector(Box.Min.X, -Wd, 0), FVector(Box.Max.X, Wd, Box.Max.Z)); }
		}
	}
	// Spider-Man for scale: standing beside the subject, out of its way
	if (ACharacter* H = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0)))
	{
		H->GetCharacterMovement()->DisableMovement();
		const float Side = (S.Kind == EKind::Person ? 110.f : Box.GetExtent().GetMax() + 110.f);
		H->SetActorLocationAndRotation(FVector(-40.f, Side, H->GetDefaultHalfHeight() + 2.f), FRotator(0.f, 180.f, 0.f));
		H->SetActorHiddenInGame(S.Cam == 1 || S.Cam == 2 || S.Cam == 3 || S.bPaints);
	}
	// camera
	const float R = FMath::Max(Box.GetExtent().Size(), 60.f);
	FVector Target = Box.GetCenter(), CamPos;
	float Focal = 35.f;
	switch (S.Cam)
	{
	case 1: Focal = 35.f; Target = FVector(0, 0, 50.f); CamPos = FVector(-260.f, -90.f, 70.f); break;               // legs close-up
	case 2: Focal = 50.f; Target = FVector(0, 0, 135.f); CamPos = FVector(-250.f, -40.f, 150.f); break;             // arms / shoulders
	case 3: Focal = 60.f; Target = FVector(S.WheelAngle * 0.f + (float)Statics[S.Asset].Wheel.X, -Box.Max.Y, (float)Statics[S.Asset].Wheel.Z);
		CamPos = Target + FVector(0, -260.f, 10.f); break;                                                         // the front wheel, side on
	case 4:   // lights on: from eye height looking up at it (lamp lenses face down)
	{
		const float Half = FMath::DegreesToRadians(Cam->GetHorizontalFieldOfView() * 0.5f * 0.56f);
		const float D = R / FMath::Tan(Half) * 1.1f + 60.f;
		CamPos = FVector(Target.X - D, Target.Y - D * 0.25f, 160.f);
		break;
	}
	default:
		if (S.Kind == EKind::Person) { Target = FVector(0, 0, 92.f); CamPos = FVector(-420.f, 0, 120.f); }
		else
		{
			const float Half = FMath::DegreesToRadians(Cam->GetHorizontalFieldOfView() * 0.5f * 0.56f);
			const float D = R / FMath::Tan(Half) * 1.15f + 60.f;
			CamPos = Target + FRotator(-14.f, 0.f, 0.f).Vector() * -D;
		}
	}
	Cam->SetCurrentFocalLength(Focal);
	Cam->SetWorldLocationAndRotation(CamPos, (Target - CamPos).Rotation());
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
		if (PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
}

void ALabDirector::Capture(const FShot& S)
{
	const FString File = OutDir / S.Cat / S.Name / (S.Tag + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(File, false, false);
}

void ALabDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
		if (PC->GetViewTarget() != this) PC->SetViewTarget(this);
	StartT += DeltaTime;
	if (StartT < 2.f || !Shots.Num()) return;
	if (Cur < 0) { Cur = 0; Setup(Shots[0]); Wait = 30; return; }
	if (--Wait == 1) Capture(Shots[Cur]);
	if (Wait > 0) return;
	if (++Cur >= Shots.Num())
	{
		UE_LOG(LogTemp, Display, TEXT("SB_LAB done: %d shots in %s"), Shots.Num(), *OutDir);
		FGenericPlatformMisc::RequestExit(false);
		return;
	}
	if (Cur % 100 == 0) UE_LOG(LogTemp, Display, TEXT("SB_LAB %d / %d"), Cur, Shots.Num());
	Setup(Shots[Cur]);
	Wait = Shots[Cur].bFirst ? 24 : 7;   // a new asset streams its textures first
}
