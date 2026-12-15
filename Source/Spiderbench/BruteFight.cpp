#include "BruteFight.h"
#include "SpiderCharacter.h"
#include "SpiderMovementComponent.h"
#include "CityLife.h"
#include "StreetProps.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"

namespace
{
	const TCHAR* GRhino = TEXT("/Game/Rhino/rhino.rhino");
	const TCHAR* GRhinoAnim = TEXT("/Game/Rhino/Anims");
	const float GBossScale = 2.10f;       // the 1.38 m Rhino mesh shown at 2.9 m
	const float GHalfH = 145.f;           // capsule half height (cm)
	const float GPropG = 980.f;           // flung props' gravity (cm/s^2)

	double ClipTime(const UAnimSequence* Seq, float T, bool bLoop)
	{
		const float Len = Seq->GetPlayLength();
		if (Len <= 0.f) return 0.0;
		return bLoop ? FMath::Fmod(FMath::Fmod(T, Len) + Len, Len) : FMath::Clamp(T, 0.f, Len);
	}
	FVector Flat(const FVector& V) { return FVector(V.X, V.Y, 0.f).GetSafeNormal(); }
	FVector RandFlat() { const float A = FMath::FRandRange(0.f, 2.f * PI); return FVector(FMath::Cos(A), FMath::Sin(A), 0.f); }
}

// ================================================================== the clip player
void UBruteAnimInstance::Play(UAnimSequence* Seq, bool bLoop, float Rate, float Blend, float Start, bool bRestart)
{
	if (!Seq) return;
	if (!bRestart && Layers.Num() && Layers.Last().Seq == Seq) { Layers.Last().Rate = Rate; Layers.Last().bLoop = bLoop; return; }
	FBruteLayer L;
	L.Seq = Seq; L.bLoop = bLoop; L.Rate = Rate; L.Time = Start;
	L.Blend = FMath::Max(Blend, 0.f);
	L.Weight = (Layers.Num() == 0 || L.Blend <= 0.f) ? 1.f : 0.f;
	Layers.Add(L);
	while (Layers.Num() > 4) Layers.RemoveAt(0);
}

void UBruteAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	for (FBruteLayer& L : Layers)
	{
		const float Len = L.Seq ? L.Seq->GetPlayLength() : 0.f;
		L.Time += DeltaSeconds * L.Rate;
		if (Len > 0.f && !L.bLoop) L.Time = FMath::Clamp(L.Time, 0.f, Len);
	}
	if (Layers.Num())
	{
		FBruteLayer& Top = Layers.Last();
		Top.Weight = Top.Blend > 0.f ? FMath::Min(1.f, Top.Weight + DeltaSeconds / Top.Blend) : 1.f;
		if (Top.Weight >= 1.f && Layers.Num() > 1) Layers.RemoveAt(0, Layers.Num() - 1);
	}
}

void FBruteAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	Layers = CastChecked<UBruteAnimInstance>(InAnimInstance)->Layers;
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
}

void FBrutePoseNode::Evaluate_AnyThread(FPoseContext& Output)
{
	const FBruteAnimProxy* P = static_cast<FBruteAnimProxy*>(Output.AnimInstanceProxy);
	const bool bHasClip = P->Layers.Num() && P->Layers[0].Seq;
	if (!bHasClip) Output.ResetToRefPose();
	else
	{
		auto Eval = [](const FBruteLayer& L, FPoseContext& Out)
		{
			FAnimationPoseData Data(Out);
			L.Seq->GetAnimationPose(Data, FAnimExtractContext(ClipTime(L.Seq, L.Time, L.bLoop), false, {}, L.bLoop));
		};
		Eval(P->Layers[0], Output);
		for (int32 I = 1; I < P->Layers.Num(); ++I)
		{
			const FBruteLayer& L = P->Layers[I];
			if (!L.Seq || L.Weight <= 0.f) continue;
			FPoseContext Next(Output);
			Eval(L, Next);
			FAnimationPoseData OutData(Output), NextData(Next);
			FAnimationRuntime::BlendTwoPosesTogetherInPlace(OutData, NextData, 1.f - FMath::SmoothStep(0.f, 1.f, L.Weight));
		}
	}
	if (Output.Pose.GetNumBones() > 0)
	{   // Rhino's FBX root is 100x because its source was in metres. The reference pose already has
		// centimetre-sized geometry, so carrying that scale into runtime multiplies all bone offsets.
		// Keep the measured 2.1x model scale on the component and normalize the animated root bone.
		// The retargeted clips key that root scale as 1 and the Hips translation in centimetres: restore the root's rest
		// scale and bring the Hips translation back to the rig's metres, or every bone collapses onto the hips.
		const FCompactPoseBoneIndex Root(0);
		const FVector RefS = Output.Pose.GetRefPose(Root).GetScale3D();
		Output.Pose[Root].SetScale3D(RefS);
		if (RefS.X > 1.5f)
		{
			const FBoneContainer& BC = Output.Pose.GetBoneContainer();
			const int32 Mi = BC.GetPoseBoneIndexForBoneName(TEXT("Hips"));
			if (Mi != INDEX_NONE)
			{
				const FCompactPoseBoneIndex Hips = BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mi));
				if (Hips.IsValid())
				{
					const FVector Tr = Output.Pose[Hips].GetTranslation();
					if (Tr.Size() > 5.f) Output.Pose[Hips].SetTranslation(Tr / RefS.X);   // only when keyed in cm
				}
			}
		}
	}
}

// ================================================================== flung props
AFlungProp::AFlungProp()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void AFlungProp::Init(ABruteFight* InFight, const TArray<UStaticMesh*>& Meshes, const TArray<TArray<UMaterialInterface*>>& Mats, const FTransform& T, bool bIsCar)
{
	Fight = InFight; bCar = bIsCar;
	SetActorTransform(T);
	FBox Box(ForceInit);
	for (int32 i = 0; i < Meshes.Num(); ++i)
	{
		if (!Meshes[i]) continue;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Meshes[i]);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Root);
		if (Mats.IsValidIndex(i)) for (int32 s = 0; s < Mats[i].Num(); ++s) if (Mats[i][s]) C->SetMaterial(s, Mats[i][s]);
		C->RegisterComponent();
		Parts.Add(C);
		Box += Meshes[i]->GetBoundingBox();
	}
	Scale0 = T.GetScale3D();
	if (!Box.IsValid) Box = FBox(FVector(-50.f), FVector(50.f));
	Extent = Box.GetExtent() * Scale0;
	LocalCentre = Box.GetCenter() * Scale0;
	Radius = FMath::Max(25.f, (Extent.X + Extent.Y + Extent.Z) / 3.f * 0.85f);
	MaxLife = bCar ? 45.f : 30.f;
}

void AFlungProp::InitDebris(ABruteFight* InFight, UStaticMesh* Cube, UMaterialInterface* Mat, const FVector& P, float Size, const FVector& Vel)
{
	Fight = InFight; bDebris = true;
	SetActorLocationAndRotation(P, FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f)));
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetStaticMesh(Cube);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetCastShadow(Size > 25.f);
	if (Mat) C->SetMaterial(0, Mat);
	C->SetupAttachment(Root);
	C->SetRelativeScale3D(FVector(Size / 100.f, Size / 100.f * FMath::FRandRange(0.5f, 1.f), Size / 100.f * FMath::FRandRange(0.4f, 0.9f)));
	C->RegisterComponent();
	Parts.Add(C);
	Extent = FVector(Size * 0.5f);
	Radius = Size * 0.4f;
	MaxLife = 4.f;
	if (InFight) ++InFight->DebrisAlive;
	Throw(Vel, FMath::FRandRange(300.f, 900.f));
}

void AFlungProp::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bDebris) if (ABruteFight* F = Fight.Get()) --F->DebrisAlive;
	Super::EndPlay(Reason);
}

void AFlungProp::Throw(const FVector& Vel, float SpinDegS)
{
	V = Vel; bHeld = false; bRest = false; Life = 0.f; RestT = 0.f;
	Spin = SpinDegS;
	SpinAxis = FVector::CrossProduct(Vel.GetSafeNormal(), FVector::UpVector).GetSafeNormal();
	if (SpinAxis.IsNearlyZero()) SpinAxis = FVector::RightVector;
	SpinAxis = (SpinAxis + FMath::VRand() * 0.35f).GetSafeNormal();
}

void AFlungProp::Tick(float Dt)
{
	Super::Tick(Dt);
	Life += Dt;
	HeldT = bHeld ? HeldT + Dt : 0.f;
	if (bHeld)
	{   // nobody let go of it (holder stunned, the catch interrupted): drop it rather than leave it hanging in the air
		if (HeldT > 5.f) { bHeld = false; Throw(FVector(0, 0, -100.f), 30.f); }
		return;
	}
	if (bRest)
	{   // settle flat onto the face it landed on, then lie there a while
		RestT += Dt;
		const float K = 1.f - FMath::Exp(-14.f * Dt);
		const FQuat Q = FQuat::Slerp(GetActorQuat(), RestQ, K);
		FVector C = Centre();
		C.Z = FMath::Lerp(C.Z, RestZ + RestH, K);
		SetCentre(C, Q);
		const float Keep = bDebris ? 1.2f : MaxLife;
		if (RestT > Keep)
		{   // shrink away
			const float S = 1.f - FMath::Clamp((RestT - Keep) / 0.6f, 0.f, 1.f);
			SetActorScale3D(Scale0 * FMath::Max(S, 0.01f));
			if (S <= 0.f) Destroy();
		}
		return;
	}
	if (Life > (bDebris ? MaxLife : 14.f) || GetActorLocation().Z < -50000.f) { Destroy(); return; }
	V.Z -= GPropG * Dt;
	const FVector C0 = Centre();
	FVector C1 = C0 + V * Dt;
	FQuat Q = FQuat(SpinAxis, FMath::DegreesToRadians(Spin * Dt)) * GetActorQuat();
	FCollisionObjectQueryParams Obj;
	Obj.AddObjectTypesToQuery(ECC_WorldStatic);
	Obj.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Qp(SCENE_QUERY_STAT(FlungProp), false, this);
	FHitResult H;
	const float R = bDebris ? Radius : Radius * 0.8f;
	if (GetWorld()->SweepSingleByObjectType(H, C0, C1, FQuat::Identity, Obj, FCollisionShape::MakeSphere(R), Qp) && !H.bStartPenetrating)
	{
		const FVector N = H.ImpactNormal;
		const float Into = -FVector::DotProduct(V, N);
		if (Into > 600.f && !bDebris)
			if (ABruteFight* F = Fight.Get())
			{
				F->Debris(H.ImpactPoint, bCar ? 6 : 3, FMath::Min(Into * 0.4f, 700.f));
				F->Shake(H.ImpactPoint, bCar ? FMath::Min(Into / 2500.f, 0.7f) : 0.15f, 4000.f);
			}
		C1 = H.Location + N * 2.f;
		V = V + N * Into * 1.3f;   // bounce (restitution 0.3)
		if (N.Z < 0.5f) { V.X *= 0.3f; V.Y *= 0.3f; V.Z = FMath::Min(V.Z, -150.f); }   // hit a wall: slide down it, don't stick to it
		V *= bDebris ? 0.5f : 0.62f;
		Spin *= 0.6f;
		if (N.Z > 0.7f && V.Size() < (bDebris ? 260.f : 340.f))
		{   // rest on the face that points most downward
			bRest = true; RestT = 0.f; RestZ = H.ImpactPoint.Z;
			const FVector Ax[3] = { Q.GetAxisX(), Q.GetAxisY(), Q.GetAxisZ() };
			int32 Best = 0; float BestZ = 0.f;
			for (int32 k = 0; k < 3; ++k) if (FMath::Abs(Ax[k].Z) > BestZ) { BestZ = FMath::Abs(Ax[k].Z); Best = k; }
			if (bCar) Best = 2;   // a car lands on its wheels or its roof, never stands on its nose
			const FVector Down = Ax[Best] * (Ax[Best].Z > 0.f ? -1.f : 1.f);
			RestQ = FQuat::FindBetweenNormals(Down, FVector(0, 0, -1.f)) * Q;
			RestH = Extent[Best] - (Best == 0 ? 0.f : 0.f);
			RestH = FMath::Max(RestH, 5.f);
		}
	}
	SetCentre(C1, Q);
}

// ================================================================== Rhino
ABruteBoss::ABruteBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // his bones are this frame's when the armour follows them
	AutoPossessAI = EAutoPossessAI::Disabled;
	bUseControllerRotationYaw = false;
	GetCapsuleComponent()->InitCapsuleSize(80.f, GHalfH);
	GetCapsuleComponent()->SetCollisionObjectType(ECC_Vehicle);   // traffic (blocks pawns only) does not stop him
	// Keep the follow camera outside Rhino's body. Ignoring the camera probe lets the third-person
	// boom pass through his capsule, putting the camera inside the boss at close combat distance.
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);   // no web anchors on him
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);   // street furniture: smashed by Trample, never blocks or holds him up
	GetMesh()->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator(0.f, -90.f, 0.f));   // centred bounds span capsule height
	GetMesh()->SetRelativeScale3D(FVector(GBossScale));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->bRunPhysicsWithNoController = true;
	M->bOrientRotationToMovement = false;
	M->MaxWalkSpeed = 500.f;
	M->MaxAcceleration = 2600.f;
	M->BrakingDecelerationWalking = 2400.f;
	M->GravityScale = 1.5f;
	M->AirControl = 0.f;
	M->FallingLateralFriction = 0.f;
	M->BrakingDecelerationFalling = 0.f;
	M->MaxStepHeight = 70.f;
}

void ABruteBoss::Setup(ABruteFight* InFight)
{
	Fight = InFight;
	if (USkeletalMesh* SK = LoadObject<USkeletalMesh>(nullptr, GRhino))
	{
		GetMesh()->SetSkeletalMesh(SK);
		GetMesh()->SetAnimInstanceClass(UBruteAnimInstance::StaticClass());
		GetMesh()->InitAnim(true);
		GetMesh()->SetVisibility(true, true);
		GetMesh()->SetHiddenInGame(false, true);
		const FBoxSphereBounds Bounds = SK->GetBounds();
		const FTransform RootRef = SK->GetRefSkeleton().GetRefBonePose().IsEmpty()
			? FTransform::Identity : SK->GetRefSkeleton().GetRefBonePose()[0];
		const FString MaterialPath = GetMesh()->GetMaterial(0) ? GetMesh()->GetMaterial(0)->GetPathName() : TEXT("<none>");
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT Rhino mesh=%s bounds=%.1fx%.1fx%.1fcm rootScale=%s material=%s componentScale=%.2f"),
			*SK->GetPathName(), Bounds.BoxExtent.X * 2.f, Bounds.BoxExtent.Y * 2.f, Bounds.BoxExtent.Z * 2.f,
			*RootRef.GetScale3D().ToString(), *MaterialPath, GetMesh()->GetRelativeScale3D().X);
	}
	else UE_LOG(LogTemp, Warning, TEXT("SB_FIGHT missing body %s"), GRhino);
	HP = MaxHP;
	LastPos = GetActorLocation();
	for (const TCHAR* N : { TEXT("Idle_Loop"), TEXT("Walk_Loop"), TEXT("Jog_Fwd_Loop"), TEXT("Sprint_Loop"), TEXT("Punch_Jab"), TEXT("Punch_Cross"), TEXT("Punch_Enter"),
		TEXT("Sword_Attack"), TEXT("PickUp_Table"), TEXT("Push_Loop"), TEXT("Hit_Chest"), TEXT("Hit_Head"), TEXT("Death01"), TEXT("Fixing_Kneeling"),
		TEXT("Jump_Start"), TEXT("Jump_Loop"), TEXT("Jump_Land"), TEXT("Crouch_Idle_Loop") })
	{   // load his clips now, not mid-fight
		const FString Path = FString::Printf(TEXT("%s/RA_%s.RA_%s"), GRhinoAnim, N, N);
		Clips.Add(FName(N), LoadObject<UAnimSequence>(nullptr, *Path));
	}
}

void ABruteBoss::BuildArmour()
{
	// plates follow his bones: segment plates span bone A -> bone B (Size: depth, width, length fraction), single plates
	// sit on bone A in his facing (Size: depth, width, height; Off in his frame: forward, right, up). Shapes: 0 box,
	// 1 cylinder, 2 sphere. Materials: 0 gunmetal, 1 hazard orange, 2 lit visor.
	auto Seg = [this](const TCHAR* A, const TCHAR* B, int32 Shape, FVector Size, FVector Off = FVector::ZeroVector, int32 Mat = 0)
	{ FPlate P; P.A = A; P.B = B; P.Shape = Shape; P.Size = Size; P.Off = Off; P.Mat = Mat; PlateDef.Add(P); };
	auto One = [this](const TCHAR* A, int32 Shape, FVector Size, FVector Off = FVector::ZeroVector, int32 Mat = 0)
	{ FPlate P; P.A = A; P.Shape = Shape; P.Size = Size; P.Off = Off; P.Mat = Mat; PlateDef.Add(P); };
	Seg(TEXT("DEF-hips"), TEXT("DEF-spine_001"), 0, FVector(78, 100, 1.5f));
	Seg(TEXT("DEF-spine_001"), TEXT("DEF-spine_002"), 0, FVector(84, 108, 1.2f), FVector(4, 0, 0));
	Seg(TEXT("DEF-spine_002"), TEXT("DEF-neck"), 0, FVector(96, 132, 1.12f), FVector(6, 0, 0));
	Seg(TEXT("DEF-spine_002"), TEXT("DEF-neck"), 0, FVector(20, 70, 0.7f), FVector(52, 0, 4), 1);       // chest stripe
	One(TEXT("DEF-spine_003"), 0, FVector(46, 90, 80), FVector(-62, 0, 6));                              // back power pack
	One(TEXT("DEF-spine_003"), 1, FVector(14, 14, 60), FVector(-70, -28, 52), 1);                        // exhaust stacks
	One(TEXT("DEF-spine_003"), 1, FVector(14, 14, 60), FVector(-70, 28, 52), 1);
	One(TEXT("DEF-neck"), 1, FVector(70, 70, 26), FVector(0, 0, 2));                                     // collar
	One(TEXT("DEF-head"), 2, FVector(50, 46, 50), FVector(4, 0, 14));                                    // helmet
	One(TEXT("DEF-head"), 0, FVector(12, 36, 9), FVector(24, 0, 15), 2);                                 // visor slit
	One(TEXT("DEF-head"), 0, FVector(52, 8, 12), FVector(0, 0, 40), 1);                                  // crest ridge
	One(TEXT("DEF-head"), 0, FVector(24, 44, 18), FVector(16, 0, -6));                                   // jaw guard
	for (const TCHAR* Sd : { TEXT("L"), TEXT("R") })
	{
		auto B = [Sd](const TCHAR* N) { return FString::Printf(TEXT("DEF-%s_%s"), N, Sd); };
		const FString UA = B(TEXT("upper_arm")), FA = B(TEXT("forearm")), HA = B(TEXT("hand")), TH = B(TEXT("thigh")), SH = B(TEXT("shin")), FO = B(TEXT("foot")), TO = B(TEXT("toe"));
		One(*UA, 2, FVector(64, 64, 52), FVector(0, 0, 14), 1);                       // shoulder pad
		Seg(*UA, *FA, 1, FVector(36, 36, 0.95f));
		Seg(*FA, *HA, 1, FVector(44, 44, 1.f));                                        // gauntlet
		One(*HA, 2, FVector(34, 34, 34));                                              // fist
		Seg(*TH, *SH, 1, FVector(48, 48, 0.95f));
		One(*SH, 2, FVector(32, 32, 32), FVector(10, 0, 0), 1);                        // knee
		Seg(*SH, *FO, 1, FVector(40, 40, 1.f));
		Seg(*FO, *TO, 0, FVector(30, 32, 1.9f), FVector(4, 0, -4));                    // boot
	}
	ABruteFight* F = Fight.Get();
	if (!F || !F->Cube) return;
	const FLinearColor Cols[3] = { FLinearColor(0.08f, 0.085f, 0.095f), FLinearColor(0.9f, 0.28f, 0.03f), FLinearColor(1.f, 0.75f, 0.15f) };
	const float Metal[3] = { 0.85f, 0.35f, 0.f }, Rough[3] = { 0.32f, 0.42f, 0.3f };
	for (int32 m = 0; m < 3; ++m)
	{
		UMaterialInstanceDynamic* Mi = UMaterialInstanceDynamic::Create(F->ArmourMat ? F->ArmourMat.Get() : F->ShapeMat.Get(), this);
		Mi->SetVectorParameterValue(TEXT("Color"), Cols[m]);
		Mi->SetScalarParameterValue(TEXT("Metallic"), Metal[m]);
		Mi->SetScalarParameterValue(TEXT("Roughness"), Rough[m]);
		Mi->SetScalarParameterValue(TEXT("Glow"), m == 2 ? 8.f : 0.f);
		PlateMats.Add(Mi);
	}
	for (const FPlate& P : PlateDef)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(P.Shape == 0 ? F->Cube : P.Shape == 1 ? F->Cylinder : F->Sphere);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetUsingAbsoluteLocation(true); C->SetUsingAbsoluteRotation(true); C->SetUsingAbsoluteScale(true);
		C->SetupAttachment(GetRootComponent());
		C->SetMaterial(0, PlateMats[P.Mat]);
		C->RegisterComponent();
		Plates.Add(C);
	}
}

void ABruteBoss::UpdateArmour()
{
	USkeletalMeshComponent* M = GetMesh();
	if (!M->GetSkeletalMeshAsset()) return;
	const FQuat Q = GetActorQuat();
	const FVector Fwd = GetActorForwardVector();
	for (int32 i = 0; i < Plates.Num() && i < PlateDef.Num(); ++i)
	{
		const FPlate& P = PlateDef[i];
		const FVector A = M->GetBoneLocation(P.A);
		if (P.B.IsNone())
		{
			Plates[i]->SetWorldTransform(FTransform(Q, A + Q.RotateVector(P.Off), P.Size / 100.f));
			continue;
		}
		const FVector B = M->GetBoneLocation(P.B);
		const float L = FVector::Dist(A, B);
		if (L < 1.f) continue;
		const FQuat R = FRotationMatrix::MakeFromZX((B - A) / L, Fwd).ToQuat();
		Plates[i]->SetWorldTransform(FTransform(R, (A + B) * 0.5f + Q.RotateVector(P.Off), FVector(P.Size.X / 100.f, P.Size.Y / 100.f, L * P.Size.Z / 100.f)));
	}
	if (PlateMats.Num() == 3)
	{   // a brief glow on a hit; the visor flickers while he is dazed and goes dark when he is beaten
		for (int32 m = 0; m < 2; ++m) PlateMats[m]->SetScalarParameterValue(TEXT("Glow"), FlashT * 0.5f);
		const float Glow = State == EBrute::Defeated ? 0.f : State == EBrute::Stunned ? 2.f + 2.f * FMath::Sin(T * 14.f) : 8.f;
		PlateMats[2]->SetScalarParameterValue(TEXT("Glow"), Glow);
	}
}

void ABruteBoss::Anim(const TCHAR* Name, bool bLoop, float Rate, float Blend, bool bRestart)
{
	const FName Key(Name);
	TObjectPtr<UAnimSequence>* Found = Clips.Find(Key);
	if (!Found)
	{
		const FString Path = FString::Printf(TEXT("%s/RA_%s.RA_%s"), GRhinoAnim, Name, Name);
		UAnimSequence* Seq = LoadObject<UAnimSequence>(nullptr, *Path);
		if (!Seq) UE_LOG(LogTemp, Warning, TEXT("SB_FIGHT missing clip %s"), *Path);
		Found = &Clips.Add(Key, Seq);
	}
	if (UBruteAnimInstance* AI = Cast<UBruteAnimInstance>(GetMesh()->GetAnimInstance()))
		AI->Play(Found->Get(), bLoop, Rate, Blend, 0.f, bRestart);
	Cur = Key;
}

float ABruteBoss::Len(const TCHAR* Name) const
{
	const TObjectPtr<UAnimSequence>* Found = Clips.Find(FName(Name));
	return Found && Found->Get() ? Found->Get()->GetPlayLength() : 1.f;
}

// Each Rhino clip's contact frame (Tools/clip_contacts.mjs, the same table as ChoreoRoom/moves.js).
struct FClipContact { const TCHAR* Name; float Contact; };
static const FClipContact GContacts[] = {
	{ TEXT("Punch_Jab"), 0.167f }, { TEXT("Punch_Cross"), 0.233f }, { TEXT("Sword_Attack"), 0.4f },
	{ TEXT("Punch_Enter"), 0.167f }, { TEXT("PickUp_Table"), 0.733f }, { TEXT("Spell_Simple_Shoot"), 0.267f } };

// Wind-up (the telegraph) plays the clip slowly into its coil, then the strike runs at Rate: the contact lands on HitAt,
// the hit can connect for 0.1 s, and everything after is recovery, which Spider-Man can punish.
void ABruteBoss::SetAttack(const TCHAR* Clip, float WindS, float Rate)
{
	Anim(Clip, false, 1.f, 0.05f, true);
	const float L = Len(Clip);
	float Contact = L * 0.45f;
	for (const FClipContact& C : GContacts) if (FCString::Strcmp(C.Name, Clip) == 0) Contact = C.Contact;
	const float Pre = FMath::Max(0.05f, Contact * 0.65f);
	Wind = FMath::Max(0.05f, WindS); StrikeRate = Rate; bWound = false;
	HitAt = Wind + (Contact - Pre) / Rate;
	ActiveEnd = HitAt + 0.1f;
	RecoverFrom = ActiveEnd;
	Dur = HitAt + (L - Contact) / Rate;
	Anim(Clip, false, Pre / Wind, 0.05f, false);   // the coil
}

bool ABruteBoss::IsRecovering() const
{
	return ((State == EBrute::Punch || State == EBrute::Slam) && T > RecoverFrom) || (State == EBrute::Land && bFighting) || State == EBrute::Taunt;
}

bool ABruteBoss::IsAttacking() const
{
	return State == EBrute::Punch || State == EBrute::Slam || State == EBrute::ChargeWind || State == EBrute::Charge || State == EBrute::Hold || State == EBrute::Throw;
}

void ABruteBoss::FaceTowards(const FVector& P, float DegS, float Dt)
{
	const FVector D = P - GetActorLocation();
	if (D.SizeSquared2D() < 1.f) return;
	const float Want = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	SetActorRotation(FRotator(0.f, FMath::FixedTurn(GetActorRotation().Yaw, Want, DegS * Dt), 0.f));
}

void ABruteBoss::Move(const FVector& To, float Speed)
{
	const float Dt = GetWorld()->GetDeltaSeconds();
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxWalkSpeed = Speed * (SlowT > 0.f ? 0.4f : 1.f);
	FVector D = Flat(To - GetActorLocation());
	// blocked by a wall or a corner: barely moving while he means to run, so he steps round it instead of running on the spot
	if (DetourT > 0.f) { DetourT -= Dt; D = DetourDir; }
	else if (M->IsMovingOnGround() && GetVelocity().Size2D() < M->MaxWalkSpeed * 0.15f && D.SizeSquared2D() > 1.f)
	{
		if ((BlockT += Dt) > 0.5f)
		{
			BlockT = 0.f; ++Detours;
			const FVector Side = FVector::CrossProduct(D, FVector::UpVector) * (FMath::RandBool() ? 1.f : -1.f);
			DetourDir = (Side + D * 0.25f).GetSafeNormal();
			DetourT = 0.9f;
		}
	}
	else BlockT = 0.f;
	FaceTowards(GetActorLocation() + D * 100.f, 240.f, Dt);
	AddMovementInput(D, 1.f);
}

void ABruteBoss::Next()
{
	if (bTravelling) Enter(EBrute::Travel);
	else Enter(bFighting ? EBrute::Chase : EBrute::Rampage);
}

void ABruteBoss::DropHeld()
{
	if (!Held) return;
	Held->Throw(GetActorForwardVector() * 200.f + FVector(0, 0, 100.f), 90.f);
	Held->Thrower = 0;
	Held = nullptr;
}

void ABruteBoss::TravelTo(const FVector& P, bool bLeap)
{
	Target = P; bTravelLeap = bLeap; bTravelling = true; StuckT = 0.f;
	DropHeld();
	Enter(bLeap ? EBrute::LeapWind : EBrute::Travel);
}

void ABruteBoss::Ballistic(const FVector& To, float Apex)
{
	const float G = 980.f * GetCharacterMovement()->GravityScale;
	const FVector P = GetActorLocation();
	const float Top = FMath::Max3(P.Z, To.Z, P.Z) + Apex;
	const float Vz = FMath::Sqrt(2.f * G * (Top - P.Z));
	const float Tt = Vz / G + FMath::Sqrt(2.f * FMath::Max(Top - To.Z, 10.f) / G);
	const FVector H = (To - P) / Tt;
	LeapT = Tt;
	LaunchCharacter(FVector(H.X, H.Y, Vz), true, true);
}

void ABruteBoss::Enter(EBrute S)
{
	ABruteFight* F = Fight.Get();
	if (bFighting && ((S == EBrute::Punch && !bChain) || S == EBrute::Slam || S == EBrute::ChargeWind || S == EBrute::Fetch || (S == EBrute::LeapWind && bQuake))) ++String;
	if (S == EBrute::Stunned || S == EBrute::Stagger) String = 0;
	if (S != EBrute::Punch) bChain = false;
	if (S != EBrute::LeapWind && S != EBrute::Leap && S != EBrute::Land) bQuake = false;
	State = S; T = 0.f; bStruck = false; ThinkT = 0.f; RecoverFrom = 99.f; bWound = true;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxAcceleration = 2600.f;
	M->MaxWalkSpeed = 500.f;
	switch (S)
	{
	case EBrute::Idle: Anim(TEXT("Idle_Loop"), true, 1.f, 0.3f); break;
	case EBrute::Drop: Anim(TEXT("Jump_Loop"), true, 1.f, 0.1f); break;
	case EBrute::Rampage: RampageT = 0.5f; break;
	case EBrute::Chase: break;
	case EBrute::Punch:
	{
		bJab = !bJab;
		const TCHAR* N = bJab ? TEXT("Punch_Jab") : TEXT("Punch_Cross");
		SetAttack(N, (bChain ? 0.28f : 0.5f) * FMath::Sqrt(Rage), FMath::Clamp(1.f / FMath::Sqrt(Rage), 0.85f, 1.25f));
		if (F) F->Warn(HitAt);
		if (bFighting) ++NPunch;
		break;
	}
	case EBrute::Slam:
	{
		SetAttack(TEXT("Sword_Attack"), 0.5f * FMath::Sqrt(Rage), FMath::Clamp(1.f / FMath::Sqrt(Rage), 0.85f, 1.25f));
		if (F) F->Warn(HitAt);
		if (bFighting) ++NSlam;
		break;
	}
	case EBrute::ChargeWind:
		Anim(TEXT("Crouch_Idle_Loop"), true, 1.f, 0.2f);
		if (bFighting) ++NCharge;
		Dur = 0.55f + 0.5f * Rage + WindExtra; WindExtra = 0.f;
		if (F) F->Warn(Dur + 0.25f);
		break;
	case EBrute::Charge:
		Anim(TEXT("Sprint_Loop"), true, 1.35f, 0.1f);
		LastPos = GetActorLocation();
		break;
	case EBrute::Skid: Anim(TEXT("Idle_Loop"), true, 1.f, 0.35f); CdCharge = bFighting ? 4.f : 8.f; break;
	case EBrute::Stunned:
		DropHeld();
		Anim(TEXT("Fixing_Kneeling"), false, 1.5f, 0.15f, true);
		Dur = (1.9f + StunBonus) * (1.f - StunResist); StunBonus = 0.f;   // each daze is shorter than the last (resistance fades over 40 s)
		StunResist = FMath::Min(0.75f, StunResist + 0.35f);
		CdCharge = bFighting ? 5.f * Rage : 9.f;
		break;
	case EBrute::Fetch: Anim(TEXT("Sprint_Loop"), true, 1.f, 0.2f); break;
	case EBrute::Lift: Anim(TEXT("PickUp_Table"), false, 0.9f, 0.12f, true); LiftFrom = Held ? Held->Centre() : GetActorLocation(); break;
	case EBrute::Hold: Anim(TEXT("Push_Loop"), true, 1.f, 0.2f); Dur = 0.35f + 0.4f * Rage; break;
	case EBrute::Throw: Anim(TEXT("Punch_Cross"), false, 1.f, 0.1f, true); break;
	case EBrute::Stagger:
		DropHeld();
		Anim(bHitHigh ? TEXT("Hit_Head") : TEXT("Hit_Chest"), false, 0.7f, 0.04f, true);
		Dur = 0.75f;
		break;
	case EBrute::Roar: Anim(TEXT("Punch_Enter"), false, 0.6f, 0.2f, true); Dur = 1.5f; break;
	case EBrute::Travel: Anim(TEXT("Sprint_Loop"), true, 1.1f, 0.25f); LastPos = GetActorLocation(); break;
	case EBrute::LeapWind: Anim(TEXT("Jump_Start"), false, bQuake ? 1.f : 1.3f, 0.1f, true); Dur = bQuake ? 0.6f : 0.45f; if (bQuake && F) F->Warn(1.35f); break;
	case EBrute::Leap: Anim(TEXT("Jump_Loop"), true, 1.f, 0.15f); break;
	case EBrute::Land: Anim(TEXT("Jump_Land"), false, 1.2f, 0.05f, true); Dur = 0.8f; break;
	case EBrute::Taunt: Anim(TEXT("Idle_Loop"), true, 1.f, 0.3f); Dur = 0.8f + FMath::FRand() * 0.4f; if (bFighting) ++NTaunt; break;
	case EBrute::Defeated:
		DropHeld();
		Anim(TEXT("Death01"), false, 0.7f, 0.15f, true);
		M->MaxWalkSpeed = 0.f;
		break;
	}
}

void ABruteBoss::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	ABruteFight* F = Fight.Get();
	if (State == EBrute::Drop)
	{
		if (F) F->OnLanded(true);
	}
	else if (State == EBrute::Leap)
	{
		Enter(EBrute::Land);
		if (F && bQuake)
		{   // phase 2: the leap quake, 15 m
			const FVector G = GetActorLocation() - FVector(0, 0, GHalfH);
			F->Shockwave(G, 1500.f, 30.f, true); F->Shake(G, 1.6f, 9000.f); F->Debris(G, 30, 900.f); F->Hitstop(8);
		}
		else if (F) F->Shockwave(GetActorLocation() - FVector(0, 0, GHalfH), 1100.f, 18.f, bFighting);
		bQuake = false;
	}
}

void ABruteBoss::TakeHit(float Damage, const FVector& Dir, bool bHeavy, bool bStun)
{
	if (State == EBrute::Defeated || State == EBrute::Drop) return;
	const float K = (IsVulnerable() ? 1.6f : IsRecovering() && State != EBrute::Taunt ? 1.2f : bHeavy ? 1.f : 0.6f) * ArmourK;
	const float D = Damage * K;
	HP = FMath::Max(MinHP, HP - D);
	++Hits; FlashT = 1.f;
	if (ABruteFight* F = Fight.Get()) F->OnBossDamaged(D);
	if (bTravelling) return;   // on his way: shrugs it off
	const bool bThrowSequence = State == EBrute::Fetch || State == EBrute::Lift || State == EBrute::Hold || State == EBrute::Throw;
	if (bStun && !bThrowSequence && State != EBrute::Stunned && State != EBrute::Leap && StunImmuneT <= 0.f) { Enter(EBrute::Stunned); return; }
	Poise += D;
	if (Poise > 70.f && !bThrowSequence && !IsVulnerable() && State != EBrute::Charge && State != EBrute::Leap && State != EBrute::LeapWind && State != EBrute::Roar)
	{
		Poise = 0.f;
		Enter(EBrute::Stagger);
	}
}

void ABruteBoss::Think()
{
	ABruteFight* F = Fight.Get();
	ASpiderCharacter* S = F ? F->Spidey() : nullptr;
	if (!S) return;
	const FVector P = GetActorLocation(), Sp = S->GetActorLocation();
	const float D = FVector::Dist2D(P, Sp);
	const bool bHigh = Sp.Z - P.Z > 450.f;
	++ThinkN;
	FVector Car;
	const bool bDue = SinceThrow >= 8.f;
	if (bDue && CdThrow <= 0.f && F->CarNear(P, 3500.f, Car))
	{
		CarSpot = Car; ++NThrow; bForceThrow = false; SinceThrow = 0.f;
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT beat E throw: scheduled, Spider-Man %.0f m"), D / 100.f);
		Enter(EBrute::Fetch); return;
	}
	// after a string of 3-4 attacks he takes a breath: the rest beat, and an opening
	if (String >= StringMax && D < 1600.f && !bHigh) { String = 0; StringMax = 3 + (FMath::RandBool() ? 1 : 0); Enter(EBrute::Taunt); return; }
	auto Can = [this](float Cost) { if (Budget < Cost) return false; Budget -= Cost; return true; };
	if (Phase() > 1 && CdLeap <= 0.f && D > 700.f && D < 2200.f && !bHigh && Can(1.2f)) { bQuake = true; CdLeap = 9.f; ++NLeap; Enter(EBrute::LeapWind); return; }
	if (D < 400.f && !bHigh && CdPunch <= 0.f && Can(0.6f)) { Enter(EBrute::Punch); return; }
	if (D < 800.f && CdSlam <= 0.f && (bHigh ? D < 500.f : FMath::FRand() < 0.45f) && Can(0.8f)) { Enter(EBrute::Slam); return; }
	auto Ahead = [&](const FVector& C) { return FVector::DotProduct(Flat(C - P), Flat(Sp - P)) > 0.f; };   // never turn his back on Spider-Man for a car
	const bool bAir = bHigh || !S->GetSpiderMovement()->IsMovingOnGround();
	CloseT = D < 1000.f ? CloseT + 0.25f : 0.f;
	if (CloseT > 20.f && CdSlam <= 0.f && !bHigh && Can(0.8f)) { CloseT = 0.f; bForceThrow = true; Enter(EBrute::Slam); return; }   // too close for too long: shove him off, then a car
	if ((bAir || D > 1200.f || bForceThrow) && CdThrow <= 0.f && F->CarNear(P, 2000.f, Car) && (Ahead(Car) || bForceThrow) && Can(0.5f))
	{
		CarSpot = Car; ++NThrow; bForceThrow = false; SinceThrow = 0.f;
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT beat E throw: Spider-Man %s, %.0f m"), bAir ? TEXT("in the air") : D > 1200.f ? TEXT("far off") : TEXT("due"), D / 100.f);
		Enter(EBrute::Fetch); return;
	}
	if (D < 1100.f && Budget < 0.6f && FMath::FRand() < 0.25f) { Enter(EBrute::Taunt); return; }
	if (D > 900.f && D < 4500.f && !bHigh && CdCharge <= 0.f && Budget >= 1.f && F->CanSee(Sp))
	{
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(BruteLane), false, this);
		Q.AddIgnoredActor(S);
		if (!GetWorld()->LineTraceSingleByChannel(H, P, Sp, ECC_Visibility, Q)) { Budget -= 1.f; Enter(EBrute::ChargeWind); return; }
	}
	++ThinkIdle;
}

void ABruteBoss::Trample(float Reach)
{
	ABruteFight* F = Fight.Get();
	if (!F || (TrampleT -= GetWorld()->GetDeltaSeconds()) > 0.f) return;
	TrampleT = 0.1f;
	const FVector Fwd = GetActorForwardVector();
	const FVector Front = GetActorLocation() + Fwd * Reach * 0.7f - FVector(0, 0, GHalfH - 60.f);
	F->Smash(Front, Reach, Fwd * 900.f, 4);
	FVector Car;
	if (CarT <= 0.f && F->CarNear(Front, Reach + 120.f, Car))
	{
		const FVector Side = FVector::CrossProduct(Fwd, FVector::UpVector) * (FMath::RandBool() ? 1.f : -1.f);
		if (F->FlingCar(GetActorLocation() + Fwd * 120.f, 230.f, Fwd * 900.f + Side * 250.f + FVector(0, 0, 300.f), 1)) CarT = 0.35f;   // only a car he runs into: shoved along, not launched
	}
}

void ABruteBoss::StepCharge(float Dt)
{
	ABruteFight* F = Fight.Get();
	ASpiderCharacter* S = F ? F->Spidey() : nullptr;
	const FVector P = GetActorLocation();
	if (F)
	{
		FVector Road;
		if (F->RoadAhead(P, ChargeDir, 1400.f, Road))
		{
			const FVector Want = Flat(Road - P).GetSafeNormal();
			const float A = FMath::Clamp(FMath::Acos(FVector::DotProduct(ChargeDir, Want)), 0.f, FMath::DegreesToRadians(24.f) * Dt);
			const FVector Ax = FVector::CrossProduct(ChargeDir, Want).GetSafeNormal();
			if (!Ax.IsNearlyZero()) ChargeDir = FQuat(Ax, A).RotateVector(ChargeDir).GetSafeNormal2D();
		}
	}
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxWalkSpeed = 2000.f * (SlowT > 0.f ? 0.5f : 1.f);
	M->MaxAcceleration = 9000.f;
	AddMovementInput(ChargeDir, 1.f);
	SetActorRotation(ChargeDir.Rotation());
	Trample(260.f);
	if (S && !bStruck)
	{
		const FVector Sp = S->GetActorLocation();
		if (FVector::Dist2D(Sp, P) < 240.f && FMath::Abs(Sp.Z - P.Z) < 260.f)
		{
			bStruck = true;
			F->HitPlayer(22.f, ChargeDir * 1900.f + FVector(0, 0, 750.f), TEXT("charge"));
		}
	}
	// round 1: straight through the concrete divider, and he is stuck there, dazed
	if (F && F->ChargeHitsDivider(P + ChargeDir * 120.f)) { StunBonus = 1.8f; Enter(EBrute::Stunned); return; }
	// a wall ahead: crash into it and he is left dazed
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(BruteWall), false, this);
	if (S) Q.AddIgnoredActor(S);
	const bool bWall = GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 40.f), P + FVector(0, 0, 40.f) + ChargeDir * 220.f, ECC_Visibility, Q) && H.ImpactNormal.Z < 0.5f;
	const bool bBlocked = T > 0.45f && GetVelocity().Size2D() < 350.f && (!S || FVector::Dist2D(S->GetActorLocation(), P) > 450.f);
	if (bWall || bBlocked)
	{
		const FVector At = bWall ? H.ImpactPoint : P + ChargeDir * 120.f;
		if (F)
		{
			F->Shake(At, 1.2f, 7000.f);
			F->Debris(At, 18, 750.f);
			F->Smash(At, 500.f, -ChargeDir * 400.f, 3);
		}
		Enter(EBrute::Stunned);
		return;
	}
	if (T > 2.6f || FVector::Dist2D(P, LastPos) > 4800.f) Enter(EBrute::Skid);
}

void ABruteBoss::Tick(float Dt)
{
	Super::Tick(Dt);
	ABruteFight* F = Fight.Get();
	if (!F) { UpdateArmour(); return; }
	T += Dt;
	FlashT = FMath::Max(0.f, FlashT - Dt * 5.f);
	SlowT -= Dt; CarT -= Dt; StunImmuneT -= Dt;
	Poise = FMath::Max(0.f, Poise - 25.f * Dt);
	const float Cd = Dt / FMath::Max(Rage, 0.3f);
	CdPunch -= Cd; CdSlam -= Cd; CdCharge -= Cd; CdThrow -= Cd; CdLeap -= Cd;
	Budget = FMath::Min(1.6f, Budget + Dt * (Phase() > 1 ? 0.6f : 0.4f));
	StunResist = FMath::Max(0.f, StunResist - Dt / 40.f);
	if (!bWound && T >= Wind) { bWound = true; Anim(*Cur.ToString(), false, StrikeRate, 0.05f, false); }
	if (bFighting) { FightT += Dt; SinceThrow += Dt; StateSec[(int32)State] += Dt; if (GetCharacterMovement()->IsFalling() && State != EBrute::Leap && State != EBrute::LeapWind && State != EBrute::Drop) AirT += Dt; if (State == EBrute::Stunned || State == EBrute::Stagger || State == EBrute::Roar) HelplessT += Dt; }
	ASpiderCharacter* S = F->Spidey();
	const FVector P = GetActorLocation();
	const FVector Sp = S ? S->GetActorLocation() : P;
	const float D = FVector::Dist2D(P, Sp);
	const FVector Fwd = GetActorForwardVector();
	UCharacterMovementComponent* M = GetCharacterMovement();

	switch (State)
	{
	case EBrute::Idle:
		if (bFighting) Enter(EBrute::Chase);
		break;
	case EBrute::Drop:
		if (T > 6.f && !M->IsFalling()) F->OnLanded(true);
		break;
	case EBrute::Rampage:
	{   // tearing up the street before Spider-Man shows up
		if (bFighting) { Enter(EBrute::Chase); break; }
		RampageT -= Dt;
		FVector Car;
		if (RampageT <= 0.f)
		{
			if (CdThrow <= 0.f && F->CarNear(P, 2500.f, Car))
			{
				CarSpot = Car;
				ThrowAt = P + Flat(Car - P).GetSafeNormal() * FMath::FRandRange(1800.f, 3000.f) + RandFlat() * 600.f;
				UE_LOG(LogTemp, Display, TEXT("SB_FIGHT rampage throw at t=%.0f"), F->RealClock);
				++NThrow;
				Enter(EBrute::Fetch);
				break;
			}
			// down the road, turning back when he gets too far from where the fight is
			const FVector Want = FVector::Dist2D(P, Home) > 5000.f ? Flat(Home - P) : Fwd;
			FVector R;
			if (!F->RoadAhead(P, Want, 1400.f, R)) R = Home + RandFlat() * 1200.f;
			RampageAim = R; RampageAim.Z = P.Z;
			RampageT = 0.6f;
		}
		Anim(TEXT("Sprint_Loop"), true, 0.9f, 0.3f); Move(RampageAim, 650.f); Trample(220.f);
		break;
	}
	case EBrute::Chase:
	{
		if (!bFighting) { Next(); break; }
		if (D > 380.f)
		{
			Anim(TEXT("Sprint_Loop"), true, 1.05f, 0.2f);
			FVector Goal = Sp, R;
			if (F->RoadAhead(P, Sp - P, FMath::Clamp(D * 0.65f, 300.f, 900.f), R) && FVector::Dist2D(R, Sp) < D + 250.f) Goal = R;
			Move(Goal, 900.f / FMath::Sqrt(Rage));
			Trample(220.f);
		}
		else { Anim(TEXT("Idle_Loop"), true, 1.f, 0.25f); FaceTowards(Sp, 220.f, Dt); }
		DistSec[Sp.Z - P.Z > 450.f ? 3 : D < 430.f ? 0 : D < 1000.f ? 1 : 2] += Dt;
		if ((ThinkT -= Dt) <= 0.f) { ThinkT = 0.25f; Think(); }
		break;
	}
	case EBrute::Punch:
		if (T < HitAt) FaceTowards(Sp, 220.f, Dt);
		if (!bStruck && T >= HitAt && T <= ActiveEnd)
		{
			const FVector Sh = P + Fwd * 90.f + FVector(0, 0, 210.f - GHalfH), To = Sp - P;
			if (S && FVector::Dist(Sp, Sh) < 470.f && FMath::Abs(To.Z) < 260.f && FVector::DotProduct(Flat(To), Fwd) > 0.3f)
			{ bStruck = true; F->HitPlayer(12.f, Fwd * 950.f + FVector(0, 0, 380.f), TEXT("punch")); }
			if (T + Dt > ActiveEnd || bStruck) { bStruck = true; F->Smash(P + Fwd * 250.f, 200.f, Fwd * 900.f, 2); }
		}
		if (T >= Dur)
		{
			if (bFighting && !bChain && D < 450.f && Budget >= 0.6f && FMath::FRand() < 0.6f) { Budget -= 0.6f; bChain = true; Enter(EBrute::Punch); break; }
			bChain = false; CdPunch = bFighting ? 0.8f : 1.3f; Next();
		}
		break;
	case EBrute::Slam:
		if (T < HitAt * 0.8f) FaceTowards(bFighting ? Sp : RampageAim, 200.f, Dt);
		if (!bStruck && T >= HitAt)
		{
			bStruck = true;
			F->Shockwave(P + Fwd * 200.f - FVector(0, 0, GHalfH), 950.f, 16.f, bFighting);
		}
		if (T >= Dur) { CdSlam = bFighting ? 4.5f : 4.f; Next(); }
		break;
	case EBrute::ChargeWind:
		FaceTowards(Sp, 300.f, Dt);
		if (T >= Dur)
		{
			ChargeDir = Flat(Sp - P);
			FVector Road;
			if (F->RoadAhead(P, ChargeDir, 1400.f, Road)) ChargeDir = Flat(Road - P).GetSafeNormal();
			if (ChargeDir.IsNearlyZero()) ChargeDir = Fwd;
			Enter(EBrute::Charge);
		}
		break;
	case EBrute::Charge: StepCharge(Dt); break;
	case EBrute::Skid: if (T > 0.6f) Next(); break;
	case EBrute::Stunned: if (T >= Dur) { StunImmuneT = 2.5f; Enter(EBrute::Roar); } break;
	case EBrute::Fetch:
		Move(CarSpot, 850.f);
		Trample(200.f);
		if (FVector::Dist2D(P, CarSpot) < 420.f || T > 4.f)
		{
			Held = F->TakeCar(CarSpot, T > 4.f ? 1500.f : 800.f);
			if (!Held) UE_LOG(LogTemp, Display, TEXT("SB_FIGHT throw failed: no car within reach"));
			if (Held) Enter(EBrute::Lift);
			else { CdThrow = 3.f; Next(); }
		}
		break;
	case EBrute::Lift: if (T >= 0.9f) Enter(EBrute::Hold); break;
	case EBrute::Hold:
		FaceTowards(bFighting ? Sp : ThrowAt, 260.f, Dt);
		if (T >= Dur)
		{
			if (bFighting) F->Warn(0.35f + FMath::Clamp(D / 2400.f, 0.55f, 1.5f));
			Enter(EBrute::Throw);
		}
		break;
	case EBrute::Throw:
		if (Held && T >= 0.35f)
		{
			const FVector From = Held->Centre();
			FVector To = bFighting && S ? Sp : ThrowAt;
			const float Tf = FMath::Clamp(FVector::Dist(From, To) / 2400.f, 0.55f, 1.5f);
			if (bFighting && S) To += S->GetVelocity() * Tf * 0.6f;
			FVector V = (To - From) / Tf;
			V.Z += 0.5f * GPropG * Tf;
			Held->Throw(V, 220.f);
			Held->Thrower = 1;
			++F->CarsThrown;
			Held = nullptr;
			F->Shake(P, 0.3f);
		}
		if (T >= 0.8f) { CdThrow = bFighting ? 4.5f : 2.5f; Next(); }
		break;
	case EBrute::Stagger: if (T >= Dur) Next(); break;
	case EBrute::Roar:
		if (!bStruck && T > 0.45f) { bStruck = true; F->Shake(P, 0.6f, 6000.f); }
		if (bFighting || bTravelling) FaceTowards(Sp, 180.f, Dt);
		if (T >= Dur) Next();
		break;
	case EBrute::Travel:
	{
		Move(Target, 1250.f);
		Trample(240.f);
		if ((ThinkT -= Dt) <= 0.f)
		{   // not getting anywhere (a building in the way): leap
			ThinkT = 1.f;
			StuckT = FVector::Dist2D(P, LastPos) < 250.f ? StuckT + 1.f : 0.f;
			LastPos = P;
			if (StuckT >= 2.f) { StuckT = 0.f; Enter(EBrute::LeapWind); break; }
		}
		if (FVector::Dist2D(P, Target) < 450.f)
		{
			bTravelling = false;
			F->OnArrived();
		}
		break;
	}
	case EBrute::LeapWind:
		if (bQuake && S) { Target = P + Flat(Sp - P).GetClampedToMaxSize(1500.f); Target.Z = P.Z - GHalfH; }
		FaceTowards(Target, 400.f, Dt);
		if (T >= Dur) { Ballistic(Target + FVector(0, 0, GHalfH + 20.f), bQuake ? 420.f + FMath::Max(0.f, Target.Z - P.Z) : FMath::Max(1400.f, Target.Z - P.Z + 1400.f)); Enter(EBrute::Leap); }
		break;
	case EBrute::Leap:
		if (T > LeapT + 1.5f)
		{   // something in the way: arrive anyway
			SetActorLocation(Target + FVector(0, 0, GHalfH + 40.f), false, nullptr, ETeleportType::TeleportPhysics);   // on the ground, not dropped from 3 m
			M->Velocity = FVector::ZeroVector;
			LeapT = 99.f;
		}
		break;
	case EBrute::Land:
		if (T >= Dur)
		{
			if (bTravelling && FVector::Dist2D(P, Target) < 1500.f) { bTravelling = false; F->OnArrived(); }
			else Next();
		}
		break;
	case EBrute::Taunt: FaceTowards(Sp, 120.f, Dt); if (bFighting && T >= Dur) Next(); break;
	case EBrute::Defeated: break;
	}

	// safety net: off the ground outside a jump for 2.5 s (perched on something, or snagged) -> back on the street
	if (F && State != EBrute::Leap && State != EBrute::LeapWind && State != EBrute::Land && State != EBrute::Drop && State != EBrute::Defeated)
	{
		const float Street = F->GroundZ(P);
		const bool bOff = M->IsFalling() || P.Z - GHalfH - Street > 120.f;
		FallT = bOff ? FallT + Dt : 0.f;
		if (FallT > 2.5f)
		{
			FallT = 0.f; ++Grounded;
			SetActorLocation(FVector(P.X, P.Y, Street + GHalfH + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
			M->Velocity = FVector::ZeroVector; M->SetMovementMode(MOVE_Walking);
			UE_LOG(LogTemp, Display, TEXT("SB_FIGHT grounded: Rhino put back on the street from %.0f cm up (state %s)"), P.Z - GHalfH - Street, *StaticEnum<EBrute>()->GetNameStringByValue((int64)State));
		}
	}
	if (Held && Held->bHeld)
	{   // carried overhead, across his shoulders
		const FVector Over = GetActorLocation() + Fwd * 40.f + FVector(0, 0, GHalfH + 110.f + Held->Extent.Z);
		const float A = State == EBrute::Lift ? FMath::SmoothStep(0.f, 1.f, T / 0.9f) : 1.f;
		const FVector C = FMath::Lerp(LiftFrom, Over, A);
		Held->SetCentre(C, FRotator(State == EBrute::Throw ? -15.f : 0.f, GetActorRotation().Yaw + 90.f, 0.f).Quaternion());
	}
	UpdateArmour();
}

// ================================================================== the director
TWeakObjectPtr<ABruteFight> ABruteFight::Instance;

ABruteFight::ABruteFight()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	WebBeam = CreateDefaultSubobject<USplineMeshComponent>(TEXT("WebBeam"));
	WebBeam->SetMobility(EComponentMobility::Movable); WebBeam->SetForwardAxis(ESplineMeshAxis::Z);
	WebBeam->SetupAttachment(Root);
	WebBeam->SetUsingAbsoluteLocation(true); WebBeam->SetUsingAbsoluteRotation(true); WebBeam->SetUsingAbsoluteScale(true);
	WebBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WebBeam->SetCastShadow(false);
	WebBeam->SetVisibility(false);
	TetherBeam = CreateDefaultSubobject<USplineMeshComponent>(TEXT("TetherBeam"));
	TetherBeam->SetMobility(EComponentMobility::Movable); TetherBeam->SetForwardAxis(ESplineMeshAxis::Z);
	TetherBeam->SetupAttachment(Root);
	TetherBeam->SetUsingAbsoluteLocation(true); TetherBeam->SetUsingAbsoluteRotation(true); TetherBeam->SetUsingAbsoluteScale(true);
	TetherBeam->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TetherBeam->SetCastShadow(false);
	TetherBeam->SetVisibility(false);
}

void ABruteFight::BeginPlay()
{
	Super::BeginPlay();
	Instance = this;
	for (TActorIterator<ACityLife> It(GetWorld()); It; ++It) { Life = *It; break; }
	for (TActorIterator<AStreetProps> It(GetWorld()); It; ++It) { Props = *It; break; }
	Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	ShapeMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	ArmourMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Boss/M_BossArmour.M_BossArmour"));
	if (ShapeMat)
	{
		DebrisMat = UMaterialInstanceDynamic::Create(ShapeMat, this);
		DebrisMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.11f, 0.105f, 0.1f));   // asphalt-dark, not white in the sun
		WebMat = UMaterialInstanceDynamic::Create(ShapeMat, this);
		WebMat->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.92f, 0.93f, 0.95f));
	}
	if (Cylinder)
	{   // the same fibre material as the swing web (Tools/make_web_material.py)
		UMaterialInterface* Fibre = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FX/M_Web.M_Web"));
		UMaterialInterface* M = Fibre ? Fibre : WebMat.Get();
		WebBeam->SetStaticMesh(Cylinder); WebBeam->SetMaterial(0, M); TetherBeam->SetStaticMesh(Cylinder); TetherBeam->SetMaterial(0, M);
	}
	const TCHAR* Cmd = FCommandLine::Get();
	FParse::Value(Cmd, TEXT("BossDelay="), Delay);
	if (FParse::Param(Cmd, TEXT("BossNow"))) Delay = 1.5f;
	bTest = FParse::Param(Cmd, TEXT("BossTest"));
	bShowcase = FParse::Param(Cmd, TEXT("RhinoShowcase"));
	if (bTest) Delay = 1.f;
	if (bShowcase) Delay = 0.25f;
	if (FParse::Param(Cmd, TEXT("AutoShots"))) { ShotEvery = 3.f; FParse::Value(Cmd, TEXT("AutoShotEvery="), ShotEvery); }
	FParse::Value(Cmd, TEXT("AutoQuit="), QuitAfter);
	UE_LOG(LogTemp, Display, TEXT("SB_FIGHT ready: Rhino arrives in %.0fs (B to summon)%s"), Delay, bTest ? TEXT(" [test pilot]") : TEXT(""));
}

void ABruteFight::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UWorld* W = GetWorld()) UGameplayStatics::SetGlobalTimeDilation(W, 1.f);
	if (Instance.Get() == this) Instance.Reset();
	Super::EndPlay(Reason);
}

ASpiderCharacter* ABruteFight::Spidey() const
{
	return Cast<ASpiderCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0));
}

float ABruteFight::GroundZ(const FVector& P) const
{
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FightGround), false);
	if (Boss) Q.AddIgnoredActor(Boss);
	if (GetWorld()->LineTraceSingleByChannel(H, P + FVector(0, 0, 1500.f), P - FVector(0, 0, 6000.f), ECC_Visibility, Q)) return H.ImpactPoint.Z;
	return P.Z;
}

bool ABruteFight::CanSee(const FVector& P) const
{
	const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(GetWorld(), 0);
	if (!Cam) return false;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FightSee), false);
	if (Boss) Q.AddIgnoredActor(Boss);
	if (ASpiderCharacter* S = Spidey()) Q.AddIgnoredActor(S);
	return !GetWorld()->LineTraceSingleByChannel(H, Cam->GetCameraLocation(), P, ECC_Visibility, Q);
}

bool ABruteFight::StreetNear(const FVector& Near, float MinD, float MaxD, bool bBig, FVector& Out) const
{
	FVector Dir;
	if (Life && Life->StreetPoint(Near, MinD, MaxD, bBig, Out, Dir)) { Out.Z = GroundZ(Out); return true; }
	for (int32 Try = 0; Try < 40; ++Try)
	{   // no road network: open ground (sky above) at that range
		FVector P = Near + RandFlat() * FMath::FRandRange(MinD, MaxD);
		FHitResult H;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(FightOpen), false);
		if (!GetWorld()->LineTraceSingleByChannel(H, FVector(P.X, P.Y, Near.Z + 20000.f), FVector(P.X, P.Y, Near.Z - 3000.f), ECC_Visibility, Q)) continue;
		if (FMath::Abs(H.ImpactPoint.Z - Near.Z) > 600.f || H.ImpactNormal.Z < 0.9f) continue;
		Out = H.ImpactPoint;
		return true;
	}
	return false;
}

bool ABruteFight::FindRoof(const FVector& Near, FVector& Out) const
{
	const float G = GroundZ(Near);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(FightRoof), false);
	for (int32 Try = 0; Try < 60; ++Try)
	{
		const FVector P = Near + RandFlat() * FMath::FRandRange(0.f, 4500.f);
		FHitResult H;
		if (!GetWorld()->LineTraceSingleByChannel(H, FVector(P.X, P.Y, G + 12000.f), FVector(P.X, P.Y, G - 500.f), ECC_Visibility, Q)) continue;
		if (H.ImpactPoint.Z - G < 1800.f || H.ImpactPoint.Z - G > 11500.f || H.ImpactNormal.Z < 0.95f) continue;
		bool bFlat = true;
		for (int32 k = 0; k < 4 && bFlat; ++k)
		{   // room to fight: flat for 6 m around
			const FVector O = FVector(k < 2 ? (k == 0 ? 600.f : -600.f) : 0.f, k >= 2 ? (k == 2 ? 600.f : -600.f) : 0.f, 0.f);
			FHitResult H2;
			bFlat = GetWorld()->LineTraceSingleByChannel(H2, H.ImpactPoint + O + FVector(0, 0, 600.f), H.ImpactPoint + O - FVector(0, 0, 300.f), ECC_Visibility, Q)
				&& FMath::Abs(H2.ImpactPoint.Z - H.ImpactPoint.Z) < 120.f && H2.ImpactNormal.Z > 0.9f;
		}
		if (!bFlat) continue;
		Out = H.ImpactPoint;
		return true;
	}
	return false;
}

void ABruteFight::PickArenas(const FVector& From)
{
	Arenas.Reset(); ArenaName.Reset(); ArenaRoof.Reset();
	auto Add = [this](const FVector& P, const TCHAR* Name, bool bRoof) { Arenas.Add(P); ArenaName.Add(Name); ArenaRoof.Add(bRoof); };
	auto Spread = [&](const FVector& Near, float MinD, float MaxD, bool bBig, FVector& Out)
	{   // of a dozen street spots in range, the one furthest from where the fight has already been
		float Best = -1.f;
		for (int32 k = 0; k < 12; ++k)
		{
			FVector C;
			if (!StreetNear(Near, MinD, MaxD, bBig, C)) continue;
			float Sc = FVector::Dist2D(C, From);
			for (const FVector& A : Arenas) Sc = FMath::Min(Sc, FVector::Dist2D(C, A));
			if (Sc > Best) { Best = Sc; Out = C; }
		}
		return Best >= 0.f;
	};
	FVector A0, A1, A2, A3, A4;
	// Round one starts on a major street lane so Rhino has traffic and a clear charge lane.
	if (!StreetNear(From, bTest ? 2200.f : 9000.f, bTest ? 3800.f : 16000.f, true, A0)) A0 = From + FVector(bTest ? 3000.f : 9000.f, 0, 0);
	Add(A0, TEXT("Midtown boulevard impact"), false);
	if (!Spread(A0, 7000.f, 13000.f, true, A1)) A1 = A0 + RandFlat() * 8000.f;
	Add(A1, TEXT("Crosstown avenue"), false);
	FVector Near2;
	if (!Spread(A1, 4000.f, 9000.f, false, Near2)) Near2 = A1;
	const bool bRoof = FindRoof(Near2, A2);
	if (!bRoof) A2 = Near2;
	Add(A2, bRoof ? TEXT("Rooftop run") : TEXT("Skyline backstreets"), bRoof);
	if (!Spread(A2, 4500.f, 8500.f, false, A3)) A3 = A2 + RandFlat() * 6500.f;
	Add(A3, TEXT("The rescue corridor"), false);
	if (!Spread(A3, 5000.f, 9000.f, false, A4)) A4 = A3 + RandFlat() * 7000.f;
	Add(A4, TEXT("Final city block"), false);
	for (int32 i = 0; i < Arenas.Num(); ++i)
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT arena %d %s at %s (%.0f m from start)"), i, *ArenaName[i], *Arenas[i].ToCompactString(), FVector::Dist2D(Arenas[i], From) / 100.f);
}

void ABruteFight::Begin()
{
	ASpiderCharacter* S = Spidey();
	if (!S || !Cube) return;
	Cleanup();
	PickArenas(S->GetActorLocation());
	Round = 0; PlayerHP = 100.f;
	if (bShowcase)
	{
		const APlayerController* PC = Cast<APlayerController>(S->GetController());
		const FRotator View = PC ? PC->GetControlRotation() : S->GetActorRotation();
		const FVector Ahead = Flat(View.Vector());
		Arenas[0] = S->GetActorLocation() + Ahead * 800.f;
		Arenas[0].Z = GroundZ(Arenas[0]) + GHalfH;
	}
	FActorSpawnParameters Sp;
	Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FVector At = Arenas[0];   // story: he is already on the street when it starts, never dropped from the sky
	At.Z = GroundZ(At) + GHalfH;
	const FRotator Face(0.f, (S->GetActorLocation() - At).Rotation().Yaw, 0.f);
	Boss = GetWorld()->SpawnActor<ABruteBoss>(ABruteBoss::StaticClass(), At, Face, Sp);
	if (!Boss) return;
	Boss->Setup(this);
	Boss->Home = Arenas[0];
	Boss->MinHP = Boss->MaxHP * 0.7f;
	if (bShowcase)
	{
		Boss->Enter(EBrute::Taunt);
		Boss->bFighting = false;
		if (APlayerController* PC = Cast<APlayerController>(S->GetController()))
		{
			FRotator Focus = (Boss->GetActorLocation() - S->GetActorLocation()).Rotation();
			Focus.Pitch = -5.f;
			PC->SetControlRotation(Focus);
		}
		State = EFightState::Fight;
		T = 0.f;
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT Rhino showcase: stationary model 8m in controller view"));
		return;
	}
	Boss->bFighting = false;
	Boss->Enter(EBrute::Rampage);
	Go(EFightState::Rampage);
}

void ABruteFight::Cleanup()
{
	for (AFlungProp* P : Flying) if (IsValid(P)) P->Destroy();
	Flying.Reset();
	for (UStaticMeshComponent* C : Strands) if (C) C->DestroyComponent();
	Strands.Reset();
	if (Boss) { Boss->Destroy(); Boss = nullptr; }
	SlowLeft = 0.f; SlowScale = 1.f;
	LetterboxWant = 0.f; HintT = 0.f; BannerDur = 0.f;
	FocusT = SenseT = DodgeT = LungeT = DiveT = CatchT = 0.f;
	ClearDivider();
	Tutorial = 0; TetherT = CounterT = LegWebT = 0.f; LegWebs = 0;
	Reached.Reset();
}

void ABruteFight::Summon()
{
	if (State == EFightState::Calm) { T = FMath::Max(T, Delay); return; }
	if (State == EFightState::Done) { Cleanup(); Delay = 1.f; Go(EFightState::Calm); }
}

void ABruteFight::Go(EFightState S)
{
	const EFightState Was = State;
	State = S; T = 0.f;
	ASpiderCharacter* Sp = Spidey();
	UE_LOG(LogTemp, Display, TEXT("SB_FIGHT state %s -> %s t=%.1f"), *StaticEnum<EFightState>()->GetNameStringByValue((int64)Was), *StaticEnum<EFightState>()->GetNameStringByValue((int64)S), RealClock);
	switch (S)
	{
	case EFightState::Calm: break;
	case EFightState::Rampage:
		bSensed = false; bSealed = false;
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT beat A rampage: Rhino tearing up the boulevard, %.0f m from Spider-Man"), Boss && Sp ? FVector::Dist(Boss->GetActorLocation(), Sp->GetActorLocation()) / 100.f : -1.f);
		break;
	case EFightState::Entry:
	{
		if (!Sp || !Boss) { Go(EFightState::Fight); return; }
		Detach(Sp);
		EntryFrom = Sp->GetActorLocation();
		const FVector B = Boss->GetActorLocation();
		FVector Away = Flat(EntryFrom - B);
		if (Away.IsNearlyZero()) Away = Boss->GetActorForwardVector();
		EntryLand = B + Away * 1100.f;
		EntryLand.Z = GroundZ(EntryLand) + Sp->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		EntryDur = FMath::Clamp(FVector::Dist(EntryFrom, EntryLand) / 2600.f, 1.1f, 2.2f);
		EntryT = 0.f; bEntryLanded = false;
		Sp->GetSpiderMovement()->SetMovementMode(MOVE_None);
		Sp->PlayCombat(TEXT("Unsorted/FrontRollFlip1"), EntryDur, 0.55f);
		Slow(0.5f, EntryDur);
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT beat C entry: Spider-Man arrives, crowd fleeing"));
		LetterboxWant = 1.f;
		Boss->bFighting = false;
		Boss->DropHeld();
		Boss->Enter(EBrute::Taunt);
		// he smashes the intersection, and a streetlight comes down over the people running from it
		Smash(B, 700.f, FVector(0.f, 0.f, 500.f), 4);
		Debris(B - FVector(0.f, 0.f, GHalfH), 8, 800.f);
		Shake(B, 1.f, 12000.f);
		bEntryCar = false; EntryLamp = nullptr;   // the grey streetlight pole is gone: the car yank is the rescue beat
		break;
	}
	case EFightState::Fight:
		LetterboxWant = 0.f;
		if (Boss) { Boss->bFighting = true; if (Boss->GetState() == EBrute::Taunt || Boss->GetState() == EBrute::Rampage || Boss->GetState() == EBrute::Idle) Boss->Enter(EBrute::Chase); }
		break;
	case EFightState::Travel:
		if (Boss && Arenas.IsValidIndex(Round + 1))
		{
			Boss->bFighting = false;
			Boss->TravelTo(Arenas[Round + 1], ArenaRoof[Round + 1] || ArenaRoof[Round]);
			Banner(TEXT("HE'S RUNNING"), FString::Printf(TEXT("Round %d: %s"), Round + 2, *ArenaName[Round + 1]), 3.f);
			Hint = TEXT("After him!"); HintT = 4.f;
			Slow(0.3f, 0.6f);
		}
		break;
	case EFightState::Down:
		BeforeDown = Was; ++Downs;
		Slow(0.5f, 0.8f);
		Banner(TEXT("DOWN"), TEXT("Get back up"), 2.2f);
		if (Boss) { Boss->bFighting = false; Boss->Enter(EBrute::Taunt); }
		break;
	case EFightState::Finale:
		bSealed = false; ClearStrands();
		if (Boss) Boss->Enter(EBrute::Defeated);
		Slow(0.22f, 2.5f);
		LetterboxWant = 1.f;
		Banner(TEXT("RHINO DEFEATED"), TEXT("The city can breathe again"), 5.5f);
		if (Life && Boss) Life->SetThreat(Boss->GetActorLocation(), 0.f, 0.f);
		if (Boss && Sp)
		{   // step Spider-Man back to the side so the camera frames the fall, not the inside of Rhino's boot
			Detach(Sp);
			const FVector B = Boss->GetActorLocation();
			FVector Side = FVector::CrossProduct(Flat(Sp->GetActorLocation() - B), FVector::UpVector);
			if (Side.IsNearlyZero()) Side = Boss->GetActorRightVector();
			FVector To = B + (Flat(Sp->GetActorLocation() - B) * 0.6f + Side.GetSafeNormal() * 0.8f).GetSafeNormal() * 900.f;
			To.Z = GroundZ(To) + Sp->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 5.f;
			Sp->SetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics);
			Sp->GetCharacterMovement()->Velocity = FVector::ZeroVector;
		}
		break;
	case EFightState::Done:
		LetterboxWant = 0.f;
		Hint = TEXT("Press B for a rematch"); HintT = 1e6f;
		break;
	}
}

void ABruteFight::OnLanded(bool bFirstDrop)
{
	if (!Boss) return;
	const FVector Feet = Boss->GetActorLocation() - FVector(0, 0, GHalfH);
	Shockwave(Feet, 1300.f, 0.f, false);
	Debris(Feet, 20, 1100.f);
	Shake(Feet, 1.4f, 12000.f);
	Boss->Enter(EBrute::Roar);
}

void ABruteFight::OnArrived()
{
	StartRound(FMath::Min(Round + 1, 4));
}

void ABruteFight::StartRound(int32 R)
{
	static const float Thr[5] = { 0.8f, 0.6f, 0.4f, 0.2f, 0.f };
	static const float Rg[5] = { 1.f, 0.92f, 0.82f, 0.72f, 0.62f };
	Round = FMath::Clamp(R, 0, 4);
	R = Round;
	Reached.Add(ArenaName.IsValidIndex(R) ? ArenaName[R] : TEXT("?"));
	if (Boss)
	{
		Boss->MinHP = Boss->MaxHP * Thr[R];
		Boss->Rage = Rg[R];
		Boss->bFighting = true;
		if (R > 0) Boss->Enter(EBrute::Roar);
	}
	if (R > 0 && Boss)
	{   // a new phase on the same street: he roars and the ground jumps, nothing is thrown about
		Shake(Boss->GetActorLocation(), 0.7f, 9000.f);
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT beat E phase %d in place (rage %.2f)"), R + 1, Boss->Rage);
	}
	if (R == 0)
	{
		Banner(TEXT("STOP RHINO"), TEXT("Dodge his charge, then hit him while he skids."), 3.5f);
		Hint = TEXT("Spider-sense flashing red: DODGE  (C / B)");
		HintT = 5.f;
	}
	else
	{
		static const TCHAR* Sub[5] = { TEXT(""), TEXT("He's getting angry"), TEXT("He's not slowing down"), TEXT("Rhino is enraged"), TEXT("Finish it") };
		Banner(TEXT("RHINO ROARS"), Sub[R], 2.2f);
	}
	Go(EFightState::Fight);
	ASpiderCharacter* Sp = Spidey();
	if (R == 0 && Boss && Sp)
	{   // a concrete divider right behind Spider-Man, and Rhino lines up his first charge through him
		FVector Dir = Flat(Sp->GetActorLocation() - Boss->GetActorLocation());
		if (Dir.IsNearlyZero()) Dir = Boss->GetActorForwardVector();
		Tutorial = 0;   // no concrete divider: his first charge just runs out into a skid
		Boss->WindExtra = 0.8f;
		Boss->Enter(EBrute::ChargeWind);
	}
}

// ------------------------------------------------------------------ round 1: the concrete divider
void ABruteFight::BuildDivider(const FVector& At, const FVector& Along)
{
	ClearDivider();
	if (!Cube) return;
	DividerDir = Flat(Along);
	if (DividerDir.IsNearlyZero()) return;
	DividerAt = At; DividerAt.Z = GroundZ(At);
	const FQuat Q = DividerDir.Rotation().Quaternion();
	for (int32 i = 0; i < 4; ++i)
		for (int32 k = 0; k < 2; ++k)
		{   // jersey barriers: a wide base and a narrower top
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
			M->SetStaticMesh(Cube);
			if (DebrisMat) M->SetMaterial(0, DebrisMat);
			M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); M->SetUsingAbsoluteScale(true);
			M->SetupAttachment(Root);
			M->SetCollisionProfileName(TEXT("BlockAll"));
			M->RegisterComponent();
			const FVector C = DividerAt + DividerDir * (i - 1.5f) * 410.f + FVector(0.f, 0.f, k ? 85.f : 30.f);
			M->SetWorldTransform(FTransform(Q, C, k ? FVector(3.9f, 0.28f, 0.5f) : FVector(4.f, 0.62f, 0.6f)));
			Divider.Add(M);
		}
	bDividerUp = true;
}

void ABruteFight::ClearDivider()
{
	for (UStaticMeshComponent* M : Divider) if (M) M->DestroyComponent();
	Divider.Reset();
	bDividerUp = false;
}

bool ABruteFight::ChargeHitsDivider(const FVector& P)
{
	if (!bDividerUp) return false;
	const FVector A = DividerAt - DividerDir * 840.f, B = DividerAt + DividerDir * 840.f;
	const FVector Cl = FMath::ClosestPointOnSegment(FVector(P.X, P.Y, DividerAt.Z), A, B);
	if (FVector::Dist2D(Cl, P) > 190.f || FMath::Abs(P.Z - DividerAt.Z) > 450.f) return false;
	// through it: the barriers burst into chunks
	const FVector Push = Boss ? Flat(Boss->GetVelocity()) : FVector::ZeroVector;
	for (UStaticMeshComponent* M : Divider)
		if (M && FVector::Dist2D(M->GetComponentLocation(), Cl) < 700.f)
			for (int32 n = 0; n < 5 && DebrisAlive < 150; ++n)
			{
				FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				const FVector At = M->GetComponentLocation() + FMath::VRand() * 80.f;
				if (AFlungProp* D = GetWorld()->SpawnActor<AFlungProp>(AFlungProp::StaticClass(), At, FRotator::ZeroRotator, Sp))
					D->InitDebris(this, Cube, DebrisMat, At, FMath::FRandRange(35.f, 70.f), Push * FMath::FRandRange(0.3f, 0.6f) + FMath::VRand() * 350.f + FVector(0.f, 0.f, FMath::FRandRange(350.f, 800.f)));
			}
	ClearDivider();
	++DividersBroken;
	Shake(Cl, 1.4f, 9000.f);
	Debris(Cl, 18, 800.f);
	Slow(0.3f, 0.5f);
	if (Tutorial <= 2) { Tutorial = 2; Hint = TEXT("He's stuck in the concrete!  WEB STRIKE  (F / RB)"); HintT = 4.f; }
	return true;
}

// a web strand like the swing web: thin (cm), tapering toward the far end, fibre twist scaled to its length
void ABruteFight::PlaceStrand(USplineMeshComponent* M, const FVector& A, const FVector& B, float ThickCm) const
{
	if (!M) return;
	const FVector D = B - A;
	const float L = D.Size();
	if (L < 10.f) { M->SetVisibility(false); return; }
	M->SetWorldLocationAndRotation(A, FRotator::ZeroRotator);
	M->SetStartAndEnd(FVector::ZeroVector, D, D, D, false);
	const float Sc = ThickCm / 100.f;   // the engine cylinder is 100 cm across
	M->SetStartScale(FVector2D(Sc, Sc), false);
	M->SetEndScale(FVector2D(Sc * 0.6f, Sc * 0.6f), false);
	M->UpdateMesh();
	UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(M->GetMaterial(0));
	if (!MID) MID = M->CreateDynamicMaterialInstance(0);
	if (MID) MID->SetScalarParameterValue(TEXT("Tiles"), L / 9.f);
	M->SetVisibility(true);
}

// ------------------------------------------------------------------ effects
void ABruteFight::Banner(const FString& Title, const FString& Sub, float Seconds) { BTitle = Title; BSub = Sub; BannerT = 0.f; BannerDur = Seconds; }

void ABruteFight::Hitstop(int32 Frames)
{
	if (FreezeLeft > 0.f) return;   // one at a time: freezes never stack into slow motion
	FreezeLeft = FMath::Clamp(Frames / 60.f, 0.f, 0.15f);
}

void ABruteFight::Slow(float Scale, float RealSeconds)
{
	if (SlowLeft <= 0.f || Scale <= SlowScale) { SlowScale = Scale; SlowLeft = RealSeconds; }
	else SlowLeft = FMath::Max(SlowLeft, RealSeconds * 0.5f);
}

void ABruteFight::Shake(const FVector& P, float Strength, float Range)
{
	if (ASpiderCharacter* S = Spidey())
		S->AddShake(Strength * FMath::Clamp(1.f - FVector::Dist(S->GetActorLocation(), P) / Range, 0.f, 1.f));
}

void ABruteFight::Warn(float Lead)
{
	if (!Boss || !Boss->bFighting) return;
	SenseT = Lead + 0.2f; SenseLead = SenseT;
}

void ABruteFight::Debris(const FVector& P, int32 N, float Speed)
{
	if (!Cube) return;
	N = (N + 1) / 2;
	for (int32 i = 0; i < N && DebrisAlive < 24; ++i)
	{
		FVector Dir = FMath::VRand(); Dir.Z = FMath::Abs(Dir.Z) + 0.35f;
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AFlungProp* D = GetWorld()->SpawnActor<AFlungProp>(AFlungProp::StaticClass(), P, FRotator::ZeroRotator, Sp);
		if (!D) continue;
		D->InitDebris(this, Cube, DebrisMat, P + FMath::VRand() * 30.f + FVector(0, 0, 20.f), FMath::FRandRange(8.f, 26.f), Dir.GetSafeNormal() * Speed * FMath::FRandRange(0.45f, 1.2f));
	}
}

void ABruteFight::Smash(const FVector& P, float R, const FVector& Push, int32 MaxProps)
{
	if (!Props) return;
	TArray<AStreetProps::FSmashed> Out;
	if (!Props->SmashAround(P, R, MaxProps, Out)) return;
	for (const AStreetProps::FSmashed& Sm : Out)
	{
		FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AFlungProp* F = GetWorld()->SpawnActor<AFlungProp>(AFlungProp::StaticClass(), Sm.T, Sp);
		if (!F) continue;
		F->Init(this, { Sm.Mesh }, { Sm.Mats }, Sm.T, false);
		const FVector Out2 = Flat(F->Centre() - P);
		F->Throw(Push * 0.6f + Out2 * 500.f + FVector(0, 0, FMath::FRandRange(450.f, 900.f)), FMath::FRandRange(200.f, 650.f));
		Flying.Add(F);
		++PropsSmashed;
	}
	Debris(P, 3, 500.f);
}

bool ABruteFight::CarNear(const FVector& P, float MaxD, FVector& Out) const
{
	return Life && Life->NearestCar(P, MaxD, Out);
}

bool ABruteFight::RoadAhead(const FVector& P, const FVector& Dir, float Ahead, FVector& Out) const
{
	return Life && Life->RoadAhead(P, Dir, Ahead, Out);
}

float ABruteFight::RoadDist(const FVector& P) const
{
	return Life ? Life->RoadDist(P) : 0.f;
}

AFlungProp* ABruteFight::TakeCar(const FVector& Near, float MaxD)
{
	if (!Life) return nullptr;
	ACityLife::FGrabbedCar G;
	if (!Life->GrabCar(Near, MaxD, G) || !G.Meshes.Num()) return nullptr;
	FActorSpawnParameters Sp; Sp.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AFlungProp* F = GetWorld()->SpawnActor<AFlungProp>(AFlungProp::StaticClass(), G.T, Sp);
	if (!F) return nullptr;
	F->Init(this, G.Meshes, G.Mats, G.T, true);
	F->bHeld = true;
	Flying.Add(F);
	return F;
}

AFlungProp* ABruteFight::FlingCar(const FVector& Near, float MaxD, const FVector& Vel, int32 Who)
{
	AFlungProp* F = TakeCar(Near, MaxD);
	if (!F) return nullptr;
	F->Throw(Vel, FMath::FRandRange(120.f, 260.f));
	F->Thrower = Who;
	++CarsThrown;
	return F;
}

void ABruteFight::Shockwave(const FVector& P, float R, float Damage, bool bHurtsPlayer)
{
	Shake(P, 1.f, R * 7.f);
	Debris(P, 10, 900.f);
	Smash(P, FMath::Min(R * 0.5f, 700.f), FVector(0, 0, 450.f), 3);
	for (AFlungProp* F : Flying)
		if (IsValid(F) && !F->bHeld && FVector::Dist(F->Centre(), P) < R)
		{
			F->bRest = false;
			F->V += Flat(F->Centre() - P) * 400.f + FVector(0, 0, 650.f);
		}
	for (int32 k = 0; k < 1; ++k)   // one car near the impact gets a jolt; nothing far away takes off
		if (AFlungProp* C = TakeCar(P, FMath::Min(R * 0.4f, 500.f)))
		{
			C->Throw(Flat(C->Centre() - P) * 350.f + FVector(0, 0, 450.f), FMath::FRandRange(60.f, 120.f));
			C->Thrower = 1;
			++CarsThrown;
		}
	if (Life) Life->SetThreat(P, 4500.f, 6.f);
	ASpiderCharacter* S = Spidey();
	if (!bHurtsPlayer || !S || Damage <= 0.f) return;
	const FVector Sp = S->GetActorLocation();
	const float D = FVector::Dist2D(Sp, P);
	if (D < R && Sp.Z - P.Z < 320.f && S->GetSpiderMovement()->IsMovingOnGround())
		HitPlayer(Damage * (1.f - 0.5f * D / R), Flat(Sp - P) * 900.f + FVector(0, 0, 650.f), TEXT("shockwave"));
}

void ABruteFight::OnBossDamaged(float Damage)
{
	(void)Damage;   // big hits get the hitstop freeze, not slow motion
}

// ------------------------------------------------------------------ Spider-Man
void ABruteFight::Detach(ASpiderCharacter* S) const
{
	USpiderMovementComponent* SM = S->GetSpiderMovement();
	if (SM->IsSwinging()) SM->ReleaseSwing(false);
	if (SM->IsOnWall()) SM->LeaveWall();
	if (SM->IsZipping() || SM->MovementMode == MOVE_None || SM->MovementMode == MOVE_Custom) SM->SetMovementMode(MOVE_Falling);
}

void ABruteFight::Knock(const FVector& Push)
{
	ASpiderCharacter* S = Spidey();
	if (!S) return;
	Detach(S);
	LungeT = DiveT = 0.f;
	S->LaunchCharacter(Push, true, true);
	S->PlayCombat(TEXT("Unsorted/MyFlail1"), 0.7f);
}

void ABruteFight::HitPlayer(float Damage, const FVector& Push, const TCHAR* What)
{
	if (State != EFightState::Fight && State != EFightState::Travel) return;
	if (DodgeT > 0.f) return;
	PlayerHP -= Damage;
	LastHitT = Clock;
	HitFlash = 1.f;
	++BossHitsOnPlayer;
	Knock(Push);
	if (ASpiderCharacter* Sh = Spidey()) Sh->PlayCombat(Damage >= 20.f ? TEXT("Combat/ualHitChest") : TEXT("Combat/ualHitHead"), 0.5f, 1.2f);
	Hitstop(Damage >= 20.f ? 6 : 4);
	if (ASpiderCharacter* S = Spidey()) Shake(S->GetActorLocation(), 0.9f);
	UE_LOG(LogTemp, Display, TEXT("SB_FIGHT player hit by %s for %.0f (hp %.0f)"), What, Damage, PlayerHP);
	if (PlayerHP <= 0.f) { PlayerHP = 0.f; Go(EFightState::Down); }
}

void ABruteFight::Strike(float Damage, bool bHeavy)
{
	ASpiderCharacter* S = Spidey();
	if (!Boss || !S) return;
	const float D = Damage * (FocusT > 0.f ? 1.5f : 1.f);
	const FVector Dir = Flat(Boss->GetActorLocation() - S->GetActorLocation());
	Boss->bHitHigh = S->GetActorLocation().Z - Boss->GetActorLocation().Z > 65.f;
	Boss->TakeHit(D, Dir, bHeavy, false);
	++PlayerHits;
	Shake(Boss->Chest(), bHeavy ? 0.6f : 0.28f, 4000.f);
	Debris(Boss->Chest() - Dir * 90.f, bHeavy ? 6 : 2, 450.f);
	if (bHeavy || D >= 60.f) Hitstop(D >= 60.f ? 8 : 5);   // hit stop on the blows that matter, not every jab
}

void ABruteFight::WebBeamTo(const FVector& To)
{
	BeamTo = To; BeamT = 0.25f;
}

void ABruteFight::PlayerAttack()
{
	ASpiderCharacter* S = Spidey();
	if (!S || !Boss || (State != EFightState::Fight && State != EFightState::Travel) || AttackCd > 0.f) return;
	if (Boss->GetState() == EBrute::Defeated) return;
	if (Caught.IsValid()) { ThrowCaught(); return; }
	USpiderMovementComponent* SM = S->GetSpiderMovement();
	const FVector P = S->GetActorLocation(), C = Boss->Chest();
	const float D = FVector::Dist(P, C), D2 = FVector::Dist2D(P, C);
	const FVector Dir = (C - P).GetSafeNormal();
	S->SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
	if (CounterT > 0.f && D < 2600.f)
	{   // right after a perfect dodge: a web-zip counter straight into him
		CounterT = 0.f;
		Detach(S);
		LungeT = 0.4f; bLungeHit = false; bCounter = true; AttackCd = 0.45f;
		S->PlayCombat(TEXT("Zip_To/FlyPose_Straight"), 0.4f, 1.f, true);
		WebBeamTo(C);
		return;
	}
	if (!SM->IsMovingOnGround() && P.Z - Boss->GetActorLocation().Z > 250.f && D2 < 1100.f)
	{   // from above: the dive kick
		Detach(S);
		DiveT = 0.6f; AttackCd = 0.6f;
		S->PlayCombat(TEXT("Zip_To/FlyPose_Straight"), 0.6f, 1.f, true);
		return;
	}
	if (D < 430.f)
	{   // the combo: two kicks, a flip kick, the finisher
		static const float Dmg[4] = { 14.f, 14.f, 18.f, 32.f };
		static const TCHAR* Pose[4] = { TEXT("Combat/ualPunchJab"), TEXT("Combat/ualPunchCross"), TEXT("Combat/ualPunchJab"), TEXT("Combat/ualPunchCross") };
		Combo = ComboT < 0.9f ? (Combo + 1) % 4 : 0;
		ComboT = 0.f;
		S->PlayCombat(Pose[Combo], Combo == 3 ? 0.55f : 0.4f, Combo == 3 ? 1.2f : 1.5f);
		if (SM->IsMovingOnGround()) S->LaunchCharacter(Flat(Dir) * (Combo == 3 ? 450.f : 220.f), true, false);   // a step into the punch, feet on the street
		Strike(Dmg[Combo], Combo == 3);
		AttackCd = Combo == 3 ? 0.55f : 0.3f;
		if (Combo == 3 && Tutorial == 3) { Tutorial = 4; Hint = TEXT("When he lifts a car: F / RB catches it"); HintT = 4.f; }
		return;
	}
	if (D < 2600.f)
	{   // the lunge
		Detach(S);
		LungeT = 0.45f; bLungeHit = false; AttackCd = 0.5f;
		S->PlayCombat(TEXT("Zip_To/FlyPose_Straight"), 0.45f, 1.f, true);
		WebBeamTo(C);
		return;
	}
	// too far: a web jab
	WebBeamTo(C);
	Boss->TakeHit(3.f, Dir, false, false);
	Boss->SlowT = FMath::Max(Boss->SlowT, 0.8f);
	AttackCd = 0.4f;
}

void ABruteFight::PlayerWeb()
{
	ASpiderCharacter* S = Spidey();
	if (!S || !Boss || (State != EFightState::Fight && State != EFightState::Travel)) return;
	if (Caught.IsValid()) { SetDownSafely(); return; }
	if (WebCd > 0.f || CatchT > 0.f) return;
	const FVector P = S->GetActorLocation();
	WebCd = 0.7f;
	// 1. a car coming at him: catch it on a web and send it back
	AFlungProp* Best = nullptr; float BestD = 3000.f;
	for (AFlungProp* F : Flying)
		if (IsValid(F) && F->bCar && !F->bHeld && !F->bRest && F->Thrower == 1)
		{
			const float D = FVector::Dist(F->Centre(), P);
			if (D < BestD && FVector::DotProduct(F->V, P - F->Centre()) > 0.f) { BestD = D; Best = F; }
		}
	if (Best)
	{
		Best->bHeld = true; Best->Thrower = 0;
		Caught = Best; CatchT = 0.9f;
		++Catches;
		Slow(0.3f, 0.6f);
		S->PlayCombat(TEXT("Zip_To/ZipPull"), 0.45f);
		WebBeamTo(Best->Centre());
		Hint = TEXT("CAUGHT IT!   LMB / X  throw it back      F / RB  set it down safe"); HintT = 1.6f;
		if (Tutorial == 4) Tutorial = 5;
		return;
	}
	// 2. he is dazed: web his shoulder plate and tear at it
	if (Boss->IsVulnerable() && Boss->PlateCracks < 2 && FVector::Dist(P, Boss->Chest()) < 3200.f)
	{
		const FVector Plate = Boss->Head() + Boss->GetActorRightVector() * 70.f - FVector(0.f, 0.f, 20.f);
		WebBeamTo(Plate);
		S->PlayCombat(TEXT("Zip_To/ZipPull"), 0.4f);
		Strike(16.f, true);
		if (++Boss->PlateCracks == 2)
		{
			Boss->ArmourK = 1.35f;
			Debris(Plate, 8, 700.f);
			Banner(TEXT("ARMOUR CRACKED"), TEXT("His shoulder plate is off. Every hit lands harder."), 2.6f);
		}
		else if (Boss->PlateCracks < 2) { Hint = TEXT("The plate is loosening - pull again!"); HintT = 1.5f; }
		if (Tutorial == 2) { Tutorial = 3; Hint = TEXT("Get in close:  LMB / X  four-hit combo"); HintT = 4.f; }
		return;
	}
	// (no more ripping parked cars off the street: his webs are for Rhino, and for the cars Rhino throws)
	// 4. a web shot at his legs: slows him; three in a row and he goes down
	WebBeamTo(Boss->GetActorLocation() - FVector(0, 0, 100.f));
	Boss->SlowT = 2.5f;
	S->PlayCombat(TEXT("WebSwinging/WebShotSwing_R"), 0.35f, 1.4f);
	LegWebs = LegWebT > 0.f ? LegWebs + 1 : 1;
	LegWebT = 4.f;
	const EBrute BS = Boss->GetState();
	if (BS == EBrute::Charge && LegWebs >= 2)
	{   // tripped mid-charge: he ploughs into the street
		LegWebs = 0; ++Trips;
		Boss->StunBonus = 0.8f;
		Boss->Enter(EBrute::Stunned);
		Shake(Boss->GetActorLocation(), 1.f, 8000.f);
		Debris(Boss->GetActorLocation() - FVector(0, 0, GHalfH), 14, 700.f);
		Hint = TEXT("TRIPPED HIM!"); HintT = 1.5f;
	}
	else if (LegWebs >= 3 && BS != EBrute::Stunned && BS != EBrute::Leap && BS != EBrute::LeapWind && BS != EBrute::Travel && BS != EBrute::Defeated)
	{
		LegWebs = 0;
		if (Seal()) ++Trips;
		else { Boss->SlowT = 3.f; Hint = TEXT("Legs webbed - he's slowed"); HintT = 1.2f; }
	}
	else { Hint = FString::Printf(TEXT("Leg web  %d / 3"), LegWebs); HintT = 1.f; }
}

void ABruteFight::ThrowCaught()
{
	AFlungProp* F = Caught.Get();
	ASpiderCharacter* S = Spidey();
	Caught = nullptr; CatchT = 0.f;
	if (!F || !S) return;
	const FVector From = F->Centre();
	const FVector To = Boss ? Boss->Chest() : From + S->GetActorForwardVector() * 2000.f;
	const float Tf = FMath::Clamp(FVector::Dist(From, To) / 3200.f, 0.3f, 0.9f);
	FVector V = (To - From) / Tf;
	V.Z += 0.5f * GPropG * Tf;
	F->Throw(V, 400.f);
	F->Thrower = 2;
	S->PlayCombat(TEXT("Unsorted/Running_Forward_Flip__1_"), 0.4f, 1.4f);
}

void ABruteFight::SetDownSafely()
{
	AFlungProp* F = Caught.Get();
	ASpiderCharacter* S = Spidey();
	Caught = nullptr; CatchT = 0.f;
	if (!F || !S) return;
	// lowered on the web beside him, away from Rhino: nobody under it gets hurt, and he is left open
	FVector Away = Boss ? Flat(S->GetActorLocation() - Boss->GetActorLocation()) : S->GetActorForwardVector();
	F->Throw(Away * 250.f + FVector(0.f, 0.f, -150.f), 20.f);
	F->Thrower = 0;
	++Rescues;
	FocusT = FMath::Max(FocusT, 4.f);
	if (Boss) Boss->SlowT = FMath::Max(Boss->SlowT, 3.f);
	if (Life) Life->SetThreat(F->Centre(), 2500.f, 3.f);
	S->PlayCombat(TEXT("Land/LAnd_F"), 0.4f, 1.2f);
	Hint = TEXT("SAVED - the crowd is clear.  FOCUS: hits land harder"); HintT = 2.f;
}

void ABruteFight::PlayerDodge()
{
	ASpiderCharacter* S = Spidey();
	if (!S || DodgeCd > 0.f || (State != EFightState::Fight && State != EFightState::Travel)) return;
	DodgeCd = 0.55f; DodgeT = 0.45f;
	++Dodges;
	USpiderMovementComponent* SM = S->GetSpiderMovement();
	FVector Side = SM->MoveInput.GetSafeNormal2D();
	if (Side.IsNearlyZero() && Boss) Side = FVector::CrossProduct(Flat(Boss->GetActorLocation() - S->GetActorLocation()), FVector::UpVector) * (FMath::RandBool() ? 1.f : -1.f);
	if (Side.IsNearlyZero()) Side = S->GetActorRightVector();
	Detach(S);
	S->LaunchCharacter(Side * 1300.f + FVector(0, 0, 380.f), true, true);
	if (SenseT > 0.f && SenseT < 0.55f)
	{   // a perfect dodge: slow motion and a few seconds of double damage
		++Perfects;
		if (Boss) Boss->DrainBudget(0.6f);
		Slow(0.25f, 0.55f);
		FocusT = 3.f; PerfectT = 1.f; CounterT = 1.6f;
		S->PlayCombat(TEXT("Unsorted/FrontRollFlip1"), 0.5f, 1.2f);
		Hint = TEXT("PERFECT DODGE  -  LMB / X  to counter"); HintT = 1.5f;
	}
	else S->PlayCombat(TEXT("Unsorted/SmallRoll"), 0.45f, 1.3f);
}

void ABruteFight::StepPlayer(float Dt)
{
	ASpiderCharacter* S = Spidey();
	AttackCd -= Dt; WebCd -= Dt; DodgeCd -= Dt; DodgeT -= Dt; ComboT += Dt;
	SenseT -= Dt; FocusT -= Dt; PerfectT -= Dt; BeamT -= Dt; CounterT -= Dt; LegWebT -= Dt; TetherT -= Dt;
	if (!S) return;
	if ((State == EFightState::Fight || State == EFightState::Travel) && Clock - LastHitT > 5.f && PlayerHP < 100.f)
		PlayerHP = FMath::Min(100.f, PlayerHP + 6.f * Dt);
	UCharacterMovementComponent* M = S->GetCharacterMovement();
	if (Boss && LungeT > 0.f)
	{
		LungeT -= Dt;
		const FVector Aim = Boss->GetActorLocation() + FVector(0, 0, 40.f);   // his belly at Spider-Man's punching height, not the 2.5 m chest
		const FVector Dir = (Aim - S->GetActorLocation()).GetSafeNormal();
		M->Velocity = Dir * 3000.f;
		if (!bLungeHit && FVector::Dist(S->GetActorLocation(), Aim) < 300.f)
		{
			bLungeHit = true; LungeT = 0.f;
			if (bCounter) { ++Counters; Strike(40.f, true); Hint = TEXT("COUNTER!"); HintT = 1.f; }
			else Strike(16.f, false);
			bCounter = false;
			M->Velocity = -Flat(Dir) * 450.f + FVector(0, 0, 150.f);
			S->PlayCombat(TEXT("Combat/ualPunchCross"), 0.4f, 1.4f);
			ComboT = 0.f; Combo = 0;
		}
	}
	if (Boss && DiveT > 0.f)
	{
		DiveT -= Dt;
		const FVector Dir = (Boss->Head() - S->GetActorLocation()).GetSafeNormal();
		M->Velocity = Dir * 3600.f;
		if (FVector::Dist(S->GetActorLocation(), Boss->Head()) < 300.f)
		{
			DiveT = 0.f;
			Strike(30.f, true);
			Shockwave(Boss->GetActorLocation() - FVector(0, 0, GHalfH), 500.f, 0.f, false);
			M->Velocity = -Dir * 300.f + FVector(0, 0, 950.f);
			S->PlayCombat(TEXT("WebSwinging/Transition/FromSwing/FlipToApex/BackflipToApex"), 0.6f, 1.3f);
		}
	}
	if (AFlungProp* F = Caught.Get())
	{   // pulled in on the web, then sent back at him
		CatchT -= Dt;
		const FVector Hold = S->GetActorLocation() + S->GetActorForwardVector() * 260.f + FVector(0, 0, 220.f);
		F->SetCentre(FMath::Lerp(F->Centre(), Hold, 1.f - FMath::Exp(-10.f * Dt)), F->GetActorQuat());
		BeamTo = F->Centre(); BeamT = 0.1f;
		if (CatchT <= 0.f) ThrowCaught();
	}
	else CatchT = 0.f;
	// the tether between two cars
	AFlungProp* TA = TetherA.Get();
	AFlungProp* TB = TetherB.Get();
	if (TetherBeam && TetherT > 0.f && TA && TB && !TA->bRest && !TB->bRest) PlaceStrand(TetherBeam, TA->Centre(), TB->Centre(), 1.2f);
	else if (TetherBeam && TetherBeam->IsVisible()) TetherBeam->SetVisibility(false);
	// the web strand
	if (BeamT > 0.f && WebBeam)
	{
		PlaceStrand(WebBeam, S->WebHand(true), BeamTo, 0.8f);   // from his right hand, as thin as the swing web
	}
	else if (WebBeam && WebBeam->IsVisible()) WebBeam->SetVisibility(false);
}

void ABruteFight::StepProps(float Dt)
{
	Flying.RemoveAll([](const TObjectPtr<AFlungProp>& P) { return !IsValid(P); });
	ASpiderCharacter* S = Spidey();
	int32 Resting = 0;
	for (int32 i = Flying.Num() - 1; i >= 0; --i)
	{
		AFlungProp* F = Flying[i];
		if (F->bRest) { if (++Resting > 45) F->Destroy(); continue; }
		if (F->bHeld || F->Thrower == 0) continue;
		const FVector C = F->Centre();
		if (F->Thrower == 1 && S && FVector::Dist(C, S->GetActorLocation()) < F->Radius + 70.f)
		{
			if (DodgeT <= 0.f) HitPlayer(F->bCar ? 20.f : 8.f, F->V.GetSafeNormal() * 1200.f + FVector(0, 0, 500.f), F->bCar ? TEXT("car") : TEXT("debris"));
			F->Thrower = 0;
		}
		else if (F->Thrower == 2 && Boss && FVector::Dist(C, Boss->Chest()) < F->Radius + 150.f)
		{
			const bool bTether = TetherT > 0.f && (F == TetherA.Get() || F == TetherB.Get());
			if (bTether)
			{
				TetherT = 0.f; ++Tethers;
				Boss->StunBonus = 1.2f;
				Hint = TEXT("LEGS TANGLED!"); HintT = 1.6f;
			}
			Boss->TakeHit(F->bCar ? 70.f : 25.f, F->V.GetSafeNormal(), true, F->bCar || bTether);
			Shake(C, 0.9f);
			Debris(C, 10, 700.f);

			F->Thrower = 0;
			F->V = -F->V * 0.25f + FVector(0, 0, 450.f);
		}
	}
}

void ABruteFight::StepEntry(float RealDt)
{
	ASpiderCharacter* S = Spidey();
	if (!S || !Boss) { Go(EFightState::Fight); return; }
	EntryT += RealDt;
	if (APlayerController* PC = Cast<APlayerController>(S->GetController()))
	{   // the camera turns to face him
		const FRotator Want(-8.f, (Boss->Head() - S->GetActorLocation()).Rotation().Yaw, 0.f);
		PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, RealDt, 3.f));
	}
	Boss->FaceTowards(S->GetActorLocation(), 120.f, RealDt);
	if (!bEntryLanded)
	{   // the flight in, in slow motion: a high arc, flipping
		const float A = FMath::Clamp(EntryT / EntryDur, 0.f, 1.f);
		const float H = 700.f + 0.12f * FVector::Dist2D(EntryFrom, EntryLand);
		const FVector P = FMath::Lerp(EntryFrom, EntryLand, A) + FVector(0, 0, 4.f * H * A * (1.f - A));
		S->SetActorLocation(P, false, nullptr, ETeleportType::TeleportPhysics);
		S->SetActorRotation(FRotator(0.f, (EntryLand - EntryFrom).Rotation().Yaw, 0.f));
		if (AFlungProp* L = EntryLamp.Get())
			if (A >= 0.25f)
			{   // the streetlight caught on a web mid-fall and lowered onto the pavement
				L->bHeld = true;
				const float K = FMath::SmoothStep(0.25f, 0.95f, A);
				const FQuat Lying = FRotator(90.f, L->GetActorRotation().Yaw, 0.f).Quaternion();
				L->SetCentre(FMath::Lerp(L->Centre(), LampRest + FVector(0.f, 0.f, 300.f * (1.f - K)), 1.f - FMath::Exp(-8.f * RealDt)), FQuat::Slerp(L->GetActorQuat(), Lying, 1.f - FMath::Exp(-5.f * RealDt)));
				BeamTo = L->Centre(); BeamT = 0.1f;
				if (A >= 0.95f)
				{
					L->Throw(FVector(0.f, 0.f, -60.f), 0.f);
					EntryLamp = nullptr;
				}
				else if (A < 0.3f) { Hint = TEXT("Streetlight caught"); HintT = 1.5f; }
			}
		if (A >= 1.f)
		{
			bEntryLanded = true; EntryT = 0.f;
			S->GetSpiderMovement()->SetMovementMode(MOVE_Falling);
			S->GetCharacterMovement()->Velocity = FVector(0, 0, -300.f);
			S->SetActorRotation(FRotator(0.f, (Boss->GetActorLocation() - EntryLand).Rotation().Yaw, 0.f));
			S->PlayCombat(TEXT("Land/LAnd_F"), 1.4f, 0.8f);
			Shake(EntryLand, 0.8f);
			Debris(EntryLand - FVector(0, 0, 90.f), 10, 450.f);
			Banner(TEXT("SPIDER-MAN"), TEXT("Rhino's not getting past me."), 3.6f);
		}
		return;
	}
	if (!bEntryCar && EntryT > 0.35f)
	{   // a car yanked out from in front of him, clear of the people behind
		bEntryCar = true;
		FVector Car;
		if (CarNear(Boss->GetActorLocation(), 2000.f, Car))
			if (AFlungProp* C = TakeCar(Car, 600.f))
			{
				const FVector Side = FVector::CrossProduct(Flat(Boss->GetActorLocation() - EntryLand), FVector::UpVector);
				FVector To = EntryLand + Side * 650.f; To.Z = GroundZ(To) + C->Extent.Z;
				const FVector From = C->Centre();
				const float Tf = 0.9f;
				FVector V = (To - From) / Tf;
				V.Z += 0.5f * GPropG * Tf;
				C->Throw(V, 90.f);
				C->Thrower = 0;
				WebBeamTo(From);
				S->PlayCombat(TEXT("Zip_To/ZipPull"), 0.5f);
				Hint = TEXT("Car pulled clear of the crowd"); HintT = 1.6f;
			}
	}
	if (EntryT > 1.4f && Boss->GetState() == EBrute::Taunt) Boss->Enter(EBrute::Roar);
	if (EntryT > 3.f)
	{
		Hint = TEXT("LMB / X  attack      F / RB  web strike      C / B  dodge");
		HintT = 9.f;
		StartRound(0);
	}
}

void ABruteFight::ClearStrands()
{
	for (UStaticMeshComponent* C : Strands) if (C) C->DestroyComponent();
	Strands.Reset();
}

void ABruteFight::Cocoon(bool bFull)
{
	if (!Boss || !Cylinder) return;
	UMaterialInterface* Mat = WebBeam && WebBeam->GetMaterial(0) ? WebBeam->GetMaterial(0) : WebMat.Get();
	// full: wrapped where he lies at the end; seal: legs and arms bound where he stands
	const FVector Base = Boss->GetActorLocation() - FVector(0, 0, GHalfH);
	const int32 N = bFull ? 34 : 26;
	for (int32 i = 0; i < N; ++i)
	{
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetStaticMesh(Cylinder);
		M->SetMaterial(0, Mat);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
		M->SetUsingAbsoluteLocation(true); M->SetUsingAbsoluteRotation(true); M->SetUsingAbsoluteScale(true);
		M->SetupAttachment(Root);
		M->RegisterComponent();
		const bool bPin = i >= N - 4;   // a few short lines pinning him to the street
		const float H = bFull ? 40.f : FMath::FRandRange(30.f, 260.f);
		const FVector C = Base + FVector(0, 0, H);
		const FVector Dir = bPin ? (RandFlat() + FVector(0, 0, -0.45f)).GetSafeNormal()
			: (RandFlat() + FVector(0, 0, FMath::FRandRange(-0.25f, 0.25f))).GetSafeNormal();
		const float L = bPin ? FMath::FRandRange(150.f, 240.f) : FMath::FRandRange(120.f, 200.f);
		const FVector Mid = C + FMath::VRand() * 25.f + (bPin ? Dir * L * 0.5f : FVector::ZeroVector);
		const float W = bPin ? 0.012f : 0.018f;   // 1.2-1.8 cm fibres, not poles
		M->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Dir).ToQuat(), Mid, FVector(W, W, L / 100.f)));
		Strands.Add(M);
	}
}

bool ABruteFight::Seal()
{   // Spider-Man's third web: Rhino is bound where he stands, and stays down a moment
	if (!Boss || SealCd > 0.f || Boss->IsStunImmune()) return false;
	const EBrute BS = Boss->GetState();
	if (BS == EBrute::Stunned || BS == EBrute::Stagger || BS == EBrute::Roar || BS == EBrute::Leap || BS == EBrute::LeapWind || BS == EBrute::Defeated) return false;
	SealCd = 12.f;
	ClearStrands();
	Boss->StunBonus = 0.6f;
	Boss->Enter(EBrute::Stunned);
	Cocoon(false);
	bSealed = true;
	Shake(Boss->GetActorLocation(), 0.6f, 6000.f);
	Hint = TEXT("SEALED IN WEB - hit him!"); HintT = 1.6f;
	UE_LOG(LogTemp, Display, TEXT("SB_FIGHT beat D seal: Rhino webbed down at t=%.0f"), RealClock);
	return true;
}

// ------------------------------------------------------------------ the frame
void ABruteFight::Tick(float Dt)
{
	Super::Tick(Dt);
	const float RealDt = FMath::Min((float)FApp::GetDeltaTime(), 0.1f);
	Clock += Dt; T += Dt; RealClock += RealDt;
	if (Boss && Boss->bFighting) FsSec[(int32)State] += Dt;
	if (UGameplayStatics::GetGlobalTimeDilation(GetWorld()) < 0.9f) SlowedReal += RealDt;

	// slow motion runs on real time
	if (FreezeLeft > 0.f)
	{   // hitstop: frozen for exact real frames, then straight back to the current speed
		FreezeLeft -= RealDt;
		UGameplayStatics::SetGlobalTimeDilation(GetWorld(), FreezeLeft > 0.f ? 0.02f : CurDilation);
	}
	else
	{
	SlowLeft -= RealDt;
	if (SlowLeft <= 0.f) SlowScale = 1.f;
	const float Want = SlowLeft > 0.f ? SlowScale : 1.f;
	CurDilation = FMath::FInterpTo(CurDilation, Want, RealDt, Want < CurDilation ? 40.f : 6.f);
	if (FMath::Abs(CurDilation - 1.f) < 0.005f && Want >= 1.f) CurDilation = 1.f;
	if (!FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(GetWorld()), CurDilation, 0.001f))
		UGameplayStatics::SetGlobalTimeDilation(GetWorld(), CurDilation);
	}
	BannerT += RealDt; HintT -= RealDt; SealCd -= Dt;
	if (Boss && Life && FMath::Fmod(RealClock, 0.5f) < RealDt && !Boss->GetCharacterMovement()->IsFalling() && Boss->GetVelocity().Size2D() > 200.f &&
		(Boss->GetState() == EBrute::Rampage || Boss->GetState() == EBrute::Chase || Boss->GetState() == EBrute::Charge))
	{
		const bool bOnRoad = Life->RoadDist(Boss->GetActorLocation()) < 500.f;
		++RoadN; if (bOnRoad) ++RoadOn;
		if (Boss->GetState() == EBrute::Rampage) { ++RoadRampageN; if (bOnRoad) ++RoadRampageOn; }
		else { ++RoadFightN; if (bOnRoad) ++RoadFightOn; if (Boss->GetState() == EBrute::Charge) { ++RoadChargeN; if (bOnRoad) ++RoadChargeOn; } }
		if (RoadN % 20 == 0) UE_LOG(LogTemp, Display, TEXT("SB_ROAD on-road samples rampage=%d/%d fight=%d/%d charges=%d/%d total=%d/%d throws=%d"), RoadRampageOn, RoadRampageN, RoadFightOn, RoadFightN, RoadChargeOn, RoadChargeN, RoadOn, RoadN, CarsThrown);
	}
	if (ASpiderCharacter* Sf = Spidey())
	{
		Sf->bInFight = Boss && (State == EFightState::Fight || State == EFightState::Entry);
		if (Boss) Sf->FightFocus = Boss->GetActorLocation();
	}
	Letterbox = FMath::FInterpTo(Letterbox, LetterboxWant, RealDt, 4.f);
	HitFlash = FMath::Max(0.f, HitFlash - RealDt * 2.5f);

	ASpiderCharacter* S = Spidey();
	if (!S) return;
	const float D = Boss ? FVector::Dist(S->GetActorLocation(), Boss->GetActorLocation()) : 1e9f;
	switch (State)
	{
	case EFightState::Calm:
		if (T >= Delay) Begin();
		break;
	case EFightState::Rampage:
		if (!Boss) { Go(EFightState::Calm); break; }
		if (Life && FMath::Fmod(T, 0.5f) < Dt) Life->SetThreat(Boss->GetActorLocation(), 3500.f, 1.f);
		if (!bSensed && T > 2.5f)
		{   // beat B: wherever he is, Spider-Man's sense goes off
			bSensed = true;
			SenseT = 1.8f; SenseLead = SenseT;
			Banner(TEXT("SPIDER-SENSE"), TEXT("Something's wrong. Midtown."), 3.2f);
			Hint = TEXT("Follow the red marker"); HintT = 8.f;
			UE_LOG(LogTemp, Display, TEXT("SB_FIGHT beat B spider-sense at %.0f m"), D / 100.f);
		}
		if (bSensed && T < 4.5f && !bTest)
			if (APlayerController* PC = Cast<APlayerController>(S->GetController()))
			{   // his head snaps toward the noise
				const FRotator Want(-6.f, (Boss->Head() - S->GetActorLocation()).Rotation().Yaw, 0.f);
				PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, RealDt, 2.5f));
			}
		if (bSensed && T > 7.f && (D < 2500.f || (D < 7500.f && CanSee(Boss->Head())))) Go(EFightState::Entry);
		break;
	case EFightState::Entry: StepEntry(RealDt); break;
	case EFightState::Fight:
		if (!Boss) break;
		if (Life && FMath::Fmod(T, 0.5f) < Dt) Life->SetThreat(Boss->GetActorLocation(), 3000.f, 1.f);
		if (bSealed && Boss->GetState() != EBrute::Stunned) { bSealed = false; ClearStrands(); Shake(Boss->GetActorLocation(), 0.6f, 6000.f); }
		if (Boss->IsVulnerable() && HintT < 0.5f) { Hint = bSealed ? TEXT("He's webbed down - hit him!") : TEXT("He's dazed - hit him hard!"); HintT = 0.6f; }
		if (Boss->HP <= Boss->MinHP + 0.5f && Boss->GetState() != EBrute::Defeated && (Round < 4 || Boss->GetCharacterMovement()->IsMovingOnGround()))
		{
			if (Round < 4) StartRound(Round + 1);   // one street: he roars and gets angrier, he never runs off
			else Go(EFightState::Finale);
		}
		break;
	case EFightState::Travel: break;
	case EFightState::Down:
		if (T > 2.5f)
		{
			PlayerHP = 60.f;
			Go(BeforeDown == EFightState::Travel ? EFightState::Travel : EFightState::Fight);
			if (Boss && State == EFightState::Travel && Arenas.IsValidIndex(Round + 1)) Boss->TravelTo(Arenas[Round + 1], ArenaRoof[Round + 1] || ArenaRoof[Round]);
		}
		break;
	case EFightState::Finale:
		if (Boss) if (APlayerController* PC = Cast<APlayerController>(S->GetController()))
		{
			const FRotator Want(-12.f, (Boss->GetActorLocation() - S->GetActorLocation()).Rotation().Yaw, 0.f);
			PC->SetControlRotation(FMath::RInterpTo(PC->GetControlRotation(), Want, RealDt, 3.f));
		}
		if (T > 2.4f && !Strands.Num()) Cocoon();
		if (T > 7.f) Go(EFightState::Done);
		break;
	case EFightState::Done: break;
	}
	StepPlayer(Dt);
	StepProps(Dt);
	if (Boss) BossBarTrail = FMath::FInterpConstantTo(BossBarTrail, Boss->HP / Boss->MaxHP, RealDt, BossBarTrail > Boss->HP / Boss->MaxHP + 0.001f && HitFlash <= 0.f ? 0.35f : 5.f);

	// test pilot, log, screenshots, quit
	if (bTest) AutoPilot(RealDt);
	FpsSum += RealDt > 0.f ? 1.f / RealDt : 0.f; ++FpsN;
	if (RealDt > 0.f && RealClock > 3.f) FpsMin = FMath::Min(FpsMin, 1.f / RealDt);
	if (RealClock > 3.f)
	{   // where the frame goes: game thread, render thread, GPU; and every hitch with what was happening
		const double G = FPlatformTime::ToMilliseconds(GGameThreadTime), R = FPlatformTime::ToMilliseconds(GRenderThreadTime), Gp = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
		GameMs += G; RenderMs += R; GpuMs += Gp; ++MsN;
		if (RealDt > 0.05f && Hitches++ < 40)
			UE_LOG(LogTemp, Display, TEXT("SB_HITCH t=%.1f frame=%.0fms game=%.1f render=%.1f gpu=%.1f state=%s boss=%s flying=%d debris=%d"), RealClock, RealDt * 1000.f, G, R, Gp,
				*StaticEnum<EFightState>()->GetNameStringByValue((int64)State), Boss ? *StaticEnum<EBrute>()->GetNameStringByValue((int64)Boss->GetState()) : TEXT("-"), Flying.Num(), DebrisAlive);
	}
	if ((LogT += RealDt) > 2.f)
	{
		LogT = 0.f;
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT t=%.0f state=%s round=%d boss=%s hp=%.0f/%.0f (floor %.0f) player=%.0f d=%.0fm sense=%.2f flying=%d debris=%d dil=%.2f rhinoAir=%.0fcm detours=%d grounded=%d"),
			RealClock, *StaticEnum<EFightState>()->GetNameStringByValue((int64)State), Round + 1,
			Boss ? *StaticEnum<EBrute>()->GetNameStringByValue((int64)Boss->GetState()) : TEXT("-"),
			Boss ? Boss->HP : 0.f, Boss ? Boss->MaxHP : 0.f, Boss ? Boss->MinHP : 0.f, PlayerHP, D / 100.f, FMath::Max(SenseT, 0.f), Flying.Num(), DebrisAlive, CurDilation,
			Boss ? Boss->GetActorLocation().Z - GHalfH - GroundZ(Boss->GetActorLocation()) : 0.f, Boss ? Boss->Detours : 0, Boss ? Boss->Grounded : 0);
	}
	if (ShotEvery > 0.f && RealClock > 2.f && FMath::FloorToInt(RealClock / ShotEvery) != ShotN)
	{
		ShotN = FMath::FloorToInt(RealClock / ShotEvery);
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("boss_%03d"), ShotN), false, false);
	}
	if (QuitAfter > 0.f && RealClock > QuitAfter)
	{
		UE_LOG(LogTemp, Display, TEXT("SB_FIGHT summary time=%.0fs state=%s round=%d bossHP=%.0f playerHits=%d bossHitsOnPlayer=%d dodges=%d perfect=%d catches=%d carsThrown=%d bossThrowStarts=%d propsSmashed=%d downs=%d rescues=%d tethers=%d counters=%d trips=%d plate=%d divider=%d reached=[%s] fps mean=%.0f min=%.0f"),
			RealClock, *StaticEnum<EFightState>()->GetNameStringByValue((int64)State), Round + 1, Boss ? Boss->HP : 0.f, PlayerHits, BossHitsOnPlayer, Dodges, Perfects, Catches, CarsThrown, Boss ? Boss->NThrow : 0, PropsSmashed, Downs,
			Rescues, Tethers, Counters, Trips, Boss ? Boss->PlateCracks : 0, DividersBroken,
			*FString::Join(Reached, TEXT(", ")), FpsN ? FpsSum / FpsN : 0.f, FpsMin);
		if (MsN) UE_LOG(LogTemp, Display, TEXT("SB_PERF frames=%d mean game=%.1fms render=%.1fms gpu=%.1fms hitches(>50ms)=%d"), MsN, GameMs / MsN, RenderMs / MsN, GpuMs / MsN, Hitches);
		if (Boss && Boss->FightT > 1.f)
			UE_LOG(LogTemp, Display, TEXT("SB_FIGHT design fightTime=%.0fs helpless=%.1f%% attacksPerMin=%.1f punches=%d slams=%d charges=%d throws=%d leaps=%d taunts=%d"),
				Boss->FightT, 100.f * Boss->HelplessT / Boss->FightT, (Boss->NPunch + Boss->NSlam + Boss->NCharge + Boss->NThrow + Boss->NLeap) * 60.f / Boss->FightT,
				Boss->NPunch, Boss->NSlam, Boss->NCharge, Boss->NThrow, Boss->NLeap, Boss->NTaunt);
		if (Boss)
			UE_LOG(LogTemp, Display, TEXT("SB_ROAD summary rampage=%d/%d fight=%d/%d charges=%d/%d total=%d/%d"), RoadRampageOn, RoadRampageN, RoadFightOn, RoadFightN, RoadChargeOn, RoadChargeN, RoadOn, RoadN);
		if (Boss)
		{
			FString St, Fs;
			for (int32 i = 0; i <= (int32)EBrute::Defeated; ++i) if (Boss->StateSec[i] > 0.5f) St += FString::Printf(TEXT("%s=%.0f "), *StaticEnum<EBrute>()->GetNameStringByValue(i), Boss->StateSec[i]);
			for (int32 i = 0; i <= (int32)EFightState::Done; ++i) if (FsSec[i] > 0.5f) Fs += FString::Printf(TEXT("%s=%.0f "), *StaticEnum<EFightState>()->GetNameStringByValue(i), FsSec[i]);
			UE_LOG(LogTemp, Display, TEXT("SB_FIGHT where states[%s] fight[%s] chase near=%.0f mid=%.0f far=%.0f high=%.0f think=%d idle=%d budget=%.2f airOutsideLeap=%.1fs slowedReal=%.1fs carsThrown=%d"), *St, *Fs,
				Boss->DistSec[0], Boss->DistSec[1], Boss->DistSec[2], Boss->DistSec[3], Boss->ThinkN, Boss->ThinkIdle, Boss->Budget, Boss->AirT, SlowedReal, CarsThrown);
		}
		QuitAfter = 0.f;
		FGenericPlatformMisc::RequestExit(false);
	}
}

void ABruteFight::AutoPilot(float RealDt)
{
	// -BossTest: walks Spider-Man to the fight and plays it: closes in, attacks, dodges on spider-sense, catches cars
	ASpiderCharacter* S = Spidey();
	if (!S || !Boss) { if (S) S->bFightMove = false; return; }
	PilotT += RealDt;
	const FVector P = S->GetActorLocation(), B = Boss->GetActorLocation();
	const float D = FVector::Dist2D(P, B);
	const bool bActive = State == EFightState::Rampage || State == EFightState::Fight || State == EFightState::Travel;
	if (!bActive) { S->bFightMove = false; return; }
	if (APlayerController* PC = Cast<APlayerController>(S->GetController()))
		PC->SetControlRotation(FRotator(-6.f, (B - P).Rotation().Yaw, 0.f));
	S->bFightMove = true;
	if (S->GetSpiderMovement()->IsOnWall() || S->GetSpiderMovement()->IsPerched()) { S->GetSpiderMovement()->bJumpPressed = true; return; }   // pushed into a facade: jump off, don't crawl it
	// rampage: he only heads over once his sense goes off, and stops short so the entry can play
	S->FightMove = FVector2D(0.f, State == EFightState::Rampage ? (bSensed && D > 1500.f ? 1.f : 0.f) : D > 380.f ? 1.f : 0.f);
	// stuck behind something or the fight moved on (a roof): the pilot catches up
	if ((State == EFightState::Rampage && T > 9.f && D > 2500.f) || (State == EFightState::Fight && (D > 5000.f || B.Z - P.Z > 700.f)))
	{
		const FVector To = B - Boss->GetActorForwardVector() * -900.f + FVector(0, 0, 200.f);
		if (FMath::Fmod(PilotT, 3.f) < RealDt && S->GetSpiderMovement()->IsMovingOnGround()) S->SetActorLocation(To, false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (State == EFightState::Rampage) return;
	if (Caught.IsValid()) { if (CatchT < 0.5f) { if (Rescues * 2 < Catches) PlayerWeb(); else PlayerAttack(); } return; }
	const EBrute BS = Boss->GetState();
	const bool bReach = D < 900.f || BS == EBrute::ChargeWind || BS == EBrute::Charge || BS == EBrute::LeapWind || BS == EBrute::Leap;
	if (SenseT > 0.f && SenseT < 0.35f && DodgeCd <= 0.f && bReach) { PlayerDodge(); return; }
	if (CounterT > 0.f && AttackCd <= 0.f) { PlayerAttack(); return; }
	if (Boss->GetState() == EBrute::Charge && WebCd <= 0.f && D < 2500.f && FMath::FRand() < 0.1f) { PlayerWeb(); return; }
	for (AFlungProp* F : Flying)
		if (IsValid(F) && F->bCar && F->Thrower == 1 && !F->bHeld && !F->bRest && FVector::Dist(F->Centre(), P) < 2500.f) { PlayerWeb(); return; }
	if (State != EFightState::Fight) return;
	if (Boss->IsVulnerable() && Boss->PlateCracks < 2 && WebCd <= 0.f && FMath::FRand() < 0.05f) { PlayerWeb(); return; }
	if (D < 430.f && AttackCd <= 0.f) { PlayerAttack(); return; }
	if (D > 800.f && D < 2400.f && AttackCd <= 0.f && FMath::FRand() < 0.03f) { PlayerAttack(); return; }
	if (FMath::Fmod(PilotT, 8.f) < RealDt && WebCd <= 0.f) PlayerWeb();
}

// ------------------------------------------------------------------ the HUD: white and red, clean
void ABruteFight::DrawHUD(AHUD* H, UCanvas* C)
{
	if (!H || !C || State == EFightState::Calm) return;
	const float W = C->ClipX, Hh = C->ClipY, K = Hh / 1080.f;
	UFont* Big = GEngine->GetLargeFont();
	UFont* Med = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	const FLinearColor White(1.f, 1.f, 1.f), Red(0.86f, 0.07f, 0.07f), Shade(0.f, 0.f, 0.f, 0.45f);
	auto Centered = [&](const FString& Tx, float Y, UFont* F, float Sc, FLinearColor Col)
	{
		float Tw, Th; H->GetTextSize(Tx, Tw, Th, F, Sc);
		H->DrawText(Tx, FLinearColor(0, 0, 0, Col.A * 0.6f), (W - Tw) * 0.5f + 2.f, Y + 2.f, F, Sc);
		H->DrawText(Tx, Col, (W - Tw) * 0.5f, Y, F, Sc);
		return Tw;
	};
	if (HitFlash > 0.f) H->DrawRect(FLinearColor(0.7f, 0.f, 0.f, 0.2f * HitFlash), 0.f, 0.f, W, Hh);
	if (Letterbox > 0.01f)
	{
		const float Bh = Letterbox * Hh * 0.1f;
		H->DrawRect(FLinearColor::Black, 0.f, 0.f, W, Bh);
		H->DrawRect(FLinearColor::Black, 0.f, Hh - Bh, W, Bh);
	}
	ASpiderCharacter* S = Spidey();
	const bool bBars = State == EFightState::Fight || State == EFightState::Travel || State == EFightState::Down || State == EFightState::Finale;
	if (Boss && bBars && Letterbox < 0.5f)
	{   // his bar: top centre, a white trail behind the red, ticks where he runs to the next part of the city
		const float X0 = W * 0.3f, Bw = W * 0.4f, Y = 46.f * K, Bh = 9.f * K;
		H->DrawText(TEXT("RHINO"), White, X0, Y - 26.f * K, Med, 1.05f * K);
		const FString R;   // one street, no rounds
		float Tw, Th; H->GetTextSize(R, Tw, Th, Small, 1.1f * K);
		H->DrawText(R, FLinearColor(1, 1, 1, 0.75f), X0 + Bw - Tw, Y - 20.f * K, Small, 1.1f * K);
		H->DrawRect(Shade, X0 - 2.f, Y - 2.f, Bw + 4.f, Bh + 4.f);
		H->DrawRect(FLinearColor(1, 1, 1, 0.55f), X0, Y, Bw * FMath::Clamp(BossBarTrail, 0.f, 1.f), Bh);
		H->DrawRect(Red, X0, Y, Bw * FMath::Clamp(Boss->HP / Boss->MaxHP, 0.f, 1.f), Bh);
		for (float F : { 0.8f, 0.6f, 0.4f, 0.2f }) H->DrawRect(White, X0 + Bw * F - 1.f, Y - 3.f * K, 2.f, Bh + 6.f * K);
		if (Boss->IsVulnerable()) Centered(TEXT("DAZED"), Y + 16.f * K, Small, 1.2f * K, FLinearColor(1.f, 0.85f, 0.2f, 0.6f + 0.4f * FMath::Sin(RealClock * 10.f)));
	}
	if (S && bBars && Letterbox < 0.5f)
	{   // his health: bottom left
		const float X0 = 44.f * K, Y = Hh - 64.f * K, Bw = 300.f * K, Bh = 8.f * K;
		H->DrawRect(Shade, X0 - 2.f, Y - 2.f, Bw + 4.f, Bh + 4.f);
		H->DrawRect(PlayerHP < 30.f ? Red : White, X0, Y, Bw * PlayerHP / 100.f, Bh);
		H->DrawText(TEXT("HEALTH"), FLinearColor(1, 1, 1, 0.8f), X0, Y - 22.f * K, Small, 1.1f * K);
		if (FocusT > 0.f) H->DrawText(FString::Printf(TEXT("FOCUS   %.1f"), FocusT), Red, X0, Y + 14.f * K, Small, 1.2f * K);
	}
	if (Boss && S && (State == EFightState::Rampage || bBars) && Letterbox < 0.5f && Boss->GetState() != EBrute::Defeated)
	{   // where he is: over his head on screen, a marker on the screen edge when he is not
		const FVector Pr = H->Project(Boss->Head() + FVector(0, 0, 120.f), false);
		const float Dm = FVector::Dist(S->GetActorLocation(), Boss->GetActorLocation()) / 100.f;
		const float M = 60.f * K;
		const bool bOn = Pr.Z > 0.f && Pr.X > M && Pr.X < W - M && Pr.Y > M && Pr.Y < Hh - M;
		FVector2D At(Pr.X, Pr.Y);
		if (!bOn)
		{
			FVector2D Dir(Pr.X - W * 0.5f, Pr.Y - Hh * 0.5f);
			if (Pr.Z <= 0.f) Dir = -Dir;
			if (Dir.IsNearlyZero()) Dir = FVector2D(0.f, 1.f);
			Dir.Normalize();
			const float Sx = (W * 0.5f - M) / FMath::Max(FMath::Abs(Dir.X), 1e-3f), Sy = (Hh * 0.5f - M) / FMath::Max(FMath::Abs(Dir.Y), 1e-3f);
			At = FVector2D(W * 0.5f, Hh * 0.5f) + Dir * FMath::Min(Sx, Sy);
		}
		if (!bOn || Dm > 15.f)
		{
			const float R = 11.f * K;
			H->DrawLine(At.X, At.Y - R, At.X + R, At.Y, Red, 3.f);
			H->DrawLine(At.X + R, At.Y, At.X, At.Y + R, Red, 3.f);
			H->DrawLine(At.X, At.Y + R, At.X - R, At.Y, Red, 3.f);
			H->DrawLine(At.X - R, At.Y, At.X, At.Y - R, Red, 3.f);
			const FString Ds = FString::Printf(TEXT("%.0f m"), Dm);
			float Tw, Th; H->GetTextSize(Ds, Tw, Th, Small, 1.1f * K);
			H->DrawText(Ds, White, At.X - Tw * 0.5f, At.Y + R + 4.f * K, Small, 1.1f * K);
		}
	}
	if (S && Boss && State == EFightState::Fight && Letterbox < 0.5f)
	{   // aim lines: a dashed red line from what he is holding or has thrown to where it will come down, a ring there
		const FVector Me = S->GetActorLocation() - FVector(0.f, 0.f, 85.f);
		auto Aim = [&](const FVector& From, float Alpha)
		{
			const FVector A = H->Project(From, false), B = H->Project(Me, false);
			if (A.Z <= 0.f || B.Z <= 0.f) return;
			for (int32 k = 0; k < 14; k += 2)
			{
				const float U0 = k / 14.f, U1 = (k + 1) / 14.f;
				H->DrawLine(FMath::Lerp(A.X, B.X, U0), FMath::Lerp(A.Y, B.Y, U0), FMath::Lerp(A.X, B.X, U1), FMath::Lerp(A.Y, B.Y, U1), Red.CopyWithNewOpacity(Alpha), 2.f);
			}
			FVector2D Prev(0.f, 0.f);
			for (int32 k = 0; k <= 12; ++k)
			{
				const float Ang = k * PI / 6.f;
				const FVector Q = H->Project(Me + FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f) * 160.f, false);
				const FVector2D Pt(Q.X, Q.Y);
				if (k) H->DrawLine(Prev.X, Prev.Y, Pt.X, Pt.Y, Red.CopyWithNewOpacity(Alpha), 2.f);
				Prev = Pt;
			}
		};
		const EBrute BS = Boss->GetState();
		if (AFlungProp* Hd = Boss->GetHeld()) if (BS == EBrute::Hold || BS == EBrute::Throw) Aim(Hd->Centre(), 0.55f + 0.4f * FMath::Sin(RealClock * 14.f));
		for (AFlungProp* F : Flying)
			if (IsValid(F) && F->bCar && F->Thrower == 1 && !F->bHeld && !F->bRest && FVector::DotProduct(F->V, Me - F->Centre()) > 0.f) Aim(F->Centre(), 0.9f);
	}
	if (S && SenseT > 0.f && State == EFightState::Fight)
	{   // spider-sense: jagged lines round his head
		const FVector Pr = H->Project(S->GetActorLocation() + FVector(0, 0, 85.f), false);
		if (Pr.Z > 0.f)
		{
			const float Alpha = FMath::Clamp(1.f - SenseT / FMath::Max(SenseLead, 0.01f), 0.25f, 1.f);
			for (int32 k = 0; k < 8; ++k)
			{
				const float A = FMath::DegreesToRadians(k * 45.f + 22.5f + FMath::Sin(RealClock * 30.f + k) * 4.f);
				const FVector2D Dir(FMath::Cos(A), FMath::Sin(A)), Perp(-Dir.Y, Dir.X);
				const FVector2D O(Pr.X, Pr.Y);
				const FVector2D P0 = O + Dir * 30.f * K, P1 = O + Dir * 42.f * K + Perp * 7.f * K, P2 = O + Dir * 56.f * K;
				const FLinearColor Col = (k % 2 ? Red : White).CopyWithNewOpacity(Alpha);
				H->DrawLine(P0.X, P0.Y, P1.X, P1.Y, Col, 2.f);
				H->DrawLine(P1.X, P1.Y, P2.X, P2.Y, Col, 2.f);
			}
		}
	}
	if (BannerDur > 0.f && BannerT < BannerDur)
	{
		const float A = FMath::Min(FMath::Clamp(BannerT / 0.25f, 0.f, 1.f), FMath::Clamp((BannerDur - BannerT) / 0.5f, 0.f, 1.f));
		const float Y = Hh * 0.27f;
		const float Tw = Centered(BTitle, Y, Big, 2.6f * K, White.CopyWithNewOpacity(A));
		const float Rule = Tw * 0.55f * FMath::Clamp(BannerT / 0.5f, 0.f, 1.f);
		H->DrawRect(Red.CopyWithNewOpacity(A), (W - Rule) * 0.5f, Y + 66.f * K, Rule, 3.f * K);
		if (!BSub.IsEmpty()) Centered(BSub, Y + 78.f * K, Med, 1.25f * K, FLinearColor(1, 1, 1, 0.85f * A));
	}
	if (HintT > 0.f && !Hint.IsEmpty())
		Centered(Hint, Hh * (Letterbox > 0.5f ? 0.8f : 0.86f), Med, 1.05f * K, FLinearColor(1, 1, 1, FMath::Min(1.f, HintT) * 0.9f));
}
