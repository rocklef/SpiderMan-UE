#include "TrailerDirector.h"
#include "SpiderMovementComponent.h"
#include "CineCameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "CityLife.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace
{
	void CVar(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name)) V->Set(Value, ECVF_SetByConsole);
	}
	const TCHAR* ShotName(int32 S)
	{
		static const TCHAR* N[] = {TEXT("establish"), TEXT("groundpass"), TEXT("crowdlow"), TEXT("herofront"), TEXT("side"), TEXT("drone"), TEXT("dronehigh"), TEXT("stunt"), TEXT("street")};
		return N[FMath::Clamp(S, 0, 8)];
	}
}

ATrailerDirector::ATrailerDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;   // after the hero and the city life moved this frame
	Cam = CreateDefaultSubobject<UCineCameraComponent>(TEXT("Cine"));
	RootComponent = Cam;
}

void ATrailerDirector::BeginPlay()
{
	Super::BeginPlay();
	FParse::Value(FCommandLine::Get(), TEXT("TrailerSeconds="), Seconds);
	bCapture = !FParse::Param(FCommandLine::Get(), TEXT("NoCapture"));
	bInspect = FParse::Param(FCommandLine::Get(), TEXT("Inspect"));
	// ultra: cinematic scalability, supersampled TSR, film motion blur and depth of field, fully streamed textures
	if (GEngine) GEngine->Exec(GetWorld(), TEXT("scalability cinematic"));
	CVar(TEXT("r.ScreenPercentage"), TEXT("150"));
	CVar(TEXT("r.MotionBlurQuality"), TEXT("4"));
	CVar(TEXT("r.MotionBlur.Max"), TEXT("6"));
	CVar(TEXT("r.MotionBlur.Amount"), TEXT("0.65"));
	CVar(TEXT("r.DepthOfFieldQuality"), TEXT("4"));
	CVar(TEXT("r.Tonemapper.Sharpen"), TEXT("0.6"));
	CVar(TEXT("r.Streaming.FullyLoadUsedTextures"), TEXT("1"));
	CVar(TEXT("r.Streaming.PoolSize"), TEXT("4000"));

	Cam->Filmback.SensorWidth = 23.76f;
	Cam->Filmback.SensorHeight = 13.365f;
	Cam->FocusSettings.FocusMethod = ECameraFocusMethod::Tracking;
	Cam->FocusSettings.bSmoothFocusChanges = true;
	Cam->FocusSettings.FocusSmoothingInterpSpeed = 6.f;
	FPostProcessSettings& P = Cam->PostProcessSettings;
	P.bOverride_BloomIntensity = true; P.BloomIntensity = 0.9f;
	P.bOverride_VignetteIntensity = true; P.VignetteIntensity = 0.5f;
	P.bOverride_FilmGrainIntensity = true; P.FilmGrainIntensity = 0.12f;
	P.bOverride_SceneFringeIntensity = true; P.SceneFringeIntensity = 0.7f;
	P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(1.08f, 1.06f, 1.f, 1.f);
	P.bOverride_ColorContrast = true; P.ColorContrast = FVector4(1.1f, 1.1f, 1.1f, 1.f);
	P.bOverride_ColorGainHighlights = true; P.ColorGainHighlights = FVector4(1.04f, 1.f, 0.94f, 1.f);   // warm highlights
	P.bOverride_ColorGainShadows = true; P.ColorGainShadows = FVector4(0.94f, 0.99f, 1.06f, 1.f);       // cool shadows
	P.bOverride_MotionBlurAmount = true; P.MotionBlurAmount = 0.65f;
	P.bOverride_MotionBlurMax = true; P.MotionBlurMax = 6.f;
	Cam->PostProcessBlendWeight = 1.f;
	UE_LOG(LogTemp, Display, TEXT("SB_SHOT director up: %.0f s, capture=%d"), Seconds, bCapture);
}

FVector ATrailerDirector::Clear(const FVector& From, const FVector& To) const
{
	// keep the camera out of walls: pull it in along the line from the hero
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(TrailerCam), false, Hero.Get());
	if (GetWorld()->SweepSingleByChannel(H, From, To, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(35.f), Q))
		return H.Location;
	return To;
}

bool ATrailerDirector::PlantGround(float HeightCm, float LeadS)
{
	// a camera standing on the street ahead of him: he flies over it, the crowd and traffic fill the frame
	const FVector P = Hero->GetActorLocation();
	FVector V = Hero->GetVelocity(); V.Z = 0.f;
	if (V.SizeSquared() < 400.f * 400.f) return false;
	for (float Lead : {LeadS, LeadS * 0.6f})
	{
		const FVector Ahead = P + V * Lead + FVector::CrossProduct(V.GetSafeNormal(), FVector::UpVector) * Side * FMath::FRandRange(350.f, 650.f);
		FHitResult H;
		if (!GetWorld()->LineTraceSingleByChannel(H, FVector(Ahead.X, Ahead.Y, 3000.f), FVector(Ahead.X, Ahead.Y, -1000.f), ECC_Visibility)) continue;
		if (H.ImpactPoint.Z > 150.f) continue;   // a roof or a deck, not the street
		const FVector C = H.ImpactPoint + FVector(0, 0, HeightCm);
		FHitResult Los;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(TrailerLos), false, Hero.Get());
		if (GetWorld()->LineTraceSingleByChannel(Los, C, P, ECC_Visibility, Q)) continue;   // he must be visible from there
		Fixed = C;
		return true;
	}
	return false;
}

void ATrailerDirector::StartShot(EShot Type, float Duration)
{
	const USpiderMovementComponent* SMv = Cast<USpiderMovementComponent>(Hero->GetCharacterMovement());
	const bool bLow = SMv && SMv->GetHeightAboveFloorM() < 15.f;
	if (Type == EShot::GroundPass && !(bLow && PlantGround(170.f, 1.7f))) Type = EShot::Street;
	if (Type == EShot::CrowdLow && !(bLow && PlantGround(55.f, 1.4f))) Type = EShot::Street;
	if (Type == EShot::Street)
	{   // the sidewalk below him: a slow dolly down the avenue through the traffic and the crowd, he swings overhead
		const FVector P = Hero->GetActorLocation();
		FHitResult H;
		const FVector Sd = FVector::CrossProduct(Hero->GetVelocity().GetSafeNormal2D(), FVector::UpVector) * Side;
		const FVector Base = P + Sd * 300.f;
		if (GetWorld()->LineTraceSingleByChannel(H, FVector(Base.X, Base.Y, P.Z), FVector(Base.X, Base.Y, -1000.f), ECC_Visibility) && H.ImpactPoint.Z < 150.f)
			Fixed = H.ImpactPoint + FVector(0, 0, 170.f);
		else Type = EShot::Drone;   // over rooftops: no street under him
	}
	if (Type == Shot && Type != EShot::Establish) Type = Type == EShot::Side ? EShot::Drone : EShot::Side;   // never the same shot twice in a row
	Shot = Type; ShotT = 0.f; ShotLen = Duration; bSnap = true;
	FVector V = Hero->GetVelocity(); V.Z = 0.f;
	Dir = V.SizeSquared() > 100.f ? V.GetSafeNormal() : Hero->GetActorForwardVector();
	if (Type == EShot::Establish) Fixed = Hero->GetActorLocation();
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), Type == EShot::Stunt ? 0.45f : 1.f);
	LastShot = Shot; RigR = 0.f; Blocked = 0;
	ApplyLook(Type);
	UE_LOG(LogTemp, Display, TEXT("SB_SHOT frame=%d t=%.2f type=%s len=%.1f"), Frame, TotalT, ShotName((int32)Type), Duration);
}

void ATrailerDirector::ApplyLook(EShot Type)
{
	// lens + aperture per shot: wides deep, heroes shallow
	float Focal = 28.f, Ap = 5.6f;
	switch (Type)
	{
	case EShot::Establish: Focal = 24.f; Ap = 8.f; break;
	case EShot::GroundPass: Focal = 20.f; Ap = 8.f; break;
	case EShot::CrowdLow: Focal = 14.f; Ap = 11.f; break;
	case EShot::Street: Focal = 24.f; Ap = 4.f; break;
	case EShot::HeroFront: Focal = 30.f; Ap = 2.0f; break;
	case EShot::Side: Focal = 50.f; Ap = 2.8f; break;
	case EShot::Drone: Focal = 32.f; Ap = 5.6f; break;
	case EShot::DroneHigh: Focal = 26.f; Ap = 8.f; break;
	case EShot::Stunt: Focal = 35.f; Ap = 1.8f; break;
	}
	Cam->SetCurrentFocalLength(Focal);
	Cam->CurrentAperture = Ap;
	Cam->FocusSettings.TrackingFocusSettings.ActorToTrack = Hero.Get();
}

void ATrailerDirector::PickNext()
{
	// the cut rhythm: alternate scale (street / close / wide) so every cut reads
	static const EShot Order[] = {EShot::Street, EShot::HeroFront, EShot::Drone, EShot::Side, EShot::GroundPass, EShot::HeroFront, EShot::DroneHigh, EShot::CrowdLow, EShot::Side, EShot::Drone};
	static const float Len[] = {2.4f, 2.2f, 2.6f, 2.4f, 2.4f, 2.0f, 2.8f, 2.4f, 2.2f, 2.4f};
	const USpiderMovementComponent* SM = Cast<USpiderMovementComponent>(Hero->GetCharacterMovement());
	const int32 i = Playlist++ % UE_ARRAY_COUNT(Order);
	EShot Next = Order[i];
	if (SM && SM->IsOnWall()) Next = EShot::Drone;   // on a wall: a wide
	Side = -Side;
	StartShot(Next, Len[i]);
}

void ATrailerDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Hero.IsValid()) { Hero = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0)); if (!Hero.IsValid()) return; StartShot(EShot::Establish, 4.2f); }
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (PC && PC->GetViewTarget() != this) PC->SetViewTarget(this);

	const float Dt = FApp::GetDeltaTime();   // real (undilated) step: shot timing and camera motion run in film time
	if (bInspect) { TickInspect(Dt); return; }
	const bool bWasWarm = TotalT <= Warmup;
	TotalT += Dt; ShotT += Dt; StuntCool -= Dt;
	if (bWasWarm && TotalT > Warmup) { Playlist = 0; StartShot(EShot::Establish, 3.2f); }   // the film starts with capture
	const FVector P = Hero->GetActorLocation();
	const FVector Vel = Hero->GetVelocity();
	const USpiderMovementComponent* SM = Cast<USpiderMovementComponent>(Hero->GetCharacterMovement());

	// a web-release flip high over the street: slow-motion orbit (interrupts the current shot)
	if (SM && Stunts < 3 && Shot != EShot::Stunt && Shot != EShot::Establish && StuntCool <= 0.f && ShotT > 0.8f && SM->GetTimeSinceRelease() < 0.06f
		&& SM->GetHeightAboveFloorM() > 8.f && Vel.Size() > 1200.f)
	{
		StuntCool = 14.f; ++Stunts;
		StartShot(EShot::Stunt, 1.8f);
	}
	else if (ShotT >= ShotLen && TotalT > Warmup) PickNext();

	const float A = FMath::Clamp(ShotT / FMath::Max(ShotLen, 0.1f), 0.f, 1.f);
	const FVector SideV = FVector::CrossProduct(Dir, FVector::UpVector) * Side;
	FVector WantPos = CamPos, WantLook = P;
	// moving shots are a rig on him: only the offset from him is smoothed, so his 20-40 m/s can never drag the camera
	// behind; planted shots (street, ground) are world positions
	bool bRig = true;
	FVector WantOff = Offset, WantLookOff = FVector::ZeroVector;
	float Stiff = 6.f;
	switch (Shot)
	{
	case EShot::Establish:
	{   // crane up behind him as he launches over the avenue
		const float E = FMath::InterpEaseInOut(0.f, 1.f, A, 2.f);
		WantOff = -Dir * FMath::Lerp(500.f, 1400.f, E) + SideV * 250.f + FVector(0, 0, FMath::Lerp(-100.f, 900.f, E));
		WantLookOff = Dir * FMath::Lerp(600.f, 300.f, E);
		Stiff = 30.f;
		break;
	}
	case EShot::HeroFront:
		WantOff = Dir * FMath::Lerp(700.f, 520.f, A) + SideV * 170.f + FVector(0, 0, -90.f); Stiff = 10.f; break;
	case EShot::Side:
		WantOff = SideV * 750.f - Dir * 100.f + FVector(0, 0, 40.f); WantLookOff = Dir * 100.f; Stiff = 10.f; break;
	case EShot::Drone:
		WantOff = -Dir * 1000.f + SideV * 350.f + FVector(0, 0, 650.f); WantLookOff = Dir * 150.f; Stiff = 6.f; break;
	case EShot::DroneHigh:
		WantOff = -Dir * 1700.f + SideV * 700.f + FVector(0, 0, 1500.f); Stiff = 5.f; break;
	case EShot::Stunt:
	{   // orbit him while time crawls
		const float Ang = (-70.f + 150.f * A) * Side;
		WantOff = Dir.RotateAngleAxis(Ang, FVector::UpVector) * 480.f + FVector(0, 0, 60.f); Stiff = 40.f;
		if (ShotT >= ShotLen - Dt) UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.f);
		break;
	}
	case EShot::GroundPass: case EShot::CrowdLow:
		bRig = false; WantPos = Fixed; WantLook = P + Vel * 0.1f; break;
	case EShot::Street:   // city-mass B-roll: a slow dolly down the avenue at eye height, the traffic and crowd in frame
		bRig = false; WantPos = Fixed + Dir * (ShotT * 150.f); WantLook = WantPos + Dir * 3000.f + FVector(0, 0, 250.f); break;
	}
	if (bRig)
	{
		if (bSnap) { Offset = WantOff; LookOff = WantLookOff; }
		const float K = 1.f - FMath::Exp(-Stiff * Dt);
		Offset = FMath::Lerp(Offset, WantOff, K);
		LookOff = FMath::Lerp(LookOff, WantLookOff, K);
		// walls: the rig slides in along its own line (instantly in, slowly back out) and never jumps sides; if a wall
		// keeps it pinned close for a few frames, cut to another shot instead
		const float Want = Offset.Size();
		const float Free = FVector::Dist(Clear(P, P + Offset), P);
		if (bSnap || Free < RigR || RigR <= 0.f) RigR = Free; else RigR = FMath::Lerp(RigR, Free, 1.f - FMath::Exp(-3.f * Dt));
		CamPos = P + Offset.GetSafeNormal() * RigR;
		Blocked = (RigR < 0.5f * Want) ? Blocked + 1 : 0;
		LookAt = P + LookOff;
	}
	else
	{
		if (bSnap) { CamPos = WantPos; LookAt = WantLook; }
		CamPos = WantPos;
		LookAt = FMath::Lerp(LookAt, WantLook, 1.f - FMath::Exp(-25.f * Dt));
	}
	// a camera inside a building (or pinned against one) never reaches the film: cut to a wide drone instead
	FCollisionQueryParams OQ(SCENE_QUERY_STAT(TrailerInside), false, Hero.Get());
	const bool bInside = GetWorld()->OverlapAnyTestByChannel(CamPos, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(25.f), OQ);
	if ((Blocked >= 3 || bInside) && !bSnap && Shot != EShot::Drone)
	{
		StartShot(EShot::Drone, FMath::Max(1.6f, ShotLen - ShotT));
		Offset = -Dir * 1000.f + FVector(0, 0, 650.f); RigR = 0.f; LookAt = P;
		CamPos = P + Offset.GetSafeNormal() * FVector::Dist(Clear(P, P + Offset), P);
	}
	const bool bCut = bSnap;
	bSnap = false;
	SetActorLocationAndRotation(CamPos, (LookAt - CamPos).Rotation());
	if (bCut && PC && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();   // no motion blur / TSR history across a cut
	if (Frame % 10 == 0 && FParse::Param(FCommandLine::Get(), TEXT("SBDebug")))
	{   // framing check (-SBDebug): how far he is and how far off the lens axis (deg); was the camera pulled in by a wall
		const FVector ToHero = P - CamPos;
		const float Off = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(ToHero.GetSafeNormal(), (LookAt - CamPos).GetSafeNormal())));
		UE_LOG(LogTemp, Display, TEXT("SB_FRAME f=%d %s dist=%.1fm off=%.0fdeg want-cam=%.1fm heroZ=%.0f camZ=%.0f"), Frame, ShotName((int32)Shot),
			ToHero.Size() / 100.f, Off, bRig ? FVector::Dist(P + WantOff, CamPos) / 100.f : 0.f, P.Z / 100.f, CamPos.Z / 100.f);
	}

	// capture after the warmup (streaming, exposure, Lumen settle); stop at the end
	if (bCapture && TotalT > Warmup)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / FString::Printf(TEXT("trailer/F%05d.png"), Frame)), false, false);
		++Frame;
	}
	else if (!bCapture) ++Frame;
	if (TotalT > Warmup + Seconds) FGenericPlatformMisc::RequestExit(false);
}

void ATrailerDirector::TickInspect(float Dt)
{
	// every 1.6 s a new storefront: stand at the curb (4.5 m out from the walk line), 1.7 m up, facing the shops;
	// frame A at 0.8 s looks level (shops, awnings, ground-floor signs), frame B at 1.5 s tilts up 32 deg (boards above)
	ACityLife* Life = nullptr;
	for (TActorIterator<ACityLife> It(GetWorld()); It; ++It) { Life = *It; break; }
	TotalT += Dt;
	if (!Life || TotalT < Warmup) return;
	ShotT += Dt;
	FVector Pos, To;
	if (!Life->SampleShopfront(Stop * 13 + 5, FMath::Frac(Stop * 0.137f + 0.07f), 450.f, Pos, To)) return;
	Pos.Z += 170.f;
	float Pitch = ShotT < 1.1f ? 4.f : 32.f;
	float ShotYaw = To.Rotation().Yaw;
	if (FParse::Param(FCommandLine::Get(), TEXT("InspectWalk")))
	{   // street furniture: stand on the walk 2.5 m from the curb, look along the sidewalk (A) and back the other way (B)
		Pos += To * 250.f;
		ShotYaw += ShotT < 1.1f ? 70.f : -110.f;
		Pitch = -10.f;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("InspectCars")))
	{   // traffic: follow a car from its front quarter (A) and its rear quarter (B), 6.5 m off, 1.5 m up
		FVector CP; float CY;
		if (Life->CarPose(Stop, CP, CY))
		{
			const float Off = ShotT < 1.1f ? 40.f : 150.f;
			Pos = CP + FRotator(0.f, CY + Off, 0.f).Vector() * 650.f + FVector(0, 0, 150.f);
			const FRotator Look = (CP + FVector(0, 0, 70.f) - Pos).Rotation();
			ShotYaw = Look.Yaw; Pitch = Look.Pitch;
			Cam->FocusSettings.FocusMethod = ECameraFocusMethod::Manual;
			Cam->FocusSettings.ManualFocusDistance = FVector::Dist(Pos, CP);
		}
	}
	SetActorLocationAndRotation(Pos, FRotator(Pitch, ShotYaw, 0.f));
	Cam->SetCurrentFocalLength(FParse::Param(FCommandLine::Get(), TEXT("InspectCars")) ? 28.f : 18.f); Cam->CurrentAperture = 11.f;
	APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0);
	if (PC && ShotT < Dt * 1.5f && PC->PlayerCameraManager) PC->PlayerCameraManager->SetGameCameraCutThisFrame();
	auto Shot2 = [&](const TCHAR* Tag)
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir() / FString::Printf(TEXT("inspect/S%02d_%s.png"), Stop, Tag)), false, false);
		UE_LOG(LogTemp, Display, TEXT("SB_INSPECT stop=%d %s pos=(%.0f,%.0f,%.0f) yaw=%.0f"), Stop, Tag, Pos.X / 100.f, Pos.Y / 100.f, Pos.Z / 100.f, To.Rotation().Yaw);
	};
	if (ShotT - Dt < 0.8f && ShotT >= 0.8f)
	{
		Shot2(TEXT("shop"));
		// layer probe: rays at sign height and window height; list every surface each ray passes through
		for (float Z : {380.f, 330.f, 200.f})
		{
			const FVector From = Pos, Dir2 = (FVector(Pos.X, Pos.Y, Pos.Z - 170.f + Z) + To * 800.f - Pos).GetSafeNormal();
			FVector Start = From; FCollisionQueryParams Q(SCENE_QUERY_STAT(Layers), true); Q.bReturnFaceIndex = true;
			FString Line;
			for (int32 k = 0; k < 5; ++k)
			{
				FHitResult H;
				if (!GetWorld()->LineTraceSingleByChannel(H, Start, Start + Dir2 * 1500.f, ECC_Visibility, Q)) break;
				const UPrimitiveComponent* C = H.GetComponent();
				int32 Sec = 0; UMaterialInterface* Mat = C ? C->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Sec) : nullptr;
				Line += FString::Printf(TEXT(" | %.1fcm %s [%s]"), FVector::Dist(From, H.ImpactPoint), C ? *C->GetOwner()->GetName() : TEXT("?"), Mat ? *Mat->GetName() : TEXT("-"));
				Q.AddIgnoredComponent(C);
				Start = H.ImpactPoint - Dir2 * 5.f;
			}
			UE_LOG(LogTemp, Display, TEXT("SB_LAYERS stop=%d z=%.0f%s"), Stop, Z, *Line);
		}
	}
	if (ShotT - Dt < 1.5f && ShotT >= 1.5f) Shot2(TEXT("signs"));
	if (ShotT >= 1.6f) { ShotT = 0.f; if (++Stop >= 24) FGenericPlatformMisc::RequestExit(false); }
}
