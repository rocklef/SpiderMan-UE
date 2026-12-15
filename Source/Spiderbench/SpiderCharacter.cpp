#include "SpiderCharacter.h"
#include "BruteFight.h"
#include "SpiderMovementComponent.h"
#include "SpiderAnimInstance.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "SpiderBones.h"
#include "Components/SplineMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Engine/StaticMesh.h"
#include "Animation/AnimSequence.h"
#include "Materials/MaterialInterface.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"

namespace
{
	constexpr float M = 100.f;
}

ASpiderCharacter::ASpiderCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<USpiderMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(36.f, 90.f);   // traversal.js R = 0.36, HEIGHT = 1.8
	bUseControllerRotationPitch = bUseControllerRotationYaw = bUseControllerRotationRoll = false;

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 340.f;
	CameraBoom->SocketOffset = FVector(0.f, 0.f, 50.f);
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bEnableCameraLag = true;
	CameraBoom->CameraLagSpeed = 10.f;
	CameraBoom->CameraLagMaxDistance = 60.f;   // at swing speed a long lag left him tiny far ahead of the camera
	CameraBoom->ProbeSize = 28.f;   // a fatter probe keeps the camera out of facades

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;
	FollowCamera->SetFieldOfView(90.f);
	// a light speed streak, not a smear of the whole street
	FollowCamera->PostProcessSettings.bOverride_MotionBlurAmount = true;
	FollowCamera->PostProcessSettings.MotionBlurAmount = 0.22f;
	FollowCamera->PostProcessSettings.bOverride_MotionBlurMax = true;
	FollowCamera->PostProcessSettings.MotionBlurMax = 2.f;
	// sunlit facade next to a shaded canyon: compress highlights and shadows locally so diving into the shade does not
	// blow the sunlit suit out to white, and keep bloom off the web
	FollowCamera->PostProcessSettings.bOverride_LocalExposureHighlightContrastScale = true;
	FollowCamera->PostProcessSettings.LocalExposureHighlightContrastScale = 0.4f;   // sunlit patches next to shade no longer blow the suit out
	FollowCamera->PostProcessSettings.bOverride_LocalExposureShadowContrastScale = true;
	FollowCamera->PostProcessSettings.LocalExposureShadowContrastScale = 0.75f;
	FollowCamera->PostProcessSettings.bOverride_BloomIntensity = true;
	FollowCamera->PostProcessSettings.BloomIntensity = 0.3f;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ShapeMat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> WebMat(TEXT("/Game/FX/M_Web.M_Web"));   // Tools/make_web_material.py

	WebLine = CreateDefaultSubobject<USplineMeshComponent>(TEXT("WebLine"));
	WebLine->SetMobility(EComponentMobility::Movable);
	WebLine->SetForwardAxis(ESplineMeshAxis::Z);
	WebLine->SetupAttachment(RootComponent);
	WebLine->SetUsingAbsoluteLocation(true);
	WebLine->SetUsingAbsoluteRotation(true);
	WebLine->SetUsingAbsoluteScale(true);
	WebLine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WebLine->SetCastShadow(false);
	WebLine->SetVisibility(false);
	if (Cylinder.Succeeded()) WebLine->SetStaticMesh(Cylinder.Object);
	if (WebMat.Succeeded()) WebLine->SetMaterial(0, WebMat.Object); else if (ShapeMat.Succeeded()) WebLine->SetMaterial(0, ShapeMat.Object);

	WebLineLeft = CreateDefaultSubobject<USplineMeshComponent>(TEXT("WebLineLeft"));
	WebLineLeft->SetMobility(EComponentMobility::Movable);
	WebLineLeft->SetForwardAxis(ESplineMeshAxis::Z);
	WebLineLeft->SetupAttachment(RootComponent);
	WebLineLeft->SetUsingAbsoluteLocation(true);
	WebLineLeft->SetUsingAbsoluteRotation(true);
	WebLineLeft->SetUsingAbsoluteScale(true);
	WebLineLeft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WebLineLeft->SetCastShadow(false);
	WebLineLeft->SetVisibility(false);
	if (Cylinder.Succeeded()) WebLineLeft->SetStaticMesh(Cylinder.Object);
	if (WebMat.Succeeded()) WebLineLeft->SetMaterial(0, WebMat.Object); else if (ShapeMat.Succeeded()) WebLineLeft->SetMaterial(0, ShapeMat.Object);

	// shown until the Spider-Man skeletal mesh has been imported
	Placeholder = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Placeholder"));
	Placeholder->SetupAttachment(RootComponent);
	Placeholder->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Placeholder->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.8f));
	if (Cylinder.Succeeded()) Placeholder->SetStaticMesh(Cylinder.Object);

	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	for (const TCHAR* Name : { TEXT("Lenses"), TEXT("SuitWebLines") })
	{
		USkeletalMeshComponent* F = CreateDefaultSubobject<USkeletalMeshComponent>(Name);
		F->SetupAttachment(GetMesh());
		F->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Followers.Add(F);
	}
}

USpiderMovementComponent* ASpiderCharacter::GetSpiderMovement() const
{
	return Cast<USpiderMovementComponent>(GetCharacterMovement());
}

void ASpiderCharacter::BeginPlay()
{
	Super::BeginPlay();
	LoadCharacterAssets();
	BodyQuat = GetActorQuat();
	bAutoSwing = FParse::Param(FCommandLine::Get(), TEXT("AutoSwing"));
	FString ClipName;   // -AutoClip=<clip>: with -AutoStand, loop that clip, camera side-on (clip review)
	if (FParse::Value(FCommandLine::Get(), TEXT("AutoClip="), ClipName)) AutoClip = FName(*ClipName);
}

void ASpiderCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Telemetry.Summary();
	Super::EndPlay(EndPlayReason);
}

void ASpiderCharacter::TickAutoSwing(float DeltaTime)
{
	// test pilot (-AutoSwing): runs up the avenue chaining webs — hold through the bottom, let go past the rise
	USpiderMovementComponent* SM = GetSpiderMovement();
	MoveAxis = FVector2D(0.f, 1.f);
	if (SM->IsOnWall() && FParse::Param(FCommandLine::Get(), TEXT("AutoCling"))) MoveAxis = FVector2D::ZeroVector;   // -AutoCling: on a wall, let go of the stick (cling pose test)
	AutoT += DeltaTime;
	if (AutoT <= DeltaTime + 1e-4f)
	{
		FParse::Value(FCommandLine::Get(), TEXT("AutoHeading="), AutoHeading);   // -AutoHeading=<deg>: start heading (e.g. into a building)
		if (FParse::Param(FCommandLine::Get(), TEXT("AutoWall")))
		{   // -AutoWall: head for the nearest real facade (solid at 1 m and 10 m up) to test the wall run
			float BestD = 1e9f;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(AutoWall), false, this);
			for (int32 I = 0; I < 24; ++I)
			{
				const FVector D = FRotator(0.f, I * 15.f, 0.f).Vector();
				const FVector O = GetActorLocation();
				FHitResult A, B;
				if (!GetWorld()->LineTraceSingleByChannel(A, O, O + D * 4000.f, ECC_Visibility, Q) || FMath::Abs(A.ImpactNormal.Z) > 0.3f) continue;
				const FVector O2 = O + FVector(0.f, 0.f, 1000.f);
				if (!GetWorld()->LineTraceSingleByChannel(B, O2, O2 + D * 4000.f, ECC_Visibility, Q) || B.Distance > A.Distance + 150.f) continue;
				bool bWide = true;   // a facade, not a lamp post: the same plane 1.5 m to either side
				for (float Side : { -150.f, 150.f })
				{
					FHitResult C;
					const FVector O3 = O + FVector(-D.Y, D.X, 0.f) * Side;
					if (!GetWorld()->LineTraceSingleByChannel(C, O3, O3 + D * 4000.f, ECC_Visibility, Q) || (C.ImpactNormal | A.ImpactNormal) < 0.9f || FMath::Abs(C.Distance - A.Distance) > 200.f) bWide = false;
				}
				if (!bWide) continue;
				if (A.Distance < BestD) { BestD = A.Distance; AutoHeading = I * 15.f; }
			}
			if (Controller) Controller->SetControlRotation(FRotator(-18.f, AutoHeading, 0.f));
			UE_LOG(LogTemp, Display, TEXT("SB_AUTO wall heading=%.0f dist=%.1f"), AutoHeading, BestD / M);
		}
		float Sx = 0.f, Sy = 0.f;   // -AutoX=<m> -AutoY=<m>: start on the street there
		if (FParse::Value(FCommandLine::Get(), TEXT("AutoX="), Sx) && FParse::Value(FCommandLine::Get(), TEXT("AutoY="), Sy))
		{
			SetActorLocation(FVector(Sx * M, Sy * M, GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			if (Controller) Controller->SetControlRotation(FRotator(-18.f, AutoHeading, 0.f));
		}
	}
	const bool bRunOnly = FParse::Param(FCommandLine::Get(), TEXT("AutoRun"));   // -AutoRun: just run, no webs
	// -AutoJump (with -AutoRun): a running jump every 2.5 s
	if (bRunOnly && FParse::Param(FCommandLine::Get(), TEXT("AutoJump")) && SM->IsMovingOnGround()
		&& FMath::FloorToInt((AutoT - DeltaTime) / 2.5f) != FMath::FloorToInt(AutoT / 2.5f)) Jump();
	else if (bRunOnly && !SM->IsMovingOnGround()) StopJumping();   // a tap, not a held button
	if (FParse::Param(FCommandLine::Get(), TEXT("AutoStand")))
	{
		if (FMath::FloorToInt(AutoT - DeltaTime) != FMath::FloorToInt(AutoT))
		{   // where the feet really are vs the floor (floating check)
			FHitResult Fl;
			FCollisionQueryParams Q(SCENE_QUERY_STAT(FeetCheck), false, this);
			GetWorld()->LineTraceSingleByChannel(Fl, GetActorLocation(), GetActorLocation() - FVector(0, 0, 500), ECC_Visibility, Q);
			const FReferenceSkeleton& Ref = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton();
			UE_LOG(LogTemp, Display, TEXT("SB_FEET floor=%.1f actor=%.1f half=%.1f mesh=%.1f meshrel=%s scale=%.2f pelvis=%.1f ballL=%.1f footL=%.1f"),
				Fl.ImpactPoint.Z, GetActorLocation().Z, GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), GetMesh()->GetComponentLocation().Z,
				*GetMesh()->GetRelativeLocation().ToCompactString(), GetMesh()->GetComponentScale().Z,
				GetMesh()->GetBoneLocation(SpiderBones::Resolve(Ref, TEXT("hips"))).Z, GetMesh()->GetBoneLocation(SpiderBones::Resolve(Ref, TEXT("toe_L"))).Z,
				GetMesh()->GetBoneLocation(SpiderBones::Resolve(Ref, TEXT("foot_L"))).Z);
			const TArray<FTransform>& CSp = GetMesh()->GetComponentSpaceTransforms();
			for (int32 Bi = 0; Bi < FMath::Min(3, CSp.Num()); ++Bi)
				UE_LOG(LogTemp, Display, TEXT("SB_BONECS %s cs=%s"), *Ref.GetBoneName(Bi).ToString(), *CSp[Bi].GetTranslation().ToCompactString());
			UE_LOG(LogTemp, Display, TEXT("SB_COMP rot=%s world=%s"), *GetMesh()->GetComponentRotation().ToCompactString(), *GetMesh()->GetComponentTransform().ToString());
			const TArray<FTransform>& Local = GetMesh()->GetBoneSpaceTransforms();
			for (int32 Bi = 0; Bi < FMath::Min(3, Local.Num()); ++Bi)
				UE_LOG(LogTemp, Display, TEXT("SB_BONE %s local t=%s r=%s | mesh-ref t=%s r=%s"), *Ref.GetBoneName(Bi).ToString(),
					*Local[Bi].GetTranslation().ToCompactString(), *Local[Bi].Rotator().ToCompactString(),
					*Ref.GetRefBonePose()[Bi].GetTranslation().ToCompactString(), *Ref.GetRefBonePose()[Bi].Rotator().ToCompactString());
		}   // -AutoStand: stand still, the camera circles him (pose check from every side)
		MoveAxis = FVector2D::ZeroVector;
		SM->bSwingHeld = false;
		if (Controller) Controller->SetControlRotation(FRotator(-8.f, AutoClip.IsNone() && !FParse::Param(FCommandLine::Get(), TEXT("AutoDrop")) ? AutoT * 45.f : GetActorRotation().Yaw + 90.f, 0.f));
		// -AutoDrop: at 3 s he is lifted 20 m and falls straight down (hard landing test)
		if (FParse::Param(FCommandLine::Get(), TEXT("AutoDrop")) && AutoT - DeltaTime < 3.f && AutoT >= 3.f)
			SetActorLocation(GetActorLocation() + FVector(0.f, 0.f, 2000.f), false, nullptr, ETeleportType::TeleportPhysics);
		bAutoZipOnly = true;
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("AutoZip")))
	{   // -AutoZip: stand, sweep the view slowly, zip to the highlighted point every 3 s (zip / perch test)
		MoveAxis = FVector2D::ZeroVector;
		SM->bSwingHeld = false;
		if (Controller)
		{
			FRotator R = Controller->GetControlRotation();
			R.Yaw += 22.f * DeltaTime; R.Pitch = 6.f;
			Controller->SetControlRotation(R);
		}
		ZipTestT += DeltaTime;
		if (ZipTestT > 3.f && !SM->IsZipping() && SM->GetZipTarget()) { ZipTestT = 0.f; SM->TryStartZip(); }
		bAutoZipOnly = true;
	}
	float RunSpeed = 0.f;   // -AutoRunSpeed=<m/s>: lift the ground speed cap for the test (sprint)
	if (bRunOnly && FParse::Value(FCommandLine::Get(), TEXT("AutoRunSpeed="), RunSpeed)) SM->MaxWalkSpeed = RunSpeed * M;
	// turn round at the north / south ends of the greybox so a long run stays over the city
	const float X = GetActorLocation().X / M;
	if (X > 520.f) AutoHeading = 180.f; else if (X < -520.f) AutoHeading = 0.f;
	if (Controller && !bAutoZipOnly)
	{
		FRotator R = Controller->GetControlRotation();
		R.Yaw = FMath::FixedTurn(R.Yaw, AutoHeading, 60.f * DeltaTime);
		R.Pitch = -18.f;
		Controller->SetControlRotation(R);
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("AutoClimb")) && SM->IsOnWall()) { SM->bSwingHeld = false; MoveAxis = FVector2D(0.f, 1.f); }   // -AutoClimb: climb hand over hand
	else if (SM->IsOnWall() && !SM->GetWall().bAuto && SM->GetWall().T > 0.35f) { SM->bJumpPressed = true; }   // a cling: kick off, keep swinging
	else if (bAutoZipOnly) { }
	else if (bRunOnly) { SM->bSwingHeld = false; }
	else if (SM->IsSwinging())
	{
		const FSpiderSwing& S = SM->GetSwing();
		if ((S.Angle > 0.55f && S.T > 0.6f) || S.T > 2.5f) SM->bSwingHeld = false;
	}
	else if (!SM->bSwingHeld && (SM->IsMovingOnGround() || GetVelocity().Z < 0.f)
		&& (SM->GetHeightAboveFloorM() < 30.f || SM->IsMovingOnGround() || GetVelocity().Z < -28.f * M)   // high up: dive back into the canyon before the next web
		&& (!FParse::Param(FCommandLine::Get(), TEXT("AutoAirTime")) || SM->GetTimeSinceRelease() > 1.4f))   // -AutoAirTime: fly 1.4 s between webs (flips / dive test)
	{
		SM->bSwingHeld = SM->bSwingPressed = true;
	}
	else if (SM->bSwingHeld && SM->IsMovingOnGround())
	{   // landed still holding: let go so the next frame presses again (a player re-taps on the street)
		SM->bSwingHeld = false;
	}
	AutoLogT += DeltaTime;
	AutoFrames++;
	if (AutoLogT >= 0.5f)
	{
		UE_LOG(LogTemp, Display, TEXT("SB_AUTO t=%.1f fps=%.0f mode=%s speed=%.1f height=%.1f chain=%d pos=(%.0f,%.0f,%.0f)"),
			AutoT, AutoFrames / AutoLogT,
			SM->IsSwinging() ? TEXT("swing") : SM->IsZipping() ? TEXT("zip") : SM->IsOnWall() ? TEXT("wall") : SM->IsPerched() ? TEXT("perch") : SM->IsFalling() ? TEXT("air") : TEXT("ground"),
			GetVelocity().Size() / M, SM->GetHeightAboveFloorM(), SM->GetChain(),
			GetActorLocation().X / M, GetActorLocation().Y / M, GetActorLocation().Z / M);
		{   // camera check: where the camera and the visible body (pelvis) are relative to the capsule
			const FReferenceSkeleton& Ref = GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton();
			const FVector Pel = GetMesh()->GetBoneLocation(SpiderBones::Resolve(Ref, TEXT("hips")));
			UE_LOG(LogTemp, Display, TEXT("SB_CAM cam-actor=%.1fm pelvis-actor=%.1fm arm=%.0f boomlen=%.0f fov=%.0f lagmax=%.0f"),
				FVector::Dist(FollowCamera->GetComponentLocation(), GetActorLocation()) / M, FVector::Dist(Pel, GetActorLocation()) / M,
				CameraBoom->TargetArmLength, FVector::Dist(CameraBoom->GetComponentLocation(), FollowCamera->GetComponentLocation()), FollowCamera->FieldOfView, CameraBoom->CameraLagMaxDistance);
		}
		AutoLogT = 0.f; AutoFrames = 0;
	}
	// -AutoShots: a screenshot every 3 s, or -AutoShotEvery=<s> (Saved/Screenshots); -AutoQuit=<s>: exit after that many seconds
	float Every = 3.f;
	FParse::Value(FCommandLine::Get(), TEXT("AutoShotEvery="), Every);
	Every = FMath::Max(Every, 0.1f);
	if (FParse::Param(FCommandLine::Get(), TEXT("AutoShots")) && FMath::FloorToInt((AutoT - DeltaTime) / Every) != FMath::FloorToInt(AutoT / Every))
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("autoswing_%03d"), FMath::FloorToInt(AutoT / Every)), false, false);
	float QuitAfter = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("AutoQuit="), QuitAfter) && AutoT > QuitAfter)
	{
		Telemetry.Summary();
		FGenericPlatformMisc::RequestExit(false);
	}
}

void ASpiderCharacter::LoadCharacterAssets()
{
	IAssetRegistry& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	TArray<FAssetData> Assets;
	// the Brand New Day suit ("Spider-Man Brand New Day" by Eskze, Sketchfab, CC-BY-4.0; Tools/import_bnd.py) when it is
	// imported, unless -OldSuit asks for the previous one
	// newest first: the Mixamo-rigged suit (SpiderMan_Mixamo_Animation_Test.blend, Tools/import_mx.py), then the Brand New
	// Day import; -BNDSuit / -OldSuit pick the earlier ones
	// the SpiderMan Traversal Project's own model and animations (content in /Game/Character, UE4-mannequin skeleton, played
	// natively — no retarget) unless -MXSuit asks for the Mixamo suit; -TrModel=<OldSchool|SpideyMannequin|LeanSpiderMan>
	if (!FParse::Param(FCommandLine::Get(), TEXT("MXSuit")) && !FParse::Param(FCommandLine::Get(), TEXT("OldSuit")))
	{
		Registry.ScanPathsSynchronous({ TEXT("/Game/Character") }, true);
		TArray<FAssetData> Probe;
		Registry.GetAssetsByPath(FName(TEXT("/Game/Character/Meshes")), Probe, true);
		if (Probe.Num()) { CharacterContentPath = TEXT("/Game/Character"); bTraversal = true; }
	}
	if (!bTraversal && !FParse::Param(FCommandLine::Get(), TEXT("OldSuit")))
		for (const TCHAR* Path : { TEXT("/Game/Characters/MX"), TEXT("/Game/Characters/BND") })
		{
			if (FCString::Strcmp(Path, TEXT("/Game/Characters/MX")) == 0 && FParse::Param(FCommandLine::Get(), TEXT("BNDSuit"))) continue;
			Registry.ScanPathsSynchronous({ Path }, false);
			TArray<FAssetData> Probe;
			Registry.GetAssetsByPath(FName(Path), Probe, true);
			if (Probe.Num()) { CharacterContentPath = Path; break; }
		}
	// in a standalone (-game) run the registry is still scanning at BeginPlay: scan just this folder now
	Registry.ScanPathsSynchronous({ CharacterContentPath }, false);
	Registry.GetAssetsByPath(FName(*CharacterContentPath), Assets, true);
	// the abandoned Blender transfer of the traversal clips onto the MX suit (MX/Traversal) crashes on load: never load it
	Assets.RemoveAll([](const FAssetData& A) { return A.PackagePath.ToString().Contains(TEXT("/MX/Traversal")); });
	USkeletalMesh* SkelMesh = nullptr;
	TArray<USkeletalMesh*> Extra;
	for (const FAssetData& A : Assets)
	{
		if (A.AssetClassPath == USkeletalMesh::StaticClass()->GetClassPathName())
		{
			USkeletalMesh* SK = Cast<USkeletalMesh>(A.GetAsset());
			if (!SK) continue;
			if (A.AssetName == FName(TEXT("SpiderMan"))) SkelMesh = SK; else Extra.Add(SK);
		}
		else if (A.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName())
		{
			// clip key = the glTF animation name; Interchange prefixes it with the file name ("spidermanswing")
			FString Key = A.AssetName.ToString();
			int32 Us;
			if (Key.FindLastChar(TEXT('_'), Us)) Key = Key.Mid(Us + 1);
			if (Key.StartsWith(TEXT("spiderman"), ESearchCase::CaseSensitive)) Key.RightChopInline(9);
			if (UAnimSequence* Seq = Cast<UAnimSequence>(A.GetAsset())) Clips.Add(FName(*Key), Seq);
		}
	}
	if (bTraversal)
	{
		FString Want = TEXT("OldSchool");
		FParse::Value(FCommandLine::Get(), TEXT("TrModel="), Want);
		SkelMesh = nullptr;
		for (USkeletalMesh* SK : Extra) if (SK->GetName() == Want) SkelMesh = SK;
		if (!SkelMesh) for (USkeletalMesh* SK : Extra) if (SK->GetName() == TEXT("OldSchool")) SkelMesh = SK;
		Extra.Reset();   // the project's other models are not worn on top
		for (const FAssetData& A : Assets)
			if (A.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName())
			{   // key = the clip's folder path under Animation: "tr:WebSwinging/Swings/Straight/3_2"
				FString P = A.PackageName.ToString();
				P.RemoveFromStart(TEXT("/Game/Character/Animation/"));
				Clips.Add(FName(*(TEXT("tr:") + P)), Cast<UAnimSequence>(A.GetAsset()));
			}
#if WITH_EDITOR
		if (SkelMesh && SkelMesh->GetSkeleton())
		{   // this model's root bone carries a 2x scale in its rest pose (its geometry is built around it) while the clips were
			// authored at scale 1: the pelvis motion played as-is is doubled (he floated ~1 m up). "AnimationScaled" scales the
			// authored pelvis motion by this mesh's proportions (rest pelvis 50 cm here vs 100 cm on the authoring skeleton)
			USkeleton* Sk = SkelMesh->GetSkeleton();
			const int32 I = Sk->GetReferenceSkeleton().FindBoneIndex(FName(TEXT("pelvis")));
			if (I != INDEX_NONE) Sk->SetBoneTranslationRetargetingMode(I, EBoneTranslationRetargetingMode::AnimationScaled, false);
		}
#endif
		UE_LOG(LogTemp, Display, TEXT("SB_TR model %s, %d clips"), SkelMesh ? *SkelMesh->GetName() : TEXT("none"), Clips.Num());
	}
	if (!SkelMesh && Extra.Num()) SkelMesh = Extra.Pop();
	bPureMixamo = CharacterContentPath == TEXT("/Game/Characters/MX");
	if (bPureMixamo)
		for (const FAssetData& A : Assets)
			if (A.AssetClassPath == UAnimSequence::StaticClass()->GetClassPathName())
			{
				const FString N = A.AssetName.ToString();
				const FName Key = N.Contains(TEXT("Run_And_Swing")) ? FName(TEXT("mxRun")) : N.Contains(TEXT("Start_Swinging")) ? FName(TEXT("mxSwing"))
					: N.Contains(TEXT("MIXAMO___Jumping")) ? FName(TEXT("mxJump")) : NAME_None;
				if (!Key.IsNone()) Clips.Add(Key, Cast<UAnimSequence>(A.GetAsset()));
			}
	if (!SkelMesh) return;
	GetMesh()->SetSkeletalMeshAsset(SkelMesh);
	// the limb simulation (Physics Control) runs on the suit's physics asset
	for (const FAssetData& A : Assets)
		if (A.AssetClassPath == UPhysicsAsset::StaticClass()->GetClassPathName() && A.AssetName == FName(TEXT("SpiderMan_PhysicsAsset")))
			if (UPhysicsAsset* PA = Cast<UPhysicsAsset>(A.GetAsset()))
			{
				GetMesh()->SetPhysicsAsset(PA);
				FString Bodies;
				for (const USkeletalBodySetup* B : PA->SkeletalBodySetups) if (B) Bodies += B->BoneName.ToString() + TEXT(" ");
				UE_LOG(LogTemp, Display, TEXT("SB_RIG physics asset %s: %d bodies, %d constraints: %s"), *PA->GetName(), PA->SkeletalBodySetups.Num(), PA->ConstraintSetup.Num(), *Bodies);
			}
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->SetAnimInstanceClass(USpiderAnimInstance::StaticClass());
	for (int32 I = 0; I < Followers.Num(); ++I)
	{
		Followers[I]->SetSkeletalMeshAsset(I < Extra.Num() ? Extra[I] : nullptr);
		Followers[I]->SetLeaderPoseComponent(GetMesh());
		Followers[I]->SetCastShadow(false);
	}
	// hero character: stream the suit textures in up front (otherwise he swings the first seconds in an untextured white suit)
	GetMesh()->PrestreamTextures(10.f, true);
	for (USkeletalMeshComponent* F : Followers) F->PrestreamTextures(10.f, true);
	Placeholder->SetVisibility(false);
	if (USpiderAnimInstance* AI = Cast<USpiderAnimInstance>(GetMesh()->GetAnimInstance()))
	{
		// the browser animation set by default: its own clips, no limb physics. Extras stay available for comparison:
		// -LimbPhysics (Physics Control limbs), -Mocap (Epic Game Animation Sample ground set)
		AI->bPhysics = FParse::Param(FCommandLine::Get(), TEXT("LimbPhysics"));
		// animator.js LOCO: one phase-locked blend space, each clip fully in at its speed (m/s)
		// Epic's Game Animation Sample mocap (retargeted, Tools/retarget_gasp.py) when present, else the glTF clips.
		// He runs at superhero pace, so the sprint loop carries the 9.8 m/s run.
		TArray<FSpiderLocoClip> Loco;
		bGasp = FParse::Param(FCommandLine::Get(), TEXT("Mocap")) && Clip(TEXT("gaspRun")) != nullptr;
		using FL = TPair<const TCHAR*, float>;
		const TArray<FL> Set = bGasp
			? TArray<FL>{ FL(TEXT("gaspWalk"), 1.7f), FL(TEXT("gaspRun"), 5.5f), FL(TEXT("gaspSprint"), 10.f) }
			: TArray<FL>{ FL(TEXT("walk"), 1.6f), FL(TEXT("jog"), 4.5f), FL(TEXT("run"), 8.5f), FL(TEXT("sprint"), 14.f) };
		for (const FL& L : Set)
			if (UAnimSequence* Seq = Clip(L.Key)) { FSpiderLocoClip C; C.Seq = Seq; C.Threshold = L.Value; Loco.Add(C); }
		AI->SetLocoClips(Loco);
	}
}

// ------------------------------------------------------------------ input
void ASpiderCharacter::BuildInput()
{
	Mapping = NewObject<UInputMappingContext>(this);
	auto MakeAction = [this](EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(this);
		A->ValueType = Type;
		return A;
	};
	MoveAction = MakeAction(EInputActionValueType::Axis2D);
	LookAction = MakeAction(EInputActionValueType::Axis2D);
	JumpAction = MakeAction(EInputActionValueType::Boolean);
	SwingAction = MakeAction(EInputActionValueType::Boolean);
	ZipAction = MakeAction(EInputActionValueType::Boolean);
	AttackAction = MakeAction(EInputActionValueType::Boolean);
	WebStrikeAction = MakeAction(EInputActionValueType::Boolean);
	DodgeAction = MakeAction(EInputActionValueType::Boolean);
	BossAction = MakeAction(EInputActionValueType::Boolean);

	auto MapMove = [this](FKey Key, bool bSwizzle, bool bNegate)
	{
		FEnhancedActionKeyMapping& Map = Mapping->MapKey(MoveAction, Key);
		if (bSwizzle)
		{
			UInputModifierSwizzleAxis* Sw = NewObject<UInputModifierSwizzleAxis>(Mapping);
			Sw->Order = EInputAxisSwizzle::YXZ;
			Map.Modifiers.Add(Sw);
		}
		if (bNegate) Map.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
	};
	MapMove(EKeys::W, true, false);
	MapMove(EKeys::S, true, true);
	MapMove(EKeys::A, false, true);
	MapMove(EKeys::D, false, false);
	Mapping->MapKey(MoveAction, EKeys::Gamepad_Left2D);
	Mapping->MapKey(LookAction, EKeys::Mouse2D);
	Mapping->MapKey(LookAction, EKeys::Gamepad_Right2D);
	Mapping->MapKey(JumpAction, EKeys::SpaceBar);
	Mapping->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
	Mapping->MapKey(SwingAction, EKeys::RightMouseButton);
	Mapping->MapKey(SwingAction, EKeys::LeftShift);
	Mapping->MapKey(SwingAction, EKeys::Gamepad_RightTriggerAxis);
	Mapping->MapKey(ZipAction, EKeys::E);
	Mapping->MapKey(ZipAction, EKeys::MiddleMouseButton);
	Mapping->MapKey(ZipAction, EKeys::Gamepad_FaceButton_Top);
	// the boss fight: attack, web strike, dodge, and B to summon him / rematch
	Mapping->MapKey(AttackAction, EKeys::LeftMouseButton);
	Mapping->MapKey(AttackAction, EKeys::Gamepad_FaceButton_Left);
	Mapping->MapKey(WebStrikeAction, EKeys::F);
	Mapping->MapKey(WebStrikeAction, EKeys::Gamepad_RightShoulder);
	Mapping->MapKey(DodgeAction, EKeys::C);
	Mapping->MapKey(DodgeAction, EKeys::Gamepad_FaceButton_Right);
	Mapping->MapKey(BossAction, EKeys::B);
}

void ASpiderCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	if (!Mapping) BuildInput();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
			Sub->AddMappingContext(Mapping, 0);

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASpiderCharacter::OnMove);
		EIC->BindAction(MoveAction, ETriggerEvent::Completed, this, &ASpiderCharacter::OnMoveStop);
		EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASpiderCharacter::OnLook);
		EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ASpiderCharacter::OnJumpStart);
		EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ASpiderCharacter::OnJumpStop);
		EIC->BindAction(SwingAction, ETriggerEvent::Started, this, &ASpiderCharacter::OnSwingStart);
		EIC->BindAction(SwingAction, ETriggerEvent::Completed, this, &ASpiderCharacter::OnSwingStop);
		EIC->BindAction(ZipAction, ETriggerEvent::Started, this, &ASpiderCharacter::OnZipStart);
		EIC->BindAction(AttackAction, ETriggerEvent::Started, this, &ASpiderCharacter::OnAttack);
		EIC->BindAction(WebStrikeAction, ETriggerEvent::Started, this, &ASpiderCharacter::OnWebStrike);
		EIC->BindAction(DodgeAction, ETriggerEvent::Started, this, &ASpiderCharacter::OnDodge);
		EIC->BindAction(BossAction, ETriggerEvent::Started, this, &ASpiderCharacter::OnBoss);
	}
}

void ASpiderCharacter::OnMove(const FInputActionValue& Value) { MoveAxis = Value.Get<FVector2D>(); }
void ASpiderCharacter::OnAttack(const FInputActionValue& Value) { if (ABruteFight* F = ABruteFight::Get()) F->PlayerAttack(); }
void ASpiderCharacter::OnWebStrike(const FInputActionValue& Value) { if (ABruteFight* F = ABruteFight::Get()) F->PlayerWeb(); }
void ASpiderCharacter::OnDodge(const FInputActionValue& Value) { if (ABruteFight* F = ABruteFight::Get()) F->PlayerDodge(); }
void ASpiderCharacter::OnBoss(const FInputActionValue& Value) { if (ABruteFight* F = ABruteFight::Get()) F->Summon(); }

void ASpiderCharacter::PlayCombat(const TCHAR* Path, float Hold, float Rate, bool bLoop)
{
	CombatClip = FName(*FString::Printf(TEXT("tr:%s"), Path));
	CombatT = Hold; CombatRate = Rate; bCombatLoop = bLoop;
	if (!Clip(CombatClip)) UE_LOG(LogTemp, Warning, TEXT("SB_FIGHT no combat clip %s"), Path);
}
void ASpiderCharacter::OnMoveStop(const FInputActionValue& Value) { MoveAxis = FVector2D::ZeroVector; }

void ASpiderCharacter::OnLook(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (Axis.SizeSquared() > 1e-4f) LookIdleT = 0.f;
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(-Axis.Y);
}

void ASpiderCharacter::OnJumpStart(const FInputActionValue& Value)
{
	USpiderMovementComponent* SM = GetSpiderMovement();
	if (SM->IsSwinging() || SM->IsOnWall() || SM->IsZipping() || SM->IsPerched()) SM->bJumpPressed = true;
	else Jump();
}

void ASpiderCharacter::OnZipStart(const FInputActionValue& Value)
{
	if (USpiderMovementComponent* SM = GetSpiderMovement())
	{
		SM->TryStartZip();
	}
}

void ASpiderCharacter::OnJumpStop(const FInputActionValue& Value) { StopJumping(); }

void ASpiderCharacter::OnSwingStart(const FInputActionValue& Value)
{
	USpiderMovementComponent* SM = GetSpiderMovement();
	SM->bSwingHeld = true;
	SM->bSwingPressed = true;
}

void ASpiderCharacter::OnSwingStop(const FInputActionValue& Value) { GetSpiderMovement()->bSwingHeld = false; }

// ------------------------------------------------------------------ tick
void ASpiderCharacter::Tick(float DeltaTime)
{
	USpiderMovementComponent* SM = GetSpiderMovement();
	// last frame as rendered (mesh placed, spring arm settled, nothing moved yet): body vs capsule and vs camera
	if (FollowCamera) Telemetry.Smooth(GetMesh()->GetComponentLocation(), GetActorLocation(), FollowCamera->GetComponentLocation(), GetVelocity(), SM->IsSwinging());
	if (bAutoSwing) TickAutoSwing(DeltaTime);
	if (bFightMove) MoveAxis = FightMove;
	CombatT -= DeltaTime;
	ShakeTrauma = FMath::Max(0.f, ShakeTrauma - DeltaTime * 1.8f);
	const FRotator YawRot(0.f, GetControlRotation().Yaw, 0.f);
	const FVector Fwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	FVector In = Fwd * MoveAxis.Y + Right * MoveAxis.X;
	In = In.GetClampedToMaxSize(1.f);
	SM->MoveInput = In;
	SM->CameraForward = Fwd;
	if (FollowCamera)
	{   // zip targeting aims with the real view (pitch included)
		SM->AimOriginCm = FollowCamera->GetComponentLocation();
		SM->AimDir = FollowCamera->GetForwardVector();
	}
	if (!SM->IsSwinging() && !In.IsNearlyZero()) AddMovementInput(In.GetSafeNormal(), In.Size());
	SM->TickSpider(DeltaTime);

	Super::Tick(DeltaTime);
	static const bool bOldTick = FParse::Param(FCommandLine::Get(), TEXT("OldTick"));   // -OldTick: the old order (A/B test)
	if (!bOldTick && !SM->OnPostMove) SM->OnPostMove = [this](float Dt) { PostMoveUpdate(Dt); };
	// safety net: if the movement component did not tick last frame (disabled / paused), update the visuals here
	if (bOldTick || PostMoveFrame + 1 < GFrameCounter) PostMoveUpdate(DeltaTime);
}

void ASpiderCharacter::PostMoveUpdate(float DeltaTime)
{
	if (PostMoveFrame == GFrameCounter) return;
	PostMoveFrame = GFrameCounter;
	USpiderMovementComponent* SM = GetSpiderMovement();
	Telemetry.Tick(this, SM, DeltaTime);

	UpdateWeb(DeltaTime);
	UpdateBody(DeltaTime);
	UpdateCamera(DeltaTime);
	UpdateAnimation(DeltaTime);
	UpdateBodyRig(DeltaTime);

	if (GEngine)
	{
		const TCHAR* Mode = SM->IsSwinging() ? TEXT("SWING") : SM->IsOnWall() ? TEXT("WALL CLIMB") : SM->IsZipping() ? TEXT("WEB ZIP") : SM->IsFalling() ? TEXT("AIR") : TEXT("GROUND");
		GEngine->AddOnScreenDebugMessage(1, 0.f, FColor::White,
			FString::Printf(TEXT("%s   %.0f m/s   height %.0f m   chain %d"), Mode, GetVelocity().Size() / M, SM->GetHeightAboveFloorM(), SM->GetChain()));
		GEngine->AddOnScreenDebugMessage(2, 0.f, FColor(180, 180, 180),
			TEXT("WASD move/climb  |  Mouse look  |  Space jump/launch  |  hold Right Mouse/Shift to swing  |  E Web Zip"));
	}
	bWasSwinging = SM->IsSwinging();
	bWasFalling = SM->IsFalling();
	bWasOnWall = SM->IsOnWall();
	bWasZipping = SM->IsZipping();
}

FVector ASpiderCharacter::HandLocation(bool bRight) const
{
	const USkeletalMeshComponent* Skel = GetMesh();
	if (Skel->GetSkeletalMeshAsset())
	{
		const FName Name = SpiderBones::Resolve(Skel->GetSkeletalMeshAsset()->GetRefSkeleton(), bRight ? TEXT("hand_R") : TEXT("hand_L"));
		if (!Name.IsNone() && Skel->GetBoneIndex(Name) != INDEX_NONE) return Skel->GetBoneLocation(Name);
	}
	return GetActorLocation() + BodyQuat.RotateVector(FVector(0.f, bRight ? 25.f : -25.f, 70.f));
}

void ASpiderCharacter::UpdateWeb(float DeltaTime)
{
	USpiderMovementComponent* SM = GetSpiderMovement();
	// a web strand: thin (cm), curved by its slack (mid-span sag in cm), fibre spiral scaled to its length
	auto Strand = [](USplineMeshComponent* Line, const FVector& From, const FVector& To, float ThickCm, float SagCm)
	{
		if (!Line) return;
		const FVector D = To - From;
		const float Len = D.Size();
		if (Len < 1.f) { Line->SetVisibility(false); return; }
		Line->SetWorldLocationAndRotation(From, FRotator::ZeroRotator);
		const FVector Drop(0.f, 0.f, -4.f * SagCm);
		Line->SetStartAndEnd(FVector::ZeroVector, D + Drop, D, D - Drop, false);
		const float Sc = ThickCm / 100.f;   // the engine cylinder is 100 cm across
		Line->SetStartScale(FVector2D(Sc, Sc), false);
		Line->SetEndScale(FVector2D(Sc * 0.75f, Sc * 0.75f), false);
		Line->UpdateMesh();
		UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Line->GetMaterial(0));
		if (!MID) MID = Line->CreateDynamicMaterialInstance(0);
		if (MID) MID->SetScalarParameterValue(TEXT("Tiles"), Len / 9.f);   // one fibre twist every ~9 cm
		Line->SetVisibility(true);
	};
	auto Draw = [&Strand](USplineMeshComponent* Line, const FVector& From, const FVector& To, float Thick) { Strand(Line, From, To, Thick, 0.f); };

	if (SM->IsZipping())
	{
		const FSpiderZip& Z = SM->GetZip();
		RetractT = 99.f;
		if (Z.bWallZip)
		{
			Draw(WebLine, HandLocation(true), Z.TargetCm, 1.0f);
			if (WebLineLeft) WebLineLeft->SetVisibility(false);
			return;
		}
		// two webs, one per hand, to anchors a hand-span apart; taut while they pull him, then they snap off (25 %)
		if (Z.bWebs)
		{
			Draw(WebLine, HandLocation(true), Z.AnchorRCm, 0.9f);
			Draw(WebLineLeft, HandLocation(false), Z.AnchorLCm, 0.9f);
		}
		else
		{
			if (WebLine) WebLine->SetVisibility(false);
			if (WebLineLeft) WebLineLeft->SetVisibility(false);
		}
		return;
	}

	if (WebLineLeft) WebLineLeft->SetVisibility(false);

	if (SM->IsSwinging())
	{
		const FSpiderSwing& S = SM->GetSwing();
		WebOut = FMath::Min(1.f, WebOut + DeltaTime / 0.07f);   // the web shoots out over ~70 ms
		const FVector Hand = HandLocation(S.bRightHand);
		// shooting: the tip flies out with a loose wave of slack; attached: taut under load, a slight sag when it eases
		const FVector Tip = FMath::Lerp(Hand, S.AnchorCm, FMath::InterpEaseOut(0.f, 1.f, WebOut, 2.f));
		const float Len = FVector::Dist(Hand, Tip);
		const float Sag = Len * (0.05f * (1.f - WebOut) + 0.02f * (1.f - FMath::Clamp(S.Tension, 0.f, 1.f)));
		Strand(WebLine, Hand, Tip, 1.1f - 0.25f * S.Tension, Sag);
		RetractAnchor = S.AnchorCm; bRetractRight = S.bRightHand; RetractT = 0.f;
		return;
	}
	WebOut = 0.f;
	// let go: the strand snaps back up toward its anchor instead of vanishing
	RetractT += DeltaTime;
	const float K = RetractT / 0.16f;
	if (K >= 1.f) { WebLine->SetVisibility(false); return; }
	const FVector Hand = HandLocation(bRetractRight);
	// released: the loose strand drops slack and whips back to its anchor
	const FVector Loose = FMath::Lerp(Hand, RetractAnchor, FMath::InterpEaseIn(0.f, 1.f, K, 2.f));
	Strand(WebLine, Loose, RetractAnchor, 0.9f * (1.f - K) + 0.3f, FVector::Dist(Loose, RetractAnchor) * 0.12f * (1.f - K));
}

void ASpiderCharacter::PickSwingStyle()
{
	// animator.js pickSwingStyle weights: grounded web-hang / reach lead, with occasional stunts
	USpiderMovementComponent* SM = GetSpiderMovement();
	const float Sp = GetVelocity().Size() / M;
	enum { Classic, Tuck, Corkscrew, Superman, Reach, Kick, Count };
	float W[Count] = { 0.9f, 0.9f, 0.55f, 0.5f, 1.2f, 0.9f };
	if (Sp > 28.f) { W[Superman] += 0.9f; W[Corkscrew] += 0.45f; W[Tuck] *= 0.75f; W[Classic] *= 0.8f; }
	if (Sp < 15.f) { W[Superman] = 0.1f; W[Corkscrew] = 0.4f; W[Classic] += 0.3f; }
	if (SM->GetChain() >= 3) W[Corkscrew] += 0.35f;
	W[(int32)LastStyle] *= 0.12f;
	float Total = 0.f;
	for (float X : W) Total += X;
	float R = FMath::FRand() * Total;
	int32 Pick = 0;
	for (; Pick < Count - 1; ++Pick) { R -= W[Pick]; if (R <= 0.f) break; }
	Style = LastStyle = (ESwingStyle)Pick;
	StyleT = 0.f;
	StyleSide = FMath::RandBool() ? 1.f : -1.f;
}

void ASpiderCharacter::UpdateBody(float DeltaTime)
{
	USpiderMovementComponent* SM = GetSpiderMovement();
	const FVector V = GetVelocity();

	// heading turn rate drives banking (body and camera)
	if (V.Size2D() > 300.f)
	{
		const float VelYaw = V.Rotation().Yaw;
		const float Rate = FMath::FindDeltaAngleDegrees(VelYawPrev, VelYaw) / FMath::Max(DeltaTime, 1e-3f);
		YawRate = FMath::Lerp(YawRate, FMath::Clamp(Rate, -400.f, 400.f), 1.f - FMath::Exp(-8.f * DeltaTime));
		VelYawPrev = VelYaw;
	}
	else YawRate = FMath::Lerp(YawRate, 0.f, 1.f - FMath::Exp(-8.f * DeltaTime));

	FQuat Target = GetActorQuat();
	float BankTarget = 0.f;
	if (SM->IsSwinging())
	{
		// hang from the web: body up = along the strand, facing the direction of travel
		const FSpiderSwing& S = SM->GetSwing();
		FVector Up = (S.AnchorCm - GetActorLocation()).GetSafeNormal();
		Up = (Up * 0.85f + FVector::UpVector * 0.15f).GetSafeNormal();
		FVector Fwd = V.GetSafeNormal();
		if (FMath::Abs(Fwd | Up) > 0.95f) Fwd = S.Dir;
		if (bTraversal)
		{   // the traversal ladder poses already lean the body along the arc (feet trailing at the back, up in front): tilting
			// the mesh toward the anchor as well leaned him twice. Keep the root upright facing the travel and only the
			// rope's sideways lean (the original's CalculateSwingSideAngle)
			FVector D = V.GetSafeNormal2D();
			if (D.IsNearlyZero()) D = S.Dir.GetSafeNormal2D();
			Up = (Up - D * (Up | D)).GetSafeNormal();
			if (Up.Z < 0.4f) Up = FVector::UpVector;
			Fwd = D;
		}
		else if (bPureMixamo && S.Phase < 0.f) Up = (Up + Fwd * 0.45f * -S.Phase).GetSafeNormal();   // dive into the arc
		Target = FRotationMatrix::MakeFromZX(Up, Fwd).ToQuat();
		SetActorRotation(FRotator(0.f, V.Size2D() > 50.f ? V.Rotation().Yaw : S.Dir.Rotation().Yaw, 0.f));
		BankTarget = Bank * 26.f + FMath::Clamp(YawRate * 0.12f, -20.f, 20.f);
	}
	else if (SM->IsOnWall())
	{
		// animator.js wallRun frame: body up = the wall normal, forward = the run heading along the wall (pivot at the
		// feet, placed below); a run along the wall leans out (up 42 % toward world up). Clinging: upright facing it.
		const FSpiderWall& W = SM->GetWall();
		const FVector N = W.Normal;
		LastWallN = N;
		FVector Head = V - N * (V | N);
		if (bTraversal)
		{   // the traversal wall clips (run, crawl, crawl idle) are authored on the floor: lay him on the facade, body up = the
			// wall normal, facing the way he moves along it (kept while he holds still: no standing up off the wall), soles
			// on the wall. The original project rotated the whole character onto the wall the same way.
			if (!bWasOnWall) WrHead = FVector::UpVector;
			if (!W.bAuto) WrHead = WrHead + (FVector::UpVector - WrHead) * (1.f - FMath::Exp(-8.f * DeltaTime));   // the climb: head up the wall; the crawl clip's direction (F/B/L/R/diagonals) shows where he goes
			else if (Head.Size() > 30.f) WrHead = WrHead + (Head.GetSafeNormal() - WrHead) * (1.f - FMath::Exp(-8.f * DeltaTime));
			WrHead = (WrHead - N * (WrHead | N)).GetSafeNormal();
			if (WrHead.IsNearlyZero()) WrHead = FVector::UpVector;
			Target = FRotationMatrix::MakeFromZX(N, WrHead).ToQuat();
			WallRunTarget = 1.f;
		}
		else if (W.bAuto && bTraversal)
		{   // the PS5 wall run: upright, facing along the wall; the WallRun_Left / _Right clip carries the lean onto it
			// the traversal project's wall-run clips are authored with the capsule facing the wall: the clip turns the body
			// and the body leans out 40 deg (head away from the wall, feet planted on it), like the PS5 wall run
			const FVector In = -N.GetSafeNormal2D();
			const float Lean = FMath::DegreesToRadians(40.f);
			Target = FRotationMatrix::MakeFromXZ(In * FMath::Cos(Lean) + FVector::UpVector * FMath::Sin(Lean),
				FVector::UpVector * FMath::Cos(Lean) - In * FMath::Sin(Lean)).ToQuat();
			WallRunTarget = 0.f;
		}
		else if ((bTraversal || (W.bFast && V.Size() / M > 6.f)) && !Head.IsNearlyZero())
		{
			WrHead = (WrHead + (Head.GetSafeNormal() - WrHead) * (1.f - FMath::Exp(-8.f * DeltaTime)));
			WrHead = (WrHead - N * (WrHead | N)).GetSafeNormal();
			if (WrHead.IsNearlyZero()) WrHead = FVector::UpVector;
			FVector UpB = N;
			if (FMath::Abs(WrHead.Z) < 0.5f) UpB = FMath::Lerp(N, FVector::UpVector, 0.42f).GetSafeNormal();
			Target = FRotationMatrix::MakeFromZX(UpB, WrHead).ToQuat();
			WallRunTarget = 1.f;
		}
		else
		{
			WrHead = FVector::UpVector;
			Target = FRotationMatrix::MakeFromXZ(-N, FVector::UpVector).ToQuat();
		}
		BankTarget = 0.f;
	}
	else if (SM->IsZipping())
	{
		// facing the target; streamlined along the flight path (partial pitch) in the slingshot, upright for the catch
		const FSpiderZip& Z = SM->GetZip();
		FVector H = (Z.TargetCm - GetActorLocation()).GetSafeNormal2D();
		if (V.Size2D() > 200.f) H = V.GetSafeNormal2D();
		if (!H.IsNearlyZero())
		{
			float P = Z.Phase == ESpiderZipPhase::Flight && !Z.bWallZip ? FMath::RadiansToDegrees(Z.Pitch) * 0.45f : 0.f;
			if (bTraversal) P = CurrentClip == FName(TEXT("tr:Zip_To/ZipPull")) ? 0.f
				: FMath::RadiansToDegrees(FMath::Atan2(V.Z, FMath::Max(V.Size2D(), 1.f)));
			Target = FRotator(P, H.Rotation().Yaw, 0.f).Quaternion();
		}
		BankTarget = 0.f;
	}
	else if (SM->IsFalling())
	{
		// head-first into a dive, a slight lean back on the rise; tricks carry their own body motion
		const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(V.Z, FMath::Max(V.Size2D(), 1.f)));
		float P = Pitch < 0.f ? Pitch * 0.6f : Pitch * 0.2f;
		if (ReleaseTrick != NAME_None) P *= 0.25f;
		if (bTraversal) P = MxFlip.IsNone() && CurrentClip != FName(TEXT("tr:AirTime/StraightDive")) ? Pitch * 0.4f : 0.f;   // partly toward the flight; flips and the head-first dive carry their own
		if (bPureMixamo)
		{
			if (CurrentClip == FName("mxFlipFront") || CurrentClip == FName("mxCorkscrew")) P = 0.f;
			else if (CurrentClip == FName("mxDive")) P = FMath::Max(Pitch * 0.95f, -80.f);   // head-first toward the fall
		}
		Target = FRotator(P, GetActorRotation().Yaw, 0.f).Quaternion();
		BankTarget = FMath::Clamp(YawRate * 0.2f, -35.f, 35.f);
	}
	BodyQuat = FQuat::Slerp(BodyQuat, Target, 1.f - FMath::Exp(-10.f * DeltaTime)).GetNormalized();
	BodyBank = FMath::Lerp(BodyBank, BankTarget, 1.f - FMath::Exp(-6.f * DeltaTime));

	// layered on top of the smoothed base (a corkscrew is a full turn, which a slerp would cut short)
	FQuat Final = BodyQuat * FRotator(0.f, 0.f, BodyBank).Quaternion();
	StyleT += DeltaTime;
	StyleW = FMath::Lerp(StyleW, SM->IsSwinging() ? 1.f : 0.f, 1.f - FMath::Exp(-(SM->IsSwinging() ? 6.f : 4.f) * DeltaTime));
	if (Style == ESwingStyle::Corkscrew && SM->IsSwinging() && !bPureMixamo)
	{   // one full twist about the web line through the fast part of the arc
		const float U = FMath::Clamp((StyleT - 0.22f) / (1.15f - 0.22f), 0.f, 1.f);
		const float A = StyleSide * 2.f * PI * U * U * U * (U * (U * 6.f - 15.f) + 10.f);
		Final = Final * FQuat(FVector::UpVector, A);
	}
	else if (Style == ESwingStyle::Superman && !bPureMixamo && !bTraversal)
	{   // laid out along the travel at speed, feet streaming behind
		const float K = StyleW * FMath::Clamp((V.Size() / M - 12.f) / 12.f, 0.f, 1.f);
		if (K > 1e-3f) Final = Final * FRotator(-43.f * K, 0.f, 0.f).Quaternion();
	}

	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FVector MeshLoc = GetActorLocation() + Final.RotateVector(FVector(0.f, 0.f, -Half));
	// wall run: pivot at the feet, soles on the facade (the capsule stays upright R + 2 cm off the wall)
	WallRunW = FMath::Lerp(WallRunW, WallRunTarget, 1.f - FMath::Exp(-10.f * DeltaTime));
	if (WallRunW > 0.001f)
		MeshLoc = FMath::Lerp(MeshLoc, GetActorLocation() - LastWallN * (GetCapsuleComponent()->GetScaledCapsuleRadius() + (bTraversal ? 2.f : -17.f)), WallRunW);
	WallRunTarget = 0.f;
	{   // the capsule never enters a building, but the body reaches past it (the wall-run lean, swings close to a facade):
		// trace capsule -> each key bone as posed last frame (minus last frame's push), and move the whole body out of
		// whatever it went into, smoothed
		if (PushBones.Num() == 0 && GetMesh()->GetSkeletalMeshAsset())
			for (const TCHAR* B : { TEXT("head"), TEXT("hips"), TEXT("spine2"), TEXT("hand_L"), TEXT("hand_R"), TEXT("foot_L"), TEXT("foot_R") })
			{
				const FName Bone = SpiderBones::Resolve(GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton(), B);
				if (!Bone.IsNone()) PushBones.Add(Bone);
			}
		FVector Need = FVector::ZeroVector;
		const FVector C = GetActorLocation();
		FCollisionQueryParams Q(SCENE_QUERY_STAT(BodyPush), false, this);
		for (const FName& Bone : PushBones)
		{
			const FVector BL = GetMesh()->GetBoneLocation(Bone) - BodyPush;
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, C, BL, ECC_Visibility, Q)) continue;
			const FVector N = Hit.ImpactNormal;
			const float Depth = ((Hit.ImpactPoint - BL) | N) + 4.f;
			if (Depth > (Need | N)) Need += N * (Depth - (Need | N));
		}
		Need = Need.GetClampedToMaxSize(80.f);
		BodyPush = FMath::Lerp(BodyPush, Need, 1.f - FMath::Exp(-25.f * DeltaTime));
		MeshLoc += BodyPush;
	}
	GetMesh()->SetWorldLocationAndRotation(MeshLoc, Final * FQuat(FRotator(0.f, MeshYawOffset, 0.f)));
	if (SM->IsOnWall() && FParse::Param(FCommandLine::Get(), TEXT("WallDebug")))
	{
		const FTransform MT = GetMesh()->GetComponentTransform();
		UE_LOG(LogTemp, Display, TEXT("SB_WR N=%s head=%s finalUp=%s finalX=%s meshUp=%s meshFwdY=%s w=%.2f"), *LastWallN.ToCompactString(), *WrHead.ToCompactString(),
			*Final.GetUpVector().ToCompactString(), *Final.GetForwardVector().ToCompactString(), *MT.GetUnitAxis(EAxis::Z).ToCompactString(), *MT.GetUnitAxis(EAxis::Y).ToCompactString(), WallRunW);
	}
	GetMesh()->SetWorldScale3D(FVector(MeshScale));
	Placeholder->SetWorldRotation(Final);
}

void ASpiderCharacter::UpdateCamera(float DeltaTime)
{
	USpiderMovementComponent* SM = GetSpiderMovement();
	const FVector V = GetVelocity();
	const float Sp = V.Size() / M;
	const float K = FMath::Clamp((Sp - 12.f) / 36.f, 0.f, 1.f);

	// once the mouse rests, the camera swings round behind the direction of travel and pitches with the arc
	LookIdleT += DeltaTime;
	const bool bSwingCam = SM->IsSwinging();
	if (Controller && !bAutoSwing && (LookIdleT > 0.6f || (bSwingCam && LookIdleT > 0.25f)) && V.Size2D() / M > 6.f && !SM->IsMovingOnGround())
	{
		FRotator R = Controller->GetControlRotation();
		const float A = (1.f - FMath::Exp(-(bSwingCam ? 4.5f : 2.2f) * DeltaTime)) * FMath::Clamp((LookIdleT - (bSwingCam ? 0.25f : 0.6f)) / 0.5f, 0.f, 1.f);
		R.Yaw += FMath::FindDeltaAngleDegrees(R.Yaw, V.Rotation().Yaw) * A;
		const float CurP = FRotator::NormalizeAxis(R.Pitch);
		R.Pitch = CurP + (FMath::Clamp(V.Z / M * 0.25f - 6.f, -22.f, 8.f) - CurP) * A * (bSwingCam ? 0.72f : 0.6f);   // keep Spider-Man and the path ahead in frame
		Controller->SetControlRotation(R);
	}

	// Cinematic chase framing: open the lens through the swing arc, then settle on landing.
	float SwingBank = 0.f;
	if (SM->IsSwinging())
	{
		const FSpiderSwing& S = SM->GetSwing();
		if (PrevPhase < 0.f && S.Phase >= 0.f && S.TautT > 0.1f) FovKick += 1.f + 1.5f * K;
		SwingBank = FMath::Clamp((S.Phase - 0.5f) * 2.f, -1.f, 1.f) * (S.bRightHand ? -1.f : 1.f) * 5.f;
		PrevPhase = S.Phase;
	}
	else
	{
		if (bWasSwinging) FovKick += 1.f + 1.5f * K;
		PrevPhase = 0.f;
	}
	FovKick = FMath::Min(FovKick * FMath::Exp(-2.5f * DeltaTime), 3.f);
	// in the fight the camera backs off and rises with the distance to Rhino, so a 4.5 m brute fits in frame
	const float FoeD = bInFight ? FVector::Dist2D(GetActorLocation(), FightFocus) : 0.f;
	FollowCamera->SetFieldOfView(FMath::Lerp(FollowCamera->FieldOfView, (bSwingCam ? 78.f + 8.f * K : 70.f + 5.f * K) + FovKick + (bInFight ? 6.f : 0.f), 1.f - FMath::Exp(-4.f * DeltaTime)));
	const float ChaseArm = bInFight ? FMath::Clamp(420.f + 0.35f * FoeD, 480.f, 900.f)
		: SM->IsMovingOnGround() ? 360.f : bSwingCam ? 430.f + 40.f * K : 330.f + 25.f * K;
	CameraBoom->TargetArmLength = FMath::Lerp(CameraBoom->TargetArmLength, ChaseArm, 1.f - FMath::Exp(-2.f * DeltaTime));
	// airborne the camera rides above him, looking down into the arc instead of up from the street
	const float Lift = bInFight ? 150.f : SM->IsMovingOnGround() ? 45.f : bSwingCam ? 65.f + 20.f * K : 35.f + 15.f * K;
	// swinging: the camera sits off the shoulder away from the web hand, so the arc and the web both read
	const float Side = bSwingCam ? (SM->GetSwing().bRightHand ? -95.f : 95.f) : 0.f;
	CameraBoom->SocketOffset.Y = FMath::Lerp(CameraBoom->SocketOffset.Y, Side, 1.f - FMath::Exp(-2.f * DeltaTime));
	CameraBoom->SocketOffset.Z = FMath::Lerp(CameraBoom->SocketOffset.Z, Lift, 1.f - FMath::Exp(-2.5f * DeltaTime));
	const float CameraRoll = FMath::FInterpTo(FollowCamera->GetRelativeRotation().Roll, SwingBank, DeltaTime, 5.f);
	FollowCamera->SetRelativeRotation(FRotator(0.f, 0.f, CameraRoll));

	// never render the camera inside him (pressed against a wall the boom can collapse onto the body)
	GetMesh()->SetVisibility(FVector::Dist(FollowCamera->GetComponentLocation(), GetActorLocation()) > 85.f, true);

	// the raised web-line mesh imports with a material that renders white instead of its dark line texture, which
	// covers the whole suit: keep it hidden until that material is fixed
	for (USkeletalMeshComponent* F : Followers)
		if (F->GetSkeletalMeshAsset() && F->GetSkeletalMeshAsset()->GetName().Contains(TEXT("Webs")))
			F->SetVisibility(false);

	// roll into turns, and a light buffet at high speed
	const float RollTarget = SM->IsMovingOnGround() ? 0.f : FMath::Clamp(YawRate * 0.05f, -9.f, 9.f);
	CamRoll = FMath::Lerp(CamRoll, RollTarget, 1.f - FMath::Exp(-4.f * DeltaTime));
	const float Shake = FMath::Clamp((Sp - 30.f) / 35.f, 0.f, 1.f) * 3.f + ShakeTrauma * ShakeTrauma * 26.f;   // + boss fight impacts
	const float Tt = GetWorld()->GetTimeSeconds();
	FollowCamera->SetRelativeLocationAndRotation(
		FVector(0.f, FMath::PerlinNoise1D(Tt * 9.1f) * Shake, FMath::PerlinNoise1D(Tt * 7.3f + 17.f) * Shake),
		FRotator(0.f, 0.f, CamRoll));
}

UAnimSequence* ASpiderCharacter::Clip(FName Name) const
{
	const TObjectPtr<UAnimSequence>* Found = Clips.Find(Name);
	return Found ? Found->Get() : nullptr;
}

void ASpiderCharacter::PlayClip(FName Name, bool bLoop, float Rate, float Blend, float Start)
{
	USpiderAnimInstance* AI = Cast<USpiderAnimInstance>(GetMesh()->GetAnimInstance());
	UAnimSequence* Seq = Clip(Name);
	if (!AI || !Seq) return;
	AI->Play(Seq, bLoop, Rate, Blend, Start);
	if (Name != CurrentClip)
	{
		CurrentClip = Name; ClipT = 0.f; AI->SetExtras({});
		if (bAutoSwing) UE_LOG(LogTemp, Display, TEXT("SB_ANIM clip=%s start=%.2f rate=%.2f t=%.2f"), *Name.ToString(), Start, Rate, AutoT);
	}
}

void ASpiderCharacter::UpdateSwingPose(float DeltaTime)
{
	// animator.js swing layer: low / bottom / high arc poses blended by the travel-relative phase, the two-handed grip
	// on long swings and the corner bank while steering (the per-style body motion is the procedural layer, UpdateBodyRig)
	USpiderMovementComponent* SM = GetSpiderMovement();
	const FSpiderSwing& S = SM->GetSwing();
	if (!bWasSwinging)
	{
		PickSwingStyle();
		SwingPh = FMath::Clamp(S.Phase, -1.f, 1.f); SwingFwd = 1.f; PrevAngle = S.Angle; TwoW = 0.f;
	}
	// travel direction along the arc (flips only at the pendulum's turning point): a backswing reads as drop-in -> rise
	const float Rate = (S.Angle - PrevAngle) / FMath::Max(DeltaTime, 1e-3f);
	if (FMath::Abs(Rate) < 6.f) { if (Rate > 0.12f) SwingFwd = 1.f; else if (Rate < -0.12f) SwingFwd = -1.f; }
	PrevAngle = S.Angle;
	auto Damp = [DeltaTime](float A, float B, float R) { return A + (B - A) * (1.f - FMath::Exp(-R * DeltaTime)); };
	auto Smooth = [](float X) { return FMath::SmoothStep(0.f, 1.f, X); };
	SwingPh = Damp(SwingPh, FMath::Clamp(S.Phase, -1.f, 1.f) * SwingFwd, 8.f);
	const FVector Right(-S.Dir.Y, S.Dir.X, 0.f);
	Bank = Damp(Bank, FMath::Clamp((SM->MoveInput | Right) * 1.4f, -1.f, 1.f), 5.f);
	TwoW = Damp(TwoW, S.T > 0.45f ? 1.f : 0.f, 3.5f);

	const TCHAR* Sfx = S.bRightHand ? TEXT("") : TEXT("L");
	const FName Bottom(*FString::Printf(TEXT("swingBottom%s"), Sfx));
	PlayClip(Clip(Bottom) ? Bottom : FName(*FString::Printf(TEXT("swing%s"), Sfx)), true, 1.f, 0.16f);

	TArray<FSpiderAnimExtra> X;
	auto Add = [&](const TCHAR* Name, float W, float Fixed = -1.f)
	{
		if (UAnimSequence* Seq = Clip(Name)) if (W > 0.001f) X.Add({ Seq, W, Fixed });
	};
	Add(*FString::Printf(TEXT("swingLow%s"), Sfx), Smooth(-SwingPh));
	Add(*FString::Printf(TEXT("swingHigh%s"), Sfx), Smooth(SwingPh));
	Add(TEXT("swingTwoHanded"), Smooth(TwoW) * 0.5f);
	if (FMath::Abs(Bank) > 0.02f) Add(Bank > 0.f ? TEXT("swingCornerBank") : TEXT("swingCornerBankL"), Smooth(FMath::Abs(Bank)) * 0.85f);
	if (USpiderAnimInstance* AI = Cast<USpiderAnimInstance>(GetMesh()->GetAnimInstance())) AI->SetExtras(X);
}

void ASpiderCharacter::UpdateAnimation(float DeltaTime)
{
	if (Clips.Num() == 0) return;
	if (bTraversal) { UpdateTraversalAnimation(DeltaTime); return; }
	if (bPureMixamo) { UpdateMixamoAnimation(DeltaTime); return; }
	USpiderMovementComponent* SM = GetSpiderMovement();
	ClipT += DeltaTime;
	const float Hs = GetVelocity().Size2D() / M, Vz = GetVelocity().Z / M;

	if (SM->IsSwinging()) { UpdateSwingPose(DeltaTime); ReleaseTrick = NAME_None; return; }
	if (SM->IsOnWall())
	{
		const FSpiderWall& W = SM->GetWall();
		const float UpSpeed = W.RunV;
		const FVector WallRight = FVector::CrossProduct(FVector::UpVector, W.Normal).GetSafeNormal();
		const float HorizSpeed = (GetVelocity() | WallRight) / M;

		// fast run up / along the wall: the run clips; otherwise the calm wall pose as the base for the procedural
		// climb (UpdateBodyRig -> climbPose IK), as in the browser (the old wallCrawl clip was its crushed frog crouch)
		(void)UpSpeed; (void)HorizSpeed;
		const float WallSp = GetVelocity().Size() / M;
		USpiderAnimInstance* WAI = Cast<USpiderAnimInstance>(GetMesh()->GetAnimInstance());
		if (WallSp > 2.f && WAI)
		{   // animator.js wallRun: the normal run cycle, rotated onto the wall by UpdateBodyRig (feet on the facade)
			WAI->LocoSpeed = WallSp;
			if (!WAI->IsLocoOnTop()) { WAI->PlayLoco(0.15f); CurrentClip = NAME_None; }
		}
		else PlayClip(FName("wallIdle"), true, 1.f, 0.25f);   // cling (climb IK settles the hands and feet on the wall)
		ReleaseTrick = NAME_None;
		JumpClip = NAME_None;
		return;
	}
	if (SM->IsZipping())
	{
		const FSpiderZip& Z = SM->GetZip();
		if (Z.bWallZip) PlayClip(FName("zipFlight"), true, 1.f, 0.12f);
		else if (Z.Phase == ESpiderZipPhase::Fire) PlayClip(FName("webZipFire"), false, 1.f, 0.05f);
		else if (Z.Phase == ESpiderZipPhase::Flight) PlayClip(Clip(FName("zipFlightLevel")) && FMath::Abs(Z.Pitch) < 0.25f ? FName("zipFlightLevel") : FName("zipFlight"), true, 1.f, 0.08f);
		else PlayClip(Clip(FName("zipCatchLevel")) ? FName("zipCatchLevel") : FName("zipCatch"), false, 1.f, 0.1f);
		ReleaseTrick = NAME_None;
		JumpClip = NAME_None;
		return;
	}
	if (SM->IsFalling())
	{
		if (SM->GetZip().bPointLaunch && Clip(FName("pointLaunch")) && SM->GetTimeSinceRelease() < Clip(FName("pointLaunch"))->GetPlayLength() * 0.9f)
		{
			PlayClip(FName("pointLaunch"), false, 1.f, 0.08f);
			return;
		}
		if (bWasOnWall && Clip(FName("wallJump")))
		{
			PlayClip(FName("wallJump"), false, 1.f, 0.1f);
			return;
		}
		if (bWasSwinging)
		{   // release trick when there is room for it to play out — never the same one twice running
			static const FName Tricks[] = { TEXT("releaseFlip"), TEXT("releaseCorkscrew"), TEXT("releaseTuck"), TEXT("releaseSpread"), TEXT("airTrick") };
			ReleaseTrick = NAME_None;
			if (SM->GetHeightAboveFloorM() > 5.f && GetVelocity().Size() / M > 9.f)
			{
				FName Pick;
				for (int32 Try = 0; Try < 6; ++Try) { Pick = Tricks[FMath::RandRange(0, UE_ARRAY_COUNT(Tricks) - 1)]; if (Pick != LastTrick && Clip(Pick)) break; }
				ReleaseTrick = LastTrick = Pick;
			}
		}
		if (ReleaseTrick != NAME_None)
		{
			const UAnimSequence* T = Clip(ReleaseTrick);
			if (T && SM->GetTimeSinceRelease() < T->GetPlayLength() * 0.92f) { PlayClip(ReleaseTrick, false, 1.f, 0.1f); return; }
			ReleaseTrick = NAME_None;
		}
		AirMinVz = FMath::Min(AirMinVz, Vz);
		if (bGasp && !bWasFalling && !bWasSwinging && Vz > 2.f)
		{   // a jump off the ground: takeoff by speed
			JumpClip = Hs > 7.f ? FName("gaspJumpSprint") : Hs > 2.f ? FName("gaspJumpRun") : FName("gaspJumpStand");
			JumpT = 0.f;
		}
		if (bWasSwinging) JumpClip = NAME_None;
		if (JumpClip != NAME_None)
		{
			JumpT += DeltaTime;
			const UAnimSequence* J = Clip(JumpClip);
			if (J && JumpT < J->GetPlayLength() * 0.55f && Vz > -6.f) { PlayClip(JumpClip, false, 1.f, 0.1f); return; }
			PlayClip(FName("gaspFall"), true, 1.f, 0.3f);
			return;
		}
		const FName Air = Vz > 3.f ? FName("airRise") : Vz > -6.f ? FName("airApex") : Vz > -22.f ? FName("fall") : FName("fallFast");
		PlayClip(Air, true, 1.f, CurrentClip.ToString().StartsWith(TEXT("release")) || CurrentClip == FName("airTrick") ? 0.35f : 0.25f);
		return;
	}
	ReleaseTrick = NAME_None;
	JumpClip = NAME_None;
	if (SM->IsPerched())
	{   // zip arrival: crouched catch on the edge, then the perch idle
		const UAnimSequence* PL = Clip(FName("perchLand"));
		if (PL && SM->GetPerchTime() < PL->GetPlayLength() * 0.85f) { PlayClip(FName("perchLand"), false, 1.f, 0.06f); return; }
		PlayClip(FName("perchIdle"), true, 1.f, 0.3f);
		bWasFalling = false;
		return;
	}
	if (bWasFalling)
	{   // landing by speed and impact (mocap), else the glTF landings
		LandT = 0.f;
		const bool bHard = AirMinVz < -15.f;
		if (bGasp)
		{
			if (Hs > 7.f) { LandClip = AirMinVz < -22.f ? FName("gaspLandRoll") : FName("gaspLandSprint"); LandHold = AirMinVz < -22.f ? 0.8f : 0.4f; }
			else if (Hs > 2.f) { LandClip = bHard ? FName("gaspLandRunHeavy") : FName("gaspLandRun"); LandHold = bHard ? 0.6f : 0.4f; }
			else { LandClip = bHard ? FName("gaspLandHeavy") : FName("gaspLandLight"); LandHold = bHard ? 0.9f : 0.45f; }
		}
		else { LandClip = Hs < 6.f ? FName("landLight") : FName("landRoll"); LandHold = Hs < 6.f ? 0.35f : 0.5f; }
		AirMinVz = 0.f;
	}
	else LandT += DeltaTime;
	if (LandT < LandHold && LandClip != NAME_None) { PlayClip(LandClip, false, 1.f, 0.08f); return; }
	USpiderAnimInstance* AI = Cast<USpiderAnimInstance>(GetMesh()->GetAnimInstance());
	if (AI) AI->LocoSpeed = Hs;
	if (Hs < 0.4f) PlayClip(bGasp ? FName("gaspIdle") : FName("idle"), true, 1.f, 0.3f);
	else if (AI && !AI->IsLocoOnTop()) { AI->PlayLoco(0.25f); CurrentClip = NAME_None; }
}

void ASpiderCharacter::UpdateBodyRig(float DeltaTime)
{
	// procedural body layer + Physics Control tone (animator.js postSwingStyle / legWhip / tuck, re-done on body axes):
	// the web arm straightens along the strand, the knees come up through the bottom of the arc, the spine winds toward
	// the web hand, and each swing style adds its own move. The tone sets how loosely the limbs follow: loose legs on
	// the web (they trail and whip), limp limbs for a moment after a release (flail), near-animated on the ground.
	USpiderAnimInstance* AI = Cast<USpiderAnimInstance>(GetMesh()->GetAnimInstance());
	if (!AI) return;
	USpiderMovementComponent* SM = GetSpiderMovement();
	auto Smooth = [](float X) { return FMath::SmoothStep(0.f, 1.f, X); };
	auto Bump = [&Smooth](float X, float A, float C, float E) { return Smooth((X - A) / (C - A)) * (1.f - Smooth((X - C) / (E - C))); };
	const FVector V = GetVelocity();
	const float Sp = V.Size() / M;

	FSpiderProcedural T;
	FSpiderPhysicsTone K;   // multipliers on the 3 Hz default joint spring
	if (SM->IsSwinging())
	{
		const FSpiderSwing& S = SM->GetSwing();
		const float Ph = SwingPh, W = StyleW;
		const float Sx = S.bRightHand ? 1.f : -1.f;   // +1: free hand is the left one
		const FTransform C2W = GetMesh()->GetComponentTransform();
		// body axes in the world: up along the strand, forward along the travel
		const FVector UpW = (S.AnchorCm - GetActorLocation()).GetSafeNormal();
		FVector FwdW = V.GetSafeNormal();
		FwdW = (FwdW - UpW * (FwdW | UpW)).GetSafeNormal();
		if (FwdW.IsNearlyZero()) FwdW = S.Dir;
		const FVector RightW = FVector::CrossProduct(UpW, FwdW);

		const FVector Shoulder = GetMesh()->GetBoneLocation(SpiderBones::Resolve(GetMesh()->GetSkeletalMeshAsset()->GetRefSkeleton(), S.bRightHand ? TEXT("upperArm_R") : TEXT("upperArm_L")));
		T.bWebRight = S.bRightHand;
		T.WebDir = C2W.InverseTransformVectorNoScale((S.AnchorCm - Shoulder).GetSafeNormal());
		T.WebAim = 0.85f * Smooth(WebOut);
		// every style: legs stream back as he drops in, knees come up through the bottom, open on the rise
		const float Dip = Bump(Ph, -0.8f, 0.f, 0.6f);
		T.HipFlex = 0.45f * Dip - 0.25f * Smooth(-Ph - 0.3f);
		T.KneeBend = 0.15f + 0.55f * Dip;
		T.SpineTwist = -Sx * 0.3f * FMath::Sin(FMath::Clamp(Ph, -1.f, 1.f) * PI * 0.5f);
		T.SpineArch = 0.15f * S.Stretch;
		// the pelvis is the kinematic anchor, so the torso must hold itself up against the swing's pull
		K.Spine = 4.f; K.Head = 3.f;
		(S.bRightHand ? K.ArmR : K.ArmL) = 3.f;   // the web arm holds the line
		(S.bRightHand ? K.ArmL : K.ArmR) = 0.9f;
		K.LegL = K.LegR = 0.9f;
		switch (Style)
		{
		case ESwingStyle::Tuck:
		{   // knees to the chest through the dip, open on the rise
			const float Kt = W * Bump(Ph, -1.05f, -0.1f, 0.7f);
			T.HipFlex += 1.1f * Kt; T.KneeBend += 1.5f * Kt;
			K.LegL = K.LegR = 1.2f;
			break;
		}
		case ESwingStyle::Reach:
		{   // free arm thrown forward / up toward the next web, legs split (opposite leg forward)
			T.ReachAim = 0.85f * W * (1.f - Smooth(TwoW));
			T.ReachDir = C2W.InverseTransformVectorNoScale((FwdW + UpW * (0.3f + 0.2f * FMath::Max(0.f, Ph)) - RightW * Sx * 0.32f).GetSafeNormal());
			T.LegSplit = -Sx * 0.55f * W;
			(S.bRightHand ? K.ArmL : K.ArmR) = 1.4f;
			break;
		}
		case ESwingStyle::Kick:
		{   // straight-legged kick out through the bottom
			const float Kk = W * Bump(Ph, -0.45f, 0.1f, 0.7f);
			T.HipFlex += 0.9f * Kk; T.KneeBend -= 0.12f * Kk;
			K.LegL = K.LegR = 1.1f;
			break;
		}
		case ESwingStyle::Superman:
			T.HipFlex -= 0.35f * W * FMath::Clamp((Sp - 12.f) / 12.f, 0.f, 1.f);
			T.KneeBend = 0.1f;
			break;
		default: break;
		}
	}
	else if (SM->IsFalling())
	{
		// just let go: limbs go loose (momentum flails them), firming up over ~0.8 s; head-first dives stream the legs
		const float Kr = Smooth(SM->GetTimeSinceRelease() / 0.8f);
		const float Floor = ReleaseTrick != NAME_None ? 0.7f : 0.f;   // a trick clip still has to read
		K.Spine = FMath::Lerp(2.5f, 3.5f, Kr); K.Head = 2.f;
		K.ArmL = K.ArmR = FMath::Max(Floor, FMath::Lerp(0.45f, 1.1f, Kr));
		K.LegL = K.LegR = FMath::Max(Floor, FMath::Lerp(0.4f, 1.f, Kr));
		if (V.Z / M < -15.f) { T.HipFlex = -0.2f; T.KneeBend = 0.2f; }
	}
	// running lean (gait.js lean by speed, kept a little under it since the clips carry some of their own) plus a
	// pitch into acceleration (animator.js pitchLean); fists close as he picks up speed; on the web the gripping hand
	// is a closed fist on the line
	{
		const FVector Fwd = GetActorForwardVector().GetSafeNormal2D();
		const float Acc = ((V - PrevVel) / FMath::Max(DeltaTime, 1e-3f) | Fwd) / M;
		AccFwd = FMath::Lerp(AccFwd, Acc, 1.f - FMath::Exp(-10.f * DeltaTime));
		PrevVel = V;
		const float Hs = V.Size2D() / M;
		if (SM->IsMovingOnGround())
		{
			if (!bGasp)
			{
				// animator.js pitchLean: only a small pitch into acceleration on top of the clips
				T.SpineLean = FMath::Clamp(AccFwd / 9.81f * 0.35f, -0.1f, 0.16f) * FMath::SmoothStep(2.5f, 5.5f, Hs);
			}
		}
		else if (SM->IsSwinging())
		{
			const bool bR = SM->GetSwing().bRightHand;
			(bR ? T.FistR : T.FistL) = 1.f;
			(bR ? T.FistL : T.FistR) = 0.25f;
		}
		else T.FistL = T.FistR = 0.3f;
	}

	// on the ground the limb physics is faded out completely: running and idling are the clean animation (the springs
	// fight the physics asset's joint limits there and hunch him over). Fade in off the ground, out fast on landing.
	const bool bAirborne = (SM->IsSwinging() || SM->IsFalling() || SM->IsZipping()) && !SM->IsOnWall();
	RigPhysics = FMath::Lerp(RigPhysics, bAirborne ? 1.f : 0.f, 1.f - FMath::Exp(-(bAirborne ? 6.f : 14.f) * DeltaTime));
	if (!bAirborne && RigPhysics < 0.02f) RigPhysics = 0.f;
	AI->PhysicsAlpha = RigPhysics;

	// smooth toward this frame's targets (the web direction itself is not smoothed: the arm must stay on the line)
	const float A = 1.f - FMath::Exp(-10.f * DeltaTime), B = 1.f - FMath::Exp(-6.f * DeltaTime);
	auto L = [](float& X, float Y, float Al) { X = FMath::Lerp(X, Y, Al); };
	L(RigProc.HipFlex, T.HipFlex, A); L(RigProc.KneeBend, T.KneeBend, A); L(RigProc.LegSplit, T.LegSplit, A);
	L(RigProc.SpineTwist, T.SpineTwist, A); L(RigProc.SpineArch, T.SpineArch, A);
	L(RigProc.SpineLean, T.SpineLean, 1.f - FMath::Exp(-5.f * DeltaTime));
	L(RigProc.FistL, T.FistL, A); L(RigProc.FistR, T.FistR, A);
	L(RigProc.WebAim, T.WebAim, SM->IsSwinging() ? A : 0.35f); L(RigProc.ReachAim, T.ReachAim, A);
	if (SM->IsSwinging()) { RigProc.bWebRight = T.bWebRight; RigProc.WebDir = T.WebDir; }
	if (!T.ReachDir.IsNearlyZero()) RigProc.ReachDir = T.ReachDir;
	L(RigTone.Spine, K.Spine, B); L(RigTone.Head, K.Head, B);
	L(RigTone.ArmL, K.ArmL, B); L(RigTone.ArmR, K.ArmR, B); L(RigTone.LegL, K.LegL, B); L(RigTone.LegR, K.LegR, B);
	// wall climb (animator.js climbPose): stride per limb cycle grows with speed, cadence = speed / stride; when he stops
	// the cycle settles with one hand high and the other low
	{
		const bool bClimb = SM->IsOnWall() && V.Size() / M <= 2.f;   // the cling; moving on the wall is the wall run
		const float Cv = V.Size() / M;
		const bool bMoving = bClimb && Cv > 0.3f;
		const float Ls = FMath::Clamp(0.4f + 0.14f * Cv, 0.6f, 0.85f);
		ClimbMoveW = FMath::Lerp(ClimbMoveW, bMoving ? 1.f : 0.f, 1.f - FMath::Exp(-(bMoving ? 8.f : 4.f) * DeltaTime));
		if (bMoving) ClimbPh = FMath::Fmod(ClimbPh + DeltaTime * FMath::Max(Cv, 0.3f) / Ls, 1.f);
		else ClimbPh = FMath::Lerp(ClimbPh, FMath::RoundToFloat(ClimbPh * 2.f) / 2.f, 1.f - FMath::Exp(-3.f * DeltaTime));
		ClimbTime += DeltaTime;
		RigProc.ClimbW = FMath::Lerp(RigProc.ClimbW, bClimb ? 1.f : 0.f, 1.f - FMath::Exp(-(bClimb ? 8.f : 10.f) * DeltaTime));
		if (RigProc.ClimbW < 0.01f && !bClimb) RigProc.ClimbW = 0.f;
		RigProc.ClimbPhase = ClimbPh; RigProc.ClimbStride = Ls; RigProc.ClimbMove = ClimbMoveW; RigProc.ClimbTime = ClimbTime;
		RigProc.ClimbWall = GetCapsuleComponent()->GetScaledCapsuleRadius() + 2.f;   // StepWall keeps the capsule R + 2 cm off the wall
	}
	// perch / zip catch crouch: knees forward, feet under him
	{
		const bool bCrouch = SM->IsPerched() || (SM->IsZipping() && SM->GetZip().Phase == ESpiderZipPhase::Catch);
		RigProc.KneesIn = FMath::Lerp(RigProc.KneesIn, bCrouch ? 1.f : 0.f, 1.f - FMath::Exp(-10.f * DeltaTime));
		if (!bCrouch && RigProc.KneesIn < 0.01f) RigProc.KneesIn = 0.f;
	}
	if (bPureMixamo || bTraversal)
	{   // the suit's own takes exactly as authored: no procedural layer, no limb physics
		FSpiderProcedural Raw;
		Raw.bRaw = true;
		Raw.bGroundFeet = GetSpiderMovement()->IsMovingOnGround();
		Raw.bLockHips = !bTraversal;   // the traversal clips are authored in place under their own root bone
		AI->Proc = Raw;
		AI->PhysicsAlpha = 0.f;
		return;
	}
	AI->Proc = RigProc;
	AI->Tone = RigTone;
}

void ASpiderCharacter::UpdateMixamoAnimation(float DeltaTime)
{
	// one clip per state, each take only for its moment, minimum times against flicker (gamedev skills: animation state
	// machine). Your Mixamo takes: Start Swinging / Run And Swing = swing entries (once, then the swing pose is held),
	// Jumping = the hard landing (from its crouch). Quaternius UAL (CC0): idle, walk, jog, sprint, jump start / loop / land,
	// roll, crouch.
	USpiderMovementComponent* SM = GetSpiderMovement();
	if (!AutoClip.IsNone() && Clip(AutoClip)) { PlayClip(AutoClip, true, 1.f, 0.1f); return; }   // -AutoClip review
	const float Hs = GetVelocity().Size2D() / M, Vz = GetVelocity().Z / M;
	MxGroundT = SM->IsMovingOnGround() ? 0.f : MxGroundT + DeltaTime;
	auto Len = [this](const TCHAR* N) { const UAnimSequence* A = Clip(FName(N)); return A ? A->GetPlayLength() : 0.f; };

	if (SM->IsSwinging() && Clip(SM->GetSwing().bRightHand ? FName("mxSwingR") : FName("mxSwingL")))
	{   // the authored swing cycle (Tools/blender/swing_rig.py), sampled by WHERE he is on the arc — phase -1 just caught
		// behind the anchor .. 0 bottom .. +1 release in front — not by time; the web hand picks the R / L take
		const FSpiderSwing& S = SM->GetSwing();
		const FName Take = S.bRightHand ? FName("mxSwingR") : FName("mxSwingL");
		MxSwingPh = MxSwingT <= 0.f ? S.Phase : FMath::FInterpTo(MxSwingPh, S.Phase, DeltaTime, 12.f);
		MxSwingT += DeltaTime;
		MxAirT = 0.f; MxJumped = false; MxMinVz = 0.f;
		PlayClip(Take, false, 0.f, 0.15f);
		if (USpiderAnimInstance* SAI = Cast<USpiderAnimInstance>(GetMesh()->GetAnimInstance()))
			SAI->SetTime((MxSwingPh * 0.5f + 0.5f) * Len(S.bRightHand ? TEXT("mxSwingR") : TEXT("mxSwingL")) * 0.999f);
		return;
	}
	if (SM->IsSwinging())
	{
		if (MxSwingT <= 0.f)
		{   // entry: diving out of a fast run -> the dive part of Run And Swing; otherwise Start Swinging
			const bool bDive = Hs > 9.f && Clip(FName("mxRun"));
			MxSwingEntry = bDive ? FName("mxRun") : FName("mxSwing");
			const float L = Len(bDive ? TEXT("mxRun") : TEXT("mxSwing"));
			PlayClip(MxSwingEntry, false, 1.f, 0.12f, bDive ? L * 0.22f : 0.f);
			MxSwingEntryEnd = bDive ? L * 0.23f : L * 0.9f;
		}
		MxSwingT += DeltaTime;
		MxAirT = 0.f; MxJumped = false; MxMinVz = 0.f;
		if (MxSwingT < MxSwingEntryEnd) { PlayClip(MxSwingEntry, false, 1.f, 0.12f); return; }
		PlayClip(FName("mxSwing"), false, 0.f, 0.3f, Len(TEXT("mxSwing")) * 0.97f);   // hold the arms-up swing pose
		return;
	}
	MxSwingT = 0.f;
	if (SM->IsOnWall())
	{
		MxAirT = 0.f; MxJumped = false;
		const float Ws = GetVelocity().Size() / M;
		if (SM->GetWall().bFast && Ws > 6.f) PlayClip(FName("ualSprintLoop"), true, 1.2f, 0.15f);   // the wall run (body turned onto the wall)
		else if (Clip(FName("mxClimb")))
		{   // hand-over-hand climb: one cycle = one 0.75 m stride over 32 frames (Tools/blender/swing_rig.py act_climb)
			PlayClip(FName("mxClimb"), true, Ws > 0.3f ? FMath::Clamp(Ws / 0.7f, 0.4f, 4.f) : 0.f, 0.25f);
		}
		else PlayClip(FName("ualCrouchIdleLoop"), true, 1.f, 0.25f);                              // cling
		return;
	}
	const bool bAir = SM->IsFalling() || SM->IsZipping();
	if (bAir)
	{
		MxAirT += DeltaTime; MxMinVz = FMath::Min(MxMinVz, Vz);
		if (MxAirT <= DeltaTime + 1e-4f)
		{
			MxJumped = Vz > 2.f && !SM->IsZipping() && MxGroundT < 0.1f;   // a jump off the ground (a web release is not one)
		}
		// a curb / step drop: stay on the ground clip for a moment instead of flashing the fall
		if (!MxJumped && !SM->IsZipping() && MxAirT < 0.15f && SM->GetTimeSinceRelease() > 0.5f) return;   // (a web release decides its flip on frame 1)
		// just let go of a web with room below and speed: a release flip (front tuck / corkscrew, never the same twice;
		// about one release in four is plain) — otherwise hold the swing's release pose for a beat
		if (MxAirT <= DeltaTime + 1e-4f && !MxJumped && SM->GetTimeSinceRelease() < 0.15f)
		{
			MxFlip = NAME_None;
			if (SM->GetHeightAboveFloorM() > 6.f && Hs > 10.f && FMath::FRand() < 0.75f)
			{
				MxFlip = MxLastFlip == FName("mxFlipFront") ? FName("mxCorkscrew") : FName("mxFlipFront");
				if (!Clip(MxFlip)) MxFlip = NAME_None; else MxLastFlip = MxFlip;
			}
		}
		if (!MxFlip.IsNone() && Clip(MxFlip) && MxAirT < Clip(MxFlip)->GetPlayLength() * 0.97f) { PlayClip(MxFlip, false, 1.f, 0.1f); return; }
		MxFlip = NAME_None;
		if (!MxJumped && SM->GetTimeSinceRelease() < 0.35f && (CurrentClip == FName("mxSwingR") || CurrentClip == FName("mxSwingL"))) return;
		// falling fast: the head-first dive (the body pitches toward the fall in UpdateBody), not a limp fall
		if (Vz < -7.f && MxAirT > 0.25f && Clip(FName("mxDive"))) { PlayClip(FName("mxDive"), true, 1.f, 0.3f); return; }
		if (MxJumped && MxAirT < Len(TEXT("ualJumpStart")) * 0.8f) { PlayClip(FName("ualJumpStart"), false, 1.f, 0.08f); return; }
		PlayClip(FName("ualJumpLoop"), true, 1.f, 0.25f);
		return;
	}
	if (MxAirT > 0.25f)
	{   // landing: very fast -> roll; otherwise the short landing clip
		MxLandStart = 0.f;
		MxLandClip = Hs > 14.f ? FName("ualRoll") : FName("ualJumpLand");
		MxLandT = 0.f;
		PlayClip(MxLandClip, false, 1.f, 0.08f, MxLandStart);
	}
	MxAirT = 0.f; MxMinVz = 0.f; MxJumped = false;
	MxLandT += DeltaTime;
	if (!MxLandClip.IsNone() && Clip(MxLandClip) && MxLandStart + MxLandT < Clip(MxLandClip)->GetPlayLength() * 0.92f) { PlayClip(MxLandClip, false, 1.f, 0.08f); return; }
	MxLandClip = NAME_None;
	if (SM->IsPerched()) { PlayClip(FName("ualCrouchIdleLoop"), true, 1.f, 0.25f); return; }
	// ground loco tier with hysteresis and a minimum hold
	const int32 Want = Hs > (MxTier == 3 ? 8.f : 9.5f) ? 3 : Hs > (MxTier >= 2 ? 3.f : 3.8f) ? 2 : Hs > (MxTier >= 1 ? 0.3f : 0.6f) ? 1 : 0;
	MxTierT += DeltaTime;
	if (Want != MxTier && MxTierT > 0.2f) { MxTier = Want; MxTierT = 0.f; }
	switch (MxTier)
	{
	case 3: PlayClip(FName("ualSprintLoop"), true, FMath::Clamp(Hs / 10.f, 0.8f, 1.4f), 0.2f); return;
	case 2: PlayClip(FName("ualJogFwdLoop"), true, FMath::Clamp(Hs / 5.f, 0.75f, 1.4f), 0.2f); return;
	case 1: PlayClip(FName("ualWalkLoop"), true, FMath::Clamp(Hs / 1.6f, 0.6f, 1.6f), 0.25f); return;
	default: PlayClip(FName("ualIdleLoop"), true, 1.f, 0.3f); return;
	}
}

void ASpiderCharacter::UpdateTraversalAnimation(float DeltaTime)
{
	// the traversal project's own clips on its own model (measured: Tools notes in Docs/SPIDERMAN_CHARACTER_AUDIT.md)
	//   swing  one of three pose ladders per swing (two-handed, one-handed on the web hand, the kick), scrubbed by where he
	//          is on the arc; the entry grab per hand
	//   air    release tricks (apex twist, crazy flip, backflip), a flail after a plain release, the launch leap, then poses
	//          picked by vertical speed and height: rising, apex, falling, reaching for the ground, skydive, head-first
	//          dive, the falling loop
	//   zip    the pull, the flat superman flight, the catch reach, land in perch
	//   walls  body laid on the facade (UpdateBody): run straight up / down, run along leaning toward wall-up, the crawl
	//          and its idle, the jump off
	//   ground idle / jog / run, landings, a roll when he lands running fast
	USpiderMovementComponent* SM = GetSpiderMovement();
	USpiderAnimInstance* SAI = Cast<USpiderAnimInstance>(GetMesh()->GetAnimInstance());
	if (!AutoClip.IsNone() && Clip(AutoClip)) { PlayClip(AutoClip, true, 1.f, 0.1f); return; }
	const float Hs = GetVelocity().Size2D() / M, Vz = GetVelocity().Z / M;
	MxGroundT = SM->IsMovingOnGround() ? 0.f : MxGroundT + DeltaTime;
	auto T = [](const TCHAR* P) { return FName(*FString::Printf(TEXT("tr:%s"), P)); };
	auto Len = [this](FName N) { const UAnimSequence* A = Clip(N); return A ? A->GetPlayLength() : 0.f; };
	if (SAI) SAI->SetExtras({});
	if (CombatT > 0.f && Clip(CombatClip)) { PlayClip(CombatClip, bCombatLoop, CombatRate, 0.08f); return; }   // the boss fight's moves

	if (SM->IsSwinging())
	{
		const FSpiderSwing& S = SM->GetSwing();
		FName Entry = S.bRightHand ? T(TEXT("WebSwinging/Transition/ToSwing/RightHand_Transition")) : T(TEXT("WebSwinging/Transition/ToSwing/LeftHand_Transition"));
		if (MxSwingT <= 0.f)
		{   // a third of the swings open with the web-shot / web-pull move (0.98 s, the arm throws the web and hauls on it)
			MxPullEntry = FMath::FRand() < 0.35f;
			// this swing's style: 40 % two-handed, 40 % one-handed on the web hand, 20 % the kick (never three alike in a row)
			static int32 Same = 0;
			const float R = FMath::FRand();
			const int32 Pick = R < 0.4f ? 0 : R < 0.8f ? 1 : 2;
			Same = Pick == MxLadder ? Same + 1 : 0;
			MxLadder = Same >= 2 ? (Pick + 1) % 3 : Pick;
			if (Same >= 2) Same = 0;
			MxKickRight = FMath::RandBool();
		}
		MxSwingPh = MxSwingT <= 0.f ? S.Phase : FMath::FInterpTo(MxSwingPh, S.Phase, DeltaTime, 8.f);
		MxSwingT += DeltaTime;
		MxAirT = 0.f; MxJumped = false; MxMinVz = 0.f; MxFlip = NAME_None; MxLeap = MxFlail = false; MxSpinClip = NAME_None;
		if (MxPullEntry)
		{   // the animated ones (WebShotSwing_R, WebPullSwing_L_1); the other two of the folder are single poses
			const FName Pull = T(S.bRightHand ? TEXT("WebSwinging/Swings/WebPullSwing/WebShotSwing_R") : TEXT("WebSwinging/Swings/WebPullSwing/WebPullSwing_L_1"));
			if (Len(Pull) > 0.5f) Entry = Pull;
		}
		if (MxSwingT < Len(Entry) * 0.9f) { PlayClip(Entry, false, 1.f, 0.1f); return; }
		// each ladder runs from the back of the arc (feet trailing) to the front (feet up ahead); measured from the poses
		TArray<FName> Ladder;
		if (MxLadder == 1)
		{
			const TCHAR* Hd = S.bRightHand ? TEXT("Right") : TEXT("Left");
			const TCHAR* Sx = S.bRightHand ? TEXT("R") : TEXT("L");
			for (int32 k = 1; k <= 7; ++k) Ladder.Add(T(*FString::Printf(TEXT("WebSwinging/Swings/%sHandSpin/3_%d_%s"), Hd, k, Sx)));
		}
		else if (MxLadder == 2)
		{   // the kick covers the back half and the bottom; the two-handed poses finish the rise
			const TCHAR* Ft = MxKickRight ? TEXT("RightFoot") : TEXT("LeftFoot");
			const TCHAR* Sx = MxKickRight ? TEXT("R") : TEXT("L");
			for (const TCHAR* K : { TEXT("3_2"), TEXT("4_3"), TEXT("5_2") }) Ladder.Add(T(*FString::Printf(TEXT("WebSwinging/Swings/%s/%s_%s"), Ft, K, Sx)));
			Ladder.Add(T(TEXT("WebSwinging/Swings/Straight/6_2"))); Ladder.Add(T(TEXT("WebSwinging/Swings/Straight/7_2")));
		}
		Ladder.RemoveAll([this](const FName& N) { return Clip(N) == nullptr; });
		if (Ladder.Num() < 2)
		{
			Ladder.Reset();
			for (const TCHAR* K : { TEXT("2_2"), TEXT("3_2"), TEXT("4_2"), TEXT("5_2"), TEXT("6_2"), TEXT("7_2") })
				Ladder.Add(T(*FString::Printf(TEXT("WebSwinging/Swings/Straight/%s"), K)));
		}
		const float X = FMath::Clamp(MxSwingPh * 0.5f + 0.5f, 0.f, 1.f) * (Ladder.Num() - 1);
		const int32 I = FMath::Min(FMath::FloorToInt(X), Ladder.Num() - 2);
		PlayClip(Ladder[I], true, 0.f, 0.15f);
		if (SAI && Clip(Ladder[I + 1])) { FSpiderAnimExtra E; E.Seq = Clip(Ladder[I + 1]); E.Weight = X - I; E.FixedTime = 0.f; SAI->SetExtras({ E }); }
		return;
	}
	MxSwingT = 0.f;
	if (!SM->IsZipping()) MxZipFly = NAME_None;

	if (SM->IsZipping())
	{   // pull on the webs (0.41 s), the flight along the path, the reach for the ledge at the catch
		const FSpiderZip& Z = SM->GetZip();
		MxAirT = 0.f; MxJumped = false; MxLeap = MxFlail = false; MxSpinClip = NAME_None;
		const FName Pull = T(TEXT("Zip_To/ZipPull"));
		if (Z.T < Len(Pull) * 0.95f) { PlayClip(Pull, false, 1.f, 0.08f); return; }
		if (!Z.bWallZip && Z.Phase == ESpiderZipPhase::Catch) { PlayClip(T(TEXT("Zip_To/FlyPose_End")), true, 0.f, 0.15f); return; }
		if (MxZipFly.IsNone())
		{   // this zip's flight: the flat superman line, or on a long one a twirl / swirl (the original's Zip_To_FlightType).
			// Single poses are held (rate 0); the animated ones (twirl 0.96 s, swirls 2.3-2.8 s) play through.
			MxZipFly = T(TEXT("Zip_To/FlyPose_Straight"));
			if (!Z.bWallZip && Z.Len > 18.f)
			{
				const float R = FMath::FRand();
				if (R < 0.2f) MxZipFly = T(TEXT("Zip_To/HorizontalSwirl"));
				else if (R < 0.4f) MxZipFly = T(TEXT("Unsorted/VerticalSwirl1"));
				else if (R < 0.55f) MxZipFly = T(TEXT("Unsorted/FlyPoseTwirl"));
				if (!Clip(MxZipFly)) MxZipFly = T(TEXT("Zip_To/FlyPose_Straight"));
			}
		}
		const bool bAnimatedFly = Len(MxZipFly) > 0.3f;
		PlayClip(MxZipFly, true, bAnimatedFly ? 1.f : 0.f, 0.18f);
		return;
	}

	if (SM->IsOnWall())
	{
		MxAirT = 0.f; MxJumped = false; MxLeap = MxFlail = false;
		const FSpiderWall& W = SM->GetWall();
		const FVector N = W.Normal;
		const FVector V = GetVelocity();
		const FVector Along = V - N * (V | N);
		const float Ws = Along.Size() / M;
		if (W.bAuto)
		{   // the wall run, body on the facade facing the run: straight up / down = the run; along the wall = the wall run that
			// leans toward wall-up (against the pull down the wall)
			const FVector H = Along.GetSafeNormal();
			if (FMath::Abs(H.Z) > 0.6f || H.IsNearlyZero()) { PlayClip(T(TEXT("Locomotion/Running")), true, FMath::Clamp(Ws / 8.f, 0.8f, 1.5f), 0.12f); return; }
			const bool bUpOnRight = (FVector::CrossProduct(N, H) | FVector::UpVector) > 0.f;
			PlayClip(T(bUpOnRight ? TEXT("WallRunning/WallRun_Right") : TEXT("WallRunning/WallRun_Left")), true, FMath::Clamp(Ws / 9.f, 0.8f, 1.6f), 0.12f);
			return;
		}
		if (Ws > 0.3f)
		{   // the body keeps its head up the wall (UpdateBody), so the crawl clip is picked by where he moves relative to it:
			// forward / back / left / right and the four diagonals (the original's WallRunCrawl_BS)
			const FVector Up = (FVector::UpVector - N * (FVector::UpVector | N)).GetSafeNormal();
			const FVector Rg = FVector::CrossProduct(N, Up).GetSafeNormal();
			const float Fw = (Along | Up) / M, Rt = (Along | Rg) / M;
			static const TCHAR* Dir8[] = { TEXT("F"), TEXT("FR"), TEXT("R"), TEXT("BR"), TEXT("B"), TEXT("BL"), TEXT("L"), TEXT("FL") };
			const int32 Sector = (FMath::RoundToInt(FMath::RadiansToDegrees(FMath::Atan2(Rt, Fw)) / 45.f) + 8) % 8;
			// hysteresis: stay on the current direction until the new one has held a moment (no flicker at the sector edges)
			if (Sector != MxCrawlDir) { MxCrawlDirT += DeltaTime; if (MxCrawlDirT > 0.12f || MxCrawlDir < 0) { MxCrawlDir = Sector; MxCrawlDirT = 0.f; } }
			else MxCrawlDirT = 0.f;
			FName Crawl = T(*FString::Printf(TEXT("WallRunning/LowCrawl_%s"), Dir8[MxCrawlDir]));
			if (!Clip(Crawl)) Crawl = T(TEXT("WallRunning/LowCrawl_F"));
			PlayClip(Crawl, true, FMath::Clamp(Ws / 2.f, 0.5f, 3.f), 0.2f);
			MxLastCrawlDir = MxCrawlDir;
			return;
		}
		if (MxCrawlDir >= 0) { MxLastCrawlDir = MxCrawlDir; MxCrawlDir = -1; }
		{   // the climb idle for the way he was last moving (back / left / right), else the up-the-wall breathing one
			static const TCHAR* Idle[] = { TEXT("LowCrawl_LF"), TEXT("LowCrawl_LF"), TEXT("CrawlIdle_R"), TEXT("CrawlIdle_R"), TEXT("CrawlIdle_B"), TEXT("CrawlIdle_L"), TEXT("CrawlIdle_L"), TEXT("LowCrawl_LF") };
			FName I = T(*FString::Printf(TEXT("WallRunning/Idles/%s"), Idle[FMath::Clamp(MxLastCrawlDir, 0, 7)]));
			if (!Clip(I)) I = T(TEXT("WallRunning/Idles/LowCrawl_LF"));
			PlayClip(I, true, 1.f, 0.3f);
		}
		return;
	}

	if (SM->IsFalling() && SM->GetWallLaunchT() < 0.7f)
	{
		const FName J = T(SM->IsWallLaunchRight() ? TEXT("WallRunning/Jumps/JumpFromRun_R") : TEXT("WallRunning/Jumps/JumpFromRun_L"));
		if (Clip(J) && SM->GetWallLaunchT() < Clip(J)->GetPlayLength() * 0.9f) { MxAirT = 0.3f; PlayClip(J, false, 1.f, 0.08f); return; }
	}
	if (SM->IsFalling())
	{
		MxAirT += DeltaTime; MxMinVz = FMath::Min(MxMinVz, Vz);
		const float Hm = SM->GetHeightAboveFloorM();
		if (MxAirT <= DeltaTime + 1e-4f)
		{
			MxJumped = Vz > 2.f && MxGroundT < 0.1f;
			MxFlip = NAME_None;
			MxLeap = !bWasSwinging && SM->GetZip().bPointLaunch && SM->GetTimeSinceRelease() < 0.15f;
			MxFlail = false;
			if (!MxJumped && !MxLeap && bWasSwinging && SM->GetTimeSinceRelease() < 0.15f)
			{
				if (Hm > 6.f && Hs > 10.f && FMath::FRand() < 0.75f)
				{   // release trick on the web hand's side, never the same twice; the long ones only with the height for them
					const bool bR = SM->GetSwing().bRightHand;
					TArray<FName> Opts;
					if (MxLastFlip != FName("twist")) Opts.Add(FName("twist"));
					if (MxLastFlip != FName("flip") && Hm > 12.f) Opts.Add(FName("flip"));
					if (MxLastFlip != FName("back") && Hm > 22.f && Vz > 4.f) Opts.Add(FName("back"));
					if (Opts.Num())
					{
						const FName K = Opts[FMath::RandRange(0, Opts.Num() - 1)];
						MxFlip = K == FName("twist") ? T(bR ? TEXT("WebSwinging/Transition/FromSwing/ApexTwist/Final/ApexTwist_R_F") : TEXT("WebSwinging/Transition/FromSwing/ApexTwist/Final/ApexTwist_L_F"))
							: K == FName("flip") ? T(bR ? TEXT("WebSwinging/Transition/FromSwing/ForwardRollFlip/Final/CrazyFlip_F_R") : TEXT("WebSwinging/Transition/FromSwing/ForwardRollFlip/Final/CrazyFlip_F_L"))
							: T(TEXT("WebSwinging/Transition/FromSwing/FlipToApex/BackflipToApex"));
						MxLastFlip = K;
						if (!Clip(MxFlip)) MxFlip = NAME_None;
					}
				}
				MxFlail = MxFlip.IsNone() && Hs > 8.f;   // a plain release at speed: arms and legs flail for a moment
				if (MxFlail) MxFlailClip = T(FMath::FRand() < 0.6f ? TEXT("Unsorted/MyFlail1") : TEXT("Unsorted/Flair"));   // quick flail (1.0 s) or the long one (2.45 s)
				// a spin / swirl in the long ones: only with the height and speed for it, and not after a flip
				if (MxFlip.IsNone() && Hm > 12.f && Hs > 12.f && FMath::FRand() < 0.4f)
				{
					const float R = FMath::FRand();
					MxSpinClip = T(R < 0.4f ? TEXT("Unsorted/FlyPoseTwirl") : R < 0.7f ? TEXT("Unsorted/VerticalSwirl1") : TEXT("Zip_To/HorizontalSwirl"));
					if (!Clip(MxSpinClip)) MxSpinClip = NAME_None;
					MxSpinAt = MxFlail ? 0.75f : 0.35f;   // after the flail
				}
			}
		}
		if (!MxFlip.IsNone() && MxAirT < Len(MxFlip) * 0.95f) { PlayClip(MxFlip, false, 1.f, 0.1f); return; }
		if (!MxJumped && !MxLeap && MxAirT < 0.15f && SM->GetTimeSinceRelease() > 0.5f) return;   // a curb drop
		if (MxLeap && MxAirT < 0.7f && Vz > 0.f) { PlayClip(T(TEXT("WebSwinging/Transition/FromSwing/Dynamic/DynamicLeap")), true, 0.f, 0.12f); return; }
		if (MxFlail && MxAirT < 0.7f) { PlayClip(Clip(MxFlailClip) ? MxFlailClip : T(TEXT("Unsorted/MyFlail1")), true, 1.3f, 0.12f); return; }
		if (!MxSpinClip.IsNone() && MxAirT >= MxSpinAt && MxAirT < MxSpinAt + Len(MxSpinClip) * 0.95f && Vz > -14.f && Hm > 6.f)
		{ PlayClip(MxSpinClip, false, 1.f, 0.15f); return; }   // the spin / swirl plays through once
		// the air pose by vertical speed and height (the original's BS_Airtime): rising arms up, the apex, falling, reaching
		// for the ground when it is close, skydive when falling fast, head-first when diving steeply; a long slow fall loops
		FName Pose = T(TEXT("AirTime/Apex_F"));
		float Rate = 0.f;
		if (Vz < -18.f && MxAirT > 0.6f && -Vz > 1.5f * Hs) Pose = T(TEXT("AirTime/StraightDive"));
		else if (Vz < -8.f && MxAirT > 0.3f) Pose = Hm < 5.f ? T(TEXT("AirTime/AirPose_Low_F")) : T(TEXT("AirTime/SkyDivePose_F"));
		else if (Vz < -2.f) Pose = Hm < 3.5f ? T(TEXT("AirTime/AirPose_Low_F")) : T(TEXT("AirTime/AirPose_Low"));
		else if (Vz > 3.f) Pose = T(TEXT("AirTime/AirPose_High"));
		if (MxAirT > 1.2f && Vz < -2.f && Vz > -8.f && Hs < 6.f && Hm > 3.5f) { Pose = T(TEXT("Unsorted/Falling_Idle")); Rate = 1.f; }
		PlayClip(Pose, true, Rate, 0.3f);
		return;
	}

	if (MxAirT > 0.25f)
	{   // landing: running fast = a roll that keeps the momentum; otherwise hard -> the full landing, else the short one
		if (Hs > 8.f) MxLandClip = MxMinVz < -10.f ? T(TEXT("Unsorted/RollForward1")) : T(TEXT("Unsorted/SmallRoll"));
		else MxLandClip = MxMinVz < -14.f ? T(TEXT("Land/LAnd_F")) : T(TEXT("Land/Land"));
		MxLandT = 0.f;
		PlayClip(MxLandClip, false, Hs > 8.f ? 1.3f : 1.f, 0.08f);
	}
	MxAirT = 0.f; MxMinVz = 0.f; MxJumped = false; MxFlip = NAME_None; MxLeap = MxFlail = false; MxSpinClip = NAME_None;
	MxLandT += DeltaTime;
	const bool bRoll = MxLandClip == T(TEXT("Unsorted/RollForward1")) || MxLandClip == T(TEXT("Unsorted/SmallRoll"));
	if (!MxLandClip.IsNone() && MxLandT < Len(MxLandClip) * (bRoll ? 0.85f / 1.3f : 0.85f) && (Hs < 6.f || bRoll)) { PlayClip(MxLandClip, false, bRoll ? 1.3f : 1.f, 0.08f); return; }
	MxLandClip = NAME_None;
	// perched after a zip: straight into the crouch, hands down between the feet (LandInPerch flings the arms out wide
	// for 2.5 s: it read as a frog, so it is not used)
	if (SM->IsPerched()) { PlayClip(T(TEXT("Locomotion/Idle/Perch_F")), true, 1.f, 0.22f); return; }
	const int32 Want = Hs > (MxTier == 3 ? 6.5f : 7.5f) ? 3 : Hs > (MxTier >= 2 ? 0.6f : 1.0f) ? 2 : 0;
	MxTierT += DeltaTime;
	if (Want != MxTier && MxTierT > 0.2f) { MxTier = Want; MxTierT = 0.f; }
	switch (MxTier)
	{
	case 3: PlayClip(T(TEXT("Locomotion/Running")), true, FMath::Clamp(Hs / 8.f, 0.8f, 1.4f), 0.2f); return;
	case 2: PlayClip(T(TEXT("Locomotion/Jog_Forward1")), true, FMath::Clamp(Hs / 4.f, 0.5f, 1.5f), 0.2f); return;
	default:
		if (bInFight) { PlayClip(T(TEXT("Combat/ualPunchEnter")), false, 1.f, 0.25f); return; }   // fists up, not arms out
		PlayClip(T(TEXT("Locomotion/Idle/Ground_Idle")), true, 1.f, 0.3f); return;
	}
}
