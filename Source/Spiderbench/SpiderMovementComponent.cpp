#include "SpiderMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

namespace
{
	constexpr float M = 100.f;            // cm per metre
	// --- constants from traversal.js (metres / seconds) ---
	constexpr float G = 24.f, GS = 29.f;   // gravity in the air / while swinging
	constexpr float RUN = 9.8f;
	constexpr float VMAX = 56.f;
	constexpr float CHAIN_BUF = 1.8f, CHAIN_CAP = 3.f, CHAIN_REL = 2.2f;
	constexpr int32 CHAIN_MAX = 8;
	constexpr float SWING_JUMP = 6.5f, SWING_JUMP_UP = 16.f, SWING_JUMP_VY = 22.f;
	constexpr float REL_NOTRICK = 5.5f, REL_UP = 9.f, REL_UP_VY = 16.f;
	constexpr float SWING_DIP = 6.f, SWING_GAIN = 5.f;
	constexpr float WEB_STRETCH = 0.03f, WEB_DAMP = 1.6f;
	const float WEB_K = FMath::Square(2.f * PI * 2.4f);
	constexpr float RELEASE_BOOST = 2.5f;
	constexpr float SWING_DRAG = 0.0016f;
	constexpr float PUMP_MAX_ANG = 1.15f;
	constexpr float JUMP = 11.2f, JUMP_MAX = 19.5f;

	float Damp(float A, float B, float Rate, float Dt) { return A + (B - A) * (1.f - FMath::Exp(-Rate * Dt)); }
}

USpiderMovementComponent::USpiderMovementComponent()
{
	GravityScale = G / 9.81f;
	MaxWalkSpeed = RUN * M;
	MaxAcceleration = 4000.f;
	BrakingDecelerationWalking = 3000.f;
	GroundFriction = 8.f;
	JumpZVelocity = JUMP * M;
	AirControl = 0.5f;
	BrakingDecelerationFalling = 0.f;
	FallingLateralFriction = 0.f;
	MaxStepHeight = 55.f;
	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.f, 720.f, 0.f);
	MaxSimulationTimeStep = 1.f / 60.f;
}

void USpiderMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (OnPostMove) OnPostMove(DeltaTime);
}

// ------------------------------------------------------------------ helpers
FVector USpiderMovementComponent::PosM() const { return UpdatedComponent->GetComponentLocation() / M; }

float USpiderMovementComponent::HalfM() const
{
	return CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() / M : 0.95f;
}

bool USpiderMovementComponent::RayM(const FVector& From, const FVector& Dir, float Len, FHitResult& Hit) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(SpiderRay), false, CharacterOwner);
	return GetWorld()->LineTraceSingleByChannel(Hit, From * M, (From + Dir * Len) * M, ECC_Visibility, Params);
}

bool USpiderMovementComponent::Fits(const FVector& CentreCm) const
{
	return !OverlapTest(CentreCm, UpdatedComponent->GetComponentQuat(), UpdatedPrimitive->GetCollisionObjectType(),
		GetPawnCapsuleCollisionShape(SHRINK_AllCustom, 2.f), CharacterOwner);
}

bool USpiderMovementComponent::Supported(const FVector& CentreCm) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(PerchFloor), false, CharacterOwner);
	return GetWorld()->SweepSingleByChannel(Hit, CentreCm, CentreCm - FVector(0.f, 0.f, 40.f), UpdatedComponent->GetComponentQuat(),
		UpdatedPrimitive->GetCollisionObjectType(), GetPawnCapsuleCollisionShape(SHRINK_RadiusCustom, 2.f), Q) && Hit.ImpactNormal.Z > 0.6f;
}

bool USpiderMovementComponent::SweepTo(const FVector& CentreCm, FHitResult& Hit)
{
	SafeMoveUpdatedComponent(CentreCm - UpdatedComponent->GetComponentLocation(), UpdatedComponent->GetComponentQuat(), true, Hit);
	return !Hit.bBlockingHit;
}

float USpiderMovementComponent::FloorAtM(float X, float Y, float FromZ) const
{
	FHitResult Hit;
	if (RayM(FVector(X, Y, FromZ), FVector::DownVector, 400.f, Hit)) return Hit.ImpactPoint.Z / M;
	return -1000.f;
}

float USpiderMovementComponent::GetHeightAboveFloorM() const
{
	const FVector P = PosM();
	return FeetM() - FloorAtM(P.X, P.Y, FeetM() + 0.1f);
}

float USpiderMovementComponent::VMaxC() const { return VMAX + CHAIN_CAP * Chain; }

void USpiderMovementComponent::CapSpeed(FVector& V, float Max) const
{
	const float L = V.Size();
	if (L > Max) V *= Max / L;
}

float USpiderMovementComponent::SwingAngle(const FVector& P) const
{
	const FSpiderSwing& S = Swing;
	const float Along = (P.X - S.Pivot.X) * S.Dir.X + (P.Y - S.Pivot.Y) * S.Dir.Y;
	return FMath::Atan2(Along, S.Pivot.Z - P.Z);
}

float USpiderMovementComponent::GetMaxSpeed() const
{
	if (IsSwinging()) return 1e5f;
	if (IsOnWall()) return (Wall.bFast ? 16.f : 2.6f) * M;
	if (IsZipping()) return 50.f * M;
	return Super::GetMaxSpeed();
}

FVector USpiderMovementComponent::TravelDir() const
{
	const FVector Hv = (Velocity / M).GetSafeNormal2D();
	if (!Hv.IsNearlyZero() && Velocity.Size2D() / M > 4.f) return Hv;
	if (MoveInput.SizeSquared() > 0.05f) return MoveInput.GetSafeNormal2D();
	if (!Hv.IsNearlyZero()) return Hv;
	return CameraForward.GetSafeNormal2D();
}

void USpiderMovementComponent::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	bOrientRotationToMovement = !IsSwinging() && !IsOnWall();
	if (IsMovingOnGround()) { bGroundSwing = false; bJumpRelHold = false; Zip.bPointLaunch = false; }
}

// ------------------------------------------------------------------ per-frame web logic (ground / air)
void USpiderMovementComponent::TickSpider(float DeltaTime)
{
	SwingCooldown -= DeltaTime;
	WallCooldown -= DeltaTime;
	ZipCooldown -= DeltaTime;

	UpdateZipTargets(DeltaTime);

	// stuck watchdog: in a web / wall mode, asking to move, and less than 0.3 m of movement in 0.75 s -> get him out
	{
		const FVector P = PosM();
		const bool bCustom = IsSwinging() || IsOnWall() || IsZipping();   // zips too: a pinned zip is the worst stuck case
		const bool bWants = IsSwinging() || IsZipping() || bSwingHeld || MoveInput.SizeSquared() > 0.05f;
		if (!bCustom || !bWants || FVector::Dist(P, StuckRef) > 0.3f) { StuckRef = P; StuckT = 0.f; }
		else if ((StuckT += DeltaTime) > 0.75f)
		{
			UE_LOG(LogTemp, Display, TEXT("SB_UNSTICK mode=%s pos=(%.1f,%.1f,%.1f)"),
				IsSwinging() ? TEXT("swing") : IsOnWall() ? TEXT("wall") : TEXT("zip"), P.X, P.Y, P.Z);
			StuckRef = P; StuckT = 0.f;
			if (IsSwinging()) ReleaseSwing(false);
			else if (IsOnWall()) { Velocity = (Wall.Normal * 6.f + FVector(0.f, 0.f, 4.f)) * M; WallCooldown = 1.f; SetMovementMode(MOVE_Falling); }
			else { Velocity = FVector(0.f, 0.f, 2.f) * M; SetMovementMode(MOVE_Falling); }
		}
	}

	if (bPerched)
	{   // perched after a zip: Space = point launch; walking off ends the perch
		PerchT += DeltaTime;
		if (!IsMovingOnGround() || Velocity.Size2D() / M > 1.5f) bPerched = false;
		else if (bJumpPressed) { bJumpPressed = false; PointLaunch(); return; }
	}

	if (IsSwinging()) { SinceSwing = 0.f; bSwingPressed = false; return; }
	if (IsZipping()) { bZipPressed = false; return; }
	if (IsOnWall())
	{
		if (bSwingPressed)
		{
			bSwingPressed = false;
			Velocity = (Wall.Normal * 9.f + FVector(0.f, 0.f, 8.f)) * M;
			WallCooldown = 0.5f;
			SwingCooldown = 0.1f;
			bGroundSwing = true;
			SetMovementMode(MOVE_Falling);
			return;
		}
		return;
	}

	SinceSwing += DeltaTime;
	SinceRelease += DeltaTime;
	WallLaunchT += DeltaTime;
	if (SinceSwing > CHAIN_BUF) Chain = 0;
	bJumpPressed = false;

	if (!IsFalling()) { AirT = 0.f; bDive = bGliding = false; }
	if (IsFalling()) return;   // the air (gravity, air control, wall cling, web attach) runs in PhysFalling (traversal.js stepAir)

	// running into a wall with the stick pushing at it: wall run (the air case is in StepAir)
	if (WallCooldown <= 0.f && !bPerched && IsMovingOnGround())
	{
		FHitResult WallHit;
		// probe where the stick pushes (standing still against a wall there is no travel to probe along)
		FVector ProbeDir = MoveInput.SizeSquared() > 0.16f ? MoveInput.GetSafeNormal2D() : TravelDir();
		if (ProbeDir.IsNearlyZero()) ProbeDir = CharacterOwner ? CharacterOwner->GetActorForwardVector().GetSafeNormal2D() : FVector::ForwardVector;
		const float ProbeDist = Velocity.Size2D() < 1.f * M ? 1.6f : 1.1f;
		const bool bRay = RayM(PosM(), ProbeDir, ProbeDist, WallHit);
		if (bRay && FMath::Abs(WallHit.ImpactNormal.Z) < 0.35f)
		{
			const FVector Into = -WallHit.ImpactNormal.GetSafeNormal2D();
			const float HeadingDot = ProbeDir | Into;
			// only when the stick pushes toward the wall: flying past or into one on a web never glues him to it
			const bool bPush = MoveInput.SizeSquared() > 0.16f && (MoveInput.GetSafeNormal2D() | Into) > 0.5f;
			if (HeadingDot > 0.4f && bPush)
			{
				TryStartWall(WallHit, bSwingHeld);
				return;
			}
		}
	}

	if (IsMovingOnGround() && bSwingPressed && SwingCooldown <= 0.f)
	{
		// swing pressed on the ground: if there is anything to swing from (probed from 3 m up), hop up and swing
		const FVector P = PosM();
		FVector A; bool bLow;
		if (FindAnchor(P + FVector(0.f, 0.f, 3.f), TravelDir(), nullptr, FMath::Max(Velocity.Size() / M, 10.f), FeetM(), A, bLow) && A.Z / M > P.Z + 6.f)
		{
			Velocity.Z = FMath::Lerp(JUMP, JUMP_MAX, 0.35f) * M;
			SetMovementMode(MOVE_Falling);
			bGroundSwing = true; SwingCooldown = 0.1f; AirT = 0.f;
		}
	}
	bSwingPressed = false;
}

// ------------------------------------------------------------------ wall climbing & running
bool USpiderMovementComponent::TryStartWall(const FHitResult& WallHit, bool bRun)
{
	if (WallCooldown > 0.f || IsSwinging() || IsZipping()) return false;
	Wall = FSpiderWall();
	Wall.Normal = WallHit.ImpactNormal.GetSafeNormal2D();
	if (Wall.Normal.IsNearlyZero()) Wall.Normal = -UpdatedComponent->GetForwardVector().GetSafeNormal2D();
	Wall.Point = WallHit.ImpactPoint / M;
	Wall.bFast = bRun;
	Wall.RunV = bRun ? 14.f : 2.6f;
	Wall.Up = FVector::UpVector;
	Wall.bVaulting = false;
	{   // PS5-style: a fast contact from the air is a short wall run that keeps the momentum, then launches him off
		const FVector RightW = FVector::CrossProduct(FVector::UpVector, Wall.Normal).GetSafeNormal();
		const FVector V = Velocity / M;
		Wall.bAuto = true;   // every contact: run along / up it, then launch off (no cling, no crawl)
		Wall.Carry = FMath::Clamp(V | RightW, -22.f, 22.f);
		Wall.T = 0.f;
		Wall.RunV = FMath::Clamp(V.Z, 6.f, 9.f);
	}
	if (IsMovingOnGround() || bPushingIntoWall)
	{   // a deliberate run at the wall (the stick pushes into it): straight into the run up it, no 0.9 s side run first
		Wall.bAuto = false;
		Wall.bFast = true;
		Wall.RunV = FMath::Max(9.f, Velocity.Z / M);
	}

	const float CapR = CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius() / M : 0.4f;
	FVector WallPos = WallHit.ImpactPoint + Wall.Normal * (CapR * M + 2.f);
	WallPos.Z = UpdatedComponent->GetComponentLocation().Z;
	FHitResult StartHit;
	SweepTo(WallPos, StartHit);   // with collision: never into a ledge / sill on the way
	UE_LOG(LogTemp, Display, TEXT("SB_WALL start pos=(%.1f,%.1f,%.1f) n=(%.2f,%.2f) run=%d"), PosM().X, PosM().Y, PosM().Z, Wall.Normal.X, Wall.Normal.Y, bRun ? 1 : 0);

	FRotator FaceRot = (-Wall.Normal).Rotation();
	FaceRot.Pitch = 0.f;
	FaceRot.Roll = 0.f;
	UpdatedComponent->SetWorldRotation(FaceRot);

	Velocity = FVector(0.f, 0.f, Wall.RunV * M);
	SetMovementMode(MOVE_Custom, (uint8)ESpiderMoveMode::Wall);
	return true;
}

// a capsule can get from here to there: straight up, then across (an overlap test alone passes a spot fully inside a
// building's closed mesh, e.g. the top of a shopfront box behind the facade)
bool USpiderMovementComponent::ClearPath(const FVector& ToCm) const
{
	const FVector P = UpdatedComponent->GetComponentLocation();
	const FVector Mid(P.X, P.Y, FMath::Max(P.Z, ToCm.Z));
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ClearPath), false, CharacterOwner);
	const FCollisionShape Cap = GetPawnCapsuleCollisionShape(SHRINK_AllCustom, 2.f);
	const ECollisionChannel Ch = UpdatedPrimitive->GetCollisionObjectType();
	const FQuat Qt = UpdatedComponent->GetComponentQuat();
	return !GetWorld()->SweepSingleByChannel(H, P, Mid, Qt, Ch, Cap, Q) && !GetWorld()->SweepSingleByChannel(H, Mid, ToCm, Qt, Ch, Cap, Q);
}

// an overhang over the climb (shop awning, balcony, cornice): find the nearest way out past its edge and up, and come
// back onto the wall above it. False when there is none within 2.2 m out / 2.5 m up (the caller leans out instead).
bool USpiderMovementComponent::ClimbRoundOverhang()
{
	const FVector N = Wall.Normal, P = UpdatedComponent->GetComponentLocation();
	const FQuat Qt = UpdatedComponent->GetComponentQuat();
	const ECollisionChannel Ch = UpdatedPrimitive->GetCollisionObjectType();
	const FCollisionShape Cap = GetPawnCapsuleCollisionShape(SHRINK_RadiusCustom, 2.f);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ClimbRound), false, CharacterOwner);
	UWorld* W = GetWorld();
	FHitResult H;
	for (float D = 0.4f; D <= 2.21f; D += 0.3f)
	{
		const FVector Out = P + N * D * M;
		if (W->SweepSingleByChannel(H, P, Out, Qt, Ch, Cap, Q)) return false;          // something in the way going out
		for (float Up = 0.5f; Up <= 2.51f; Up += 0.5f)
		{
			const FVector Top = Out + FVector(0.f, 0.f, Up * M);
			if (W->SweepSingleByChannel(H, Out, Top, Qt, Ch, Cap, Q)) break;               // still under it: further out
			FHitResult Back;
			const FVector WallSide = Top - N * D * M;
			const bool bHit = W->SweepSingleByChannel(Back, Top, WallSide, Qt, Ch, Cap, Q);
			if (bHit && Back.Distance < (D - 0.25f) * M) continue;                          // not above it yet: higher
			UpdatedComponent->SetWorldLocation(bHit ? Back.Location : WallSide);
			UE_LOG(LogTemp, Display, TEXT("SB_WALL round overhang out=%.1f up=%.1f z=%.1f"), D, Up, PosM().Z);
			return true;
		}
	}
	return false;
}

void USpiderMovementComponent::LeaveWall()
{
	if (IsOnWall())
	{
		Velocity = Wall.Normal * 250.f;
		WallCooldown = 0.4f;
		SetMovementMode(MOVE_Falling);
	}
}

bool USpiderMovementComponent::StepWall(float H)
{
	const FVector N = Wall.Normal;
	const FVector Right = FVector::CrossProduct(FVector::UpVector, N).GetSafeNormal();

	// Jump off the wall
	if (bJumpPressed)
	{
		bJumpPressed = false;
		Velocity = (N * 8.5f + FVector(0.f, 0.f, 10.f)) * M;
		WallCooldown = 0.4f;
		WallLaunchT = 0.f; bLaunchRight = (MoveInput | Right) >= 0.f;   // the jump-off-the-wall clip (same as the run launch)
		SetMovementMode(MOVE_Falling);
		return false;
	}

	Wall.T += H;
	Wall.OverhangCd -= H;
	if (Wall.bAuto)
	{   // the wall run: along the wall with the speed he hit it at, a rising step that fades, then the launch
		// (after ~0.9 s, or at once on a swing tap / when the wall ends)
		const float K = FMath::Clamp(Wall.T / 0.9f, 0.f, 1.f);
		const bool bLaunch = K >= 1.f || bSwingPressed || bJumpPressed;
		FHitResult Face;
		if (bLaunch && !bSwingPressed && !bJumpPressed && (MoveInput.GetSafeNormal2D() | -N) > 0.35f && RayM(PosM(), -N, 1.6f, Face))
		{   // still pushing into the wall when the run ends: keep climbing it (the climb / run-up below) instead of the launch
			Wall.bAuto = false;
			Wall.RunV = FMath::Max(Wall.RunV, 9.f);   // keep running up it (it used to drop to a 2 m/s crawl here)
			UE_LOG(LogTemp, Display, TEXT("SB_WALL climb on after %.2fs z=%.1f"), Wall.T, PosM().Z);
			return true;
		}
		if (bLaunch)
		{
			bSwingPressed = bJumpPressed = false;
			const float Along = Wall.Carry * 0.85f;
			Velocity = (N * 7.5f + FVector(0.f, 0.f, 9.5f) + Right * Along) * M;
			bLaunchRight = Along >= 0.f; WallLaunchT = 0.f;
			WallCooldown = 0.6f; SinceRelease = 0.f;   // the next web comes as off a release (chaining)
			UE_LOG(LogTemp, Display, TEXT("SB_WALL launch after %.2fs along=%.1f"), Wall.T, Along);
			SetMovementMode(MOVE_Falling);
			return false;
		}
		const float Up = FMath::Lerp(Wall.RunV, 2.f, K);
		// parallel to the face (a step into it would make the sweep stop dead); a ledge / sill in the way, or the wall
		// ending beside him, ends the run with the launch on the next step
		FHitResult Run;
		const FVector Step = (Right * Wall.Carry + FVector(0.f, 0.f, Up)) * M * H;
		const bool bFree = SweepTo(UpdatedComponent->GetComponentLocation() + Step, Run);
		if (!bFree)   // a sill / pilaster lip: slide over it instead of ending the run on the spot
			SlideAlongSurface(Step, 1.f - Run.Time, Run.Normal, Run, true);
		Velocity = (Right * Wall.Carry + FVector(0.f, 0.f, Up)) * M;
		FHitResult Still;
		if (!RayM(PosM(), -N, 1.6f, Still)) Wall.T = 1.f;
		return true;
	}

	// Movement input along wall
	const float Vx = MoveInput | Right;
	float Vy = MoveInput | CameraForward.GetSafeNormal2D();
	Vy = FMath::Max(Vy, MoveInput | -N);   // the stick into the wall is "up" too, whatever way the camera looks along it
	if (MoveInput.SizeSquared() < 0.05f && bSwingHeld) Vy = 1.f; // Sprint without direction: run straight up

	// stick up the wall = run up it (12 m/s, 16 with the swing button held); down / sideways only or a light push = the
	// hand-over-hand climb (2.6 m/s). Running up used to need the swing button, so a plain run at a building crawled.
	const bool bUpRun = Vy > 0.5f;
	const bool bFast = bSwingHeld || bUpRun;
	Wall.bFast = bFast;
	const float SpeedM = bSwingHeld ? 16.f : bUpRun ? 12.f : 2.6f;

	Wall.RunV = Damp(Wall.RunV, Vy * SpeedM, 6.f, H);
	const FVector TargetV = Right * (Vx * SpeedM) + FVector::UpVector * Wall.RunV;

	// Check wall top / roof ledge ahead:
	if (Wall.RunV > 0.5f)
	{
		FVector ProbeOrigin = PosM() - N * 0.45f;
		ProbeOrigin.Z = FeetM() + 2.2f;
		FHitResult RoofHit;
		if (RayM(ProbeOrigin, FVector::DownVector, 2.6f, RoofHit))
		{
			if (RoofHit.ImpactNormal.Z > 0.6f && (RoofHit.ImpactPoint.Z / M - FeetM()) < 1.35f)
			{
				// Vault onto the roof
				FVector VaultPos = RoofHit.ImpactPoint + FVector(0.f, 0.f, (HalfM() + 0.05f) * M);
				if (!Fits(VaultPos)) VaultPos -= N * 0.45f * M;   // a parapet / sill: step further in
				if (!Fits(VaultPos) || !ClearPath(VaultPos)) goto NoVault;
				UE_LOG(LogTemp, Display, TEXT("SB_WALL vault z=%.1f"), RoofHit.ImpactPoint.Z / M);
				UpdatedComponent->SetWorldLocation(VaultPos);
				Velocity = (-N * 6.f) * M;
				WallCooldown = 0.5f;
				SetMovementMode(MOVE_Walking);
				return false;
			}
		}
	}

NoVault:
	// Stay glued to wall:
	FHitResult StickHit;
	const FVector WallProbe = PosM() + FVector(0.f, 0.f, 0.2f);
	if (RayM(WallProbe, -N, 1.8f, StickHit) && FMath::Abs(StickHit.ImpactNormal.Z) < 0.45f)
	{
		Wall.Normal = StickHit.ImpactNormal.GetSafeNormal2D();
		const float CapR = CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius() / M : 0.4f;
		FVector Corrected = StickHit.ImpactPoint + Wall.Normal * (CapR * M + 2.f);
		Corrected.Z = UpdatedComponent->GetComponentLocation().Z + TargetV.Z * M * H;
		FHitResult MoveHit;
		const FVector From = UpdatedComponent->GetComponentLocation();
		const bool bMoved = SweepTo(Corrected, MoveHit);
		if (!bMoved && MoveHit.ImpactNormal.Z >= -0.3f)   // a sign board / pilaster face standing proud of the wall: slide up it
			SlideAlongSurface(Corrected - From, 1.f - MoveHit.Time, MoveHit.Normal, MoveHit, true);
		if (!bMoved && MoveHit.ImpactNormal.Z < -0.3f && TargetV.Z > 0.f)
		{   // a cornice / balcony / awning above: climb out round its edge and back onto the wall above it
			// ~35 capsule sweeps: not every frame while it keeps failing under the same awning (a hitch, and no progress)
			if (Wall.OverhangCd <= 0.f) { if (ClimbRoundOverhang()) return true; Wall.OverhangCd = 0.25f; }
			FHitResult OutHit;
			SweepTo(UpdatedComponent->GetComponentLocation() + Wall.Normal * 0.35f * M, OutHit);
			UE_LOG(LogTemp, Display, TEXT("SB_WALL overhang z=%.1f"), PosM().Z);
		}
		Velocity = TargetV * M;

		FRotator WallFace = (-Wall.Normal).Rotation();
		WallFace.Pitch = 0.f;
		WallFace.Roll = 0.f;
		UpdatedComponent->SetWorldRotation(WallFace);
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("SB_WALL lost the wall z=%.1f hit=%d d=%.2f nz=%.2f"), PosM().Z, StickHit.bBlockingHit ? 1 : 0, StickHit.Distance / M, StickHit.ImpactNormal.Z);
		Velocity = (N * 2.5f + FVector(0.f, 0.f, TargetV.Z * 0.5f)) * M;
		WallCooldown = 0.35f;
		SetMovementMode(MOVE_Falling);
		return false;
	}

	// Check if reached ground:
	const float Gf = FloorAtM(PosM().X, PosM().Y, FeetM() + 0.3f);
	if (FeetM() <= Gf + 0.05f && TargetV.Z <= 0.f)
	{
		SetMovementMode(MOVE_Walking);
		WallCooldown = 0.5f;
		return false;
	}

	return true;
}

// ------------------------------------------------------------------ web zip (zippoints.js + traversal.js zip / perch)
namespace
{
	constexpr float ZIP_RANGE = 58.f;                        // m (zippoints.js RANGE)
	// ramp 0.07 -> 0.1 s: 0 to ~50 m/s in 4 frames was a jerk the camera could not follow
	constexpr float ZIP_BRAKE = 200.f, ZIP_VEND = 5.f, ZIP_RAMP = 0.1f, ZIP_SPEED = 0.83f;
	constexpr float POINT_FWD = 18.f, POINT_UP = 22.5f;     // pointLaunch (user r13)
}

// perch point under / near a traced hit: on a facade -> the roof edge straight above it (inset 0.3 m, real drop
// outward, nothing overhead); on a roof -> the nearest edge toward the camera, else the roof spot itself
bool USpiderMovementComponent::PerchPointFromHit(const FHitResult& Hit, FSpiderZipPoint& Out) const
{
	const FVector H = Hit.ImpactPoint / M;
	const FVector N = Hit.ImpactNormal;
	FHitResult R;
	if (FMath::Abs(N.Z) < 0.35f)
	{
		const FVector N2 = N.GetSafeNormal2D();
		if (N2.IsNearlyZero()) return false;
		const FVector In = H - N2 * 0.15f;   // on the parapet / edge itself (0.3 m put him past thin parapets)
		if (!RayM(In + FVector(0.f, 0.f, 45.f), FVector::DownVector, 45.5f, R) || R.ImpactNormal.Z < 0.7f) return false;
		const float Top = R.ImpactPoint.Z / M;
		if (Top < H.Z - 0.5f || Top < GroundZ + 3.f) return false;   // zippoints.js: no points on anything under 3 m
		const FVector E(In.X, In.Y, Top);
		// somewhere to stand: the spot itself and 0.5 m further in (a roof, or a parapet with its deck behind) — not
		// the top of a billboard / thin slab with a drop behind it
		if (FMath::Abs(FloorAtM(E.X, E.Y, Top + 0.3f) - Top) > 0.25f) return false;
		{
			const FVector B = E - N2 * 0.5f;
			const float Fb = FloorAtM(B.X, B.Y, Top + 0.3f);
			if (Fb < Top - 1.6f || Fb > Top + 0.3f) return false;
		}
		// real drop outward (not flush against a neighbour) and uncovered
		const FVector O = H + N2 * 1.6f;
		if (FloorAtM(O.X, O.Y, Top + 0.3f) > Top - 1.8f) return false;
		if (RayM(E + FVector(0.f, 0.f, 0.3f), FVector::UpVector, 3.f, R)) return false;
		Out.PosCm = E * M; Out.Normal = N2;
		return true;
	}
	if (N.Z > 0.7f && H.Z > GroundZ + 3.f)   // a roof (never the street): its nearest edge toward the camera
	{
		FVector Toward = (AimOriginCm / M - H).GetSafeNormal2D();
		if (Toward.IsNearlyZero()) Toward = -AimDir.GetSafeNormal2D();
		for (float S = 1.f; S <= 12.f; S += 1.f)
		{
			const FVector Q = H + Toward * S;
			if (FloorAtM(Q.X, Q.Y, H.Z + 0.5f) < H.Z - 1.8f)
			{
				const FVector E = H + Toward * FMath::Max(S - 1.f + 0.7f, 0.3f);
				if (FMath::Abs(FloorAtM(E.X, E.Y, H.Z + 0.5f) - H.Z) > 0.3f) break;
				Out.PosCm = FVector(E.X, E.Y, H.Z) * M; Out.Normal = Toward;
				return true;
			}
		}
		return false;   // no edge in reach: not a perch (the browser only perches on edges, corners and rooftop tops)
	}
	return false;
}

// where his whole body fits standing on the perch: from just inside the edge to just over it (the capsule rests on the
// rim), the first spot clear of the wall / glass behind a sill or ledge; none = not a perch
bool USpiderMovementComponent::FindStand(FSpiderZipPoint& P) const
{
	const FVector Base = P.PosCm / M;
	const FVector N2 = P.Normal.GetSafeNormal2D();
	static const float Offs[] = { -0.2f, -0.1f, 0.f, 0.1f };
	for (float D : Offs)
	{
		FVector C = N2.IsNearlyZero() ? Base : Base + N2 * D;
		C.Z = Base.Z + HalfM() + 0.03f;
		if (Fits(C * M) && Supported(C * M)) { P.StandCm = C * M; return true; }
		if (N2.IsNearlyZero()) break;
	}
	return false;
}

// zippoints.js createZipTargeting: candidates from a fan of view rays (screen-centre + distance weighted,
// occlusion-checked), the highlighted one with hysteresis so it doesn't flicker between neighbours
// the fan is scanned one pitch row per 20 ms (a full sweep every ~0.1 s, as before) instead of all 35 rays and their
// perch / stand / occlusion checks in one frame, which was a hitch every 0.1 s mid-swing; bFull = the whole fan now
void USpiderMovementComponent::UpdateZipTargets(float DeltaTime, bool bFull)
{
	static const float Yaw[] = { -26.f, -17.f, -8.5f, 0.f, 8.5f, 17.f, 26.f };
	static const float Pit[] = { -12.f, -4.f, 4.f, 12.f, 20.f };
	constexpr int32 Rows = UE_ARRAY_COUNT(Pit);
	if (!bFull)
	{
		ZipScanT -= DeltaTime;
		if (ZipScanT > 0.f) return;
		ZipScanT = 0.02f;
	}
	if (IsZipping() || AimDir.IsNearlyZero()) { ZipCandidates.Reset(); ZipPending.Reset(); ZipRow = 0; ZipBest = -1; return; }
	if (bFull) { ZipPending.Reset(); ZipRow = 0; }
	if (ZipRow == 0)
	{   // street level here: the floor under the player, unless he is up on something (then keep the last street)
		const float F = FloorAtM(PosM().X, PosM().Y, PosM().Z);
		if (F < GroundZ + 2.f || GroundZ < -999.f) GroundZ = F;
	}
	const FVector Eye = AimOriginCm / M, Body = PosM();
	const FVector Fwd = AimDir.GetSafeNormal();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd).GetSafeNormal();
	const FVector Up = FVector::CrossProduct(Fwd, Right).GetSafeNormal();
	const int32 RowEnd = bFull ? Rows : ZipRow + 1;
	for (; ZipRow < RowEnd; ++ZipRow)
		for (float Yw : Yaw)
		{
			const float Py = Pit[ZipRow];
			const FVector D = (Fwd + Right * FMath::Tan(FMath::DegreesToRadians(Yw)) + Up * FMath::Tan(FMath::DegreesToRadians(Py))).GetSafeNormal();
			FHitResult Hit;
			if (!RayM(Eye, D, ZIP_RANGE + 15.f, Hit)) continue;
			FSpiderZipPoint Pt;
			if (!PerchPointFromHit(Hit, Pt) || !FindStand(Pt)) continue;
			const FVector Pm = Pt.PosCm / M;
			Pt.DistM = FVector::Dist(Body, Pm);
			if (Pt.DistM > ZIP_RANGE || Pt.DistM < 6.f) continue;
			// visible from the camera (a few cm above the ledge)
			const FVector Look = Pm + FVector(0.f, 0.f, 0.3f) - Eye;
			FHitResult Occ;
			if (RayM(Eye, Look.GetSafeNormal(), Look.Size() - 1.2f, Occ)) continue;
			const float Ang = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Look.GetSafeNormal() | Fwd, -1.f, 1.f)));
			Pt.Score = Ang + Pt.DistM / ZIP_RANGE * 6.f;
			bool bDup = false;
			for (FSpiderZipPoint& C : ZipPending)
				if (FVector::DistSquared(C.PosCm, Pt.PosCm) < FMath::Square(2.5f * M)) { if (Pt.Score < C.Score) C = Pt; bDup = true; break; }
			if (!bDup && ZipPending.Num() < 16) ZipPending.Add(Pt);
		}
	if (ZipRow < Rows) return;   // sweep not finished: keep showing the last full result
	ZipRow = 0;
	FSpiderZipPoint Prev; const bool bHadPrev = GetZipTarget() != nullptr;
	if (bHadPrev) Prev = *GetZipTarget();
	ZipCandidates = MoveTemp(ZipPending);
	ZipPending.Reset();
	ZipBest = -1;
	float Best = 1e9f;
	for (int32 I = 0; I < ZipCandidates.Num(); ++I) if (ZipCandidates[I].Score < Best) { Best = ZipCandidates[I].Score; ZipBest = I; }
	if (bHadPrev && ZipBest >= 0)
		for (int32 I = 0; I < ZipCandidates.Num(); ++I)
			if (FVector::DistSquared(ZipCandidates[I].PosCm, Prev.PosCm) < FMath::Square(1.5f * M) && ZipCandidates[I].Score < Best * 1.25f + 1.f) { ZipBest = I; break; }
}

bool USpiderMovementComponent::TryStartZip()
{
	if (ZipCooldown > 0.f) return false;

	if (IsOnWall())
	{
		// Wall-zip: burst straight up the facade
		const FVector N = Wall.Normal;
		FVector HighPoint = PosM() - N * 0.2f;
		HighPoint.Z += 35.f;
		for (float Dz = 35.f; Dz >= 6.f; Dz -= 3.f)
		{
			FHitResult Hit;
			if (RayM(PosM() + FVector(0.f, 0.f, Dz), -N, 2.5f, Hit) && FMath::Abs(Hit.ImpactNormal.Z) < 0.45f)
			{
				HighPoint = Hit.ImpactPoint / M;
				break;
			}
		}
		Zip = FSpiderZip();
		Zip.StartCm = UpdatedComponent->GetComponentLocation();
		const float CapR = CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius() : 36.f;
		Zip.TargetCm = HighPoint * M + Wall.Normal * (CapR + 2.f);   // the capsule centre, off the wall (not in it)
		Zip.Normal = Wall.Normal;
		Zip.Dur = 0.85f;
		Zip.bWallZip = true;
		Zip.Phase = ESpiderZipPhase::Flight;
		ZipCooldown = 1.2f;
		SetMovementMode(MOVE_Custom, (uint8)ESpiderMoveMode::Zip);
		return true;
	}

	UpdateZipTargets(0.f, true);   // fresh targets for the press (the whole fan, now)
	if (const FSpiderZipPoint* T = GetZipTarget()) { StartPointZip(*T); return true; }
	if (IsFalling() || IsSwinging()) { WebDash(); return true; }   // nothing targeted: forward air dash
	return false;
}

// traversal.js startZip: both webs fire at once (one per hand, a hand-span apart), then he rockets off
void USpiderMovementComponent::StartPointZip(const FSpiderZipPoint& T)
{
	if (IsSwinging()) ReleaseSwing(false);
	Zip = FSpiderZip();
	Zip.TargetCm = T.PosCm; Zip.Normal = T.Normal;
	const FVector End = T.StandCm / M;   // validated: his whole body fits there
	Zip.P2 = End;
	const FVector Los = (T.PosCm / M - PosM()).GetSafeNormal();
	FVector Off = FVector::CrossProduct(Los, FVector::UpVector);
	if (Off.SizeSquared() < 1e-4f) Off = FVector::RightVector;
	Off = Off.GetSafeNormal() * 0.09f;
	const FVector A = T.PosCm / M + T.Normal * 0.05f;
	Zip.AnchorRCm = (A - Off) * M; Zip.AnchorLCm = (A + Off) * M;
	Zip.StartCm = UpdatedComponent->GetComponentLocation();
	Zip.bFromGround = IsMovingOnGround();
	Zip.FireDur = FMath::Clamp(FVector::Dist(PosM(), End) / 900.f, 0.03f, 0.05f) + 0.015f;
	Zip.bWebs = true;
	Zip.Phase = ESpiderZipPhase::Fire;
	if (Zip.bFromGround) Velocity *= 0.35f;
	bSwingPressed = bJumpPressed = false;   // stale presses must not cancel / launch the new zip
	UE_LOG(LogTemp, Display, TEXT("SB_ZIP start pos=(%.1f,%.1f,%.1f) target=(%.1f,%.1f,%.1f) n=(%.2f,%.2f,%.2f) dist=%.1f ground=%d"),
		PosM().X, PosM().Y, PosM().Z, T.PosCm.X / M, T.PosCm.Y / M, T.PosCm.Z / M, T.Normal.X, T.Normal.Y, T.Normal.Z, T.DistM, Zip.bFromGround ? 1 : 0);
	bPerched = false;
	ZipCooldown = 0.3f;
	SetMovementMode(MOVE_Custom, (uint8)ESpiderMoveMode::Zip);
}

FVector USpiderMovementComponent::ZipBez(float E) const
{
	const float A = 1.f - E;
	return Zip.P0 * (A * A) + Zip.P1 * (2.f * A * E) + Zip.P2 * (E * E);
}

bool USpiderMovementComponent::ZipClear() const
{
	// the same capsule and channel the flight itself sweeps with (it was a 32 cm sphere on ECC_Pawn: the arc "cleared" a
	// sill / cornice the real 1.9 m capsule then hit mid-flight, which stopped the zip dead in the air)
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZipClear), false, CharacterOwner);
	const FCollisionShape Cap = GetPawnCapsuleCollisionShape(SHRINK_AllCustom, 4.f);
	const ECollisionChannel Ch = UpdatedPrimitive->GetCollisionObjectType();
	const FQuat Qt = UpdatedComponent->GetComponentQuat();
	FVector A = Zip.P0;
	for (int32 K = 1; K <= 16; ++K)
	{
		const FVector B = ZipBez(K / 16.f);
		const FVector D = B - A;
		const float L = D.Size();
		FHitResult Hit;
		if (L > 1e-3f && GetWorld()->SweepSingleByChannel(Hit, A * M, (A + D / L * (L + 0.4f)) * M, Qt, Ch, Cap, Q) && !Hit.bStartPenetrating
			&& FVector::Dist(Hit.ImpactPoint / M, Zip.P2) > 1.6f                                       // the perch ledge itself
			&& !(Hit.ImpactNormal.Z > 0.6f && FVector::Dist(Hit.ImpactPoint / M, Zip.P0) < 2.f))       // the roof he leaves (lifted in flight)
			return false;
		A = B;
	}
	return true;
}

// traversal.js zipCurve: the arc leaves along the current momentum and arrives nearly level into the perch, raised and
// pushed out over the street until it clears the facades; speed profile = burst ramp -> cruise -> constant braking
void USpiderMovementComponent::ZipCurve()
{
	FSpiderZip& Z = Zip;
	const FVector Vel = Velocity / M;
	const float Dist = FVector::Dist(Z.P0, Z.P2);
	Z.P1 = FMath::Lerp(Z.P0, Z.P2, 0.62f);
	Z.P1.Z = Z.P2.Z + 0.4f + (Z.P0.Z > Z.P2.Z ? 0.f : Dist * 0.03f);
	const FVector Hn = Z.Normal.GetSafeNormal2D();
	if (FMath::Abs(Z.Normal.Z) < 0.5f && !Hn.IsNearlyZero()) Z.P1 += Hn * FMath::Min(3.f, Dist * 0.08f);
	const float Sp = Vel.Size();
	if (Sp > 4.f)
	{
		const FVector Vd = Vel / Sp, ToT = (Z.P2 - Z.P0).GetSafeNormal();
		if ((Vd | ToT) > -0.2f) Z.P1 = FMath::Lerp(Z.P1, Z.P0 + Vd * (Dist * 0.5f), FMath::Clamp(Sp / 30.f, 0.f, 0.55f));
	}
	for (int32 It = 0; It < 8 && !ZipClear(); ++It)
	{
		Z.P1.Z += 2.5f + Dist * 0.05f;
		FVector Out = Hn;
		if (Out.IsNearlyZero()) { Out = Z.P0 - Z.P2; Out.Z = 0.f; }
		if (!Out.IsNearlyZero()) Z.P1 += Out.GetSafeNormal() * 1.5f;
	}
	Z.Lut[0] = 0.f;
	FVector Q = Z.P0;
	for (int32 K = 1; K <= 32; ++K) { const FVector B = ZipBez(K / 32.f); Z.Lut[K] = Z.Lut[K - 1] + FVector::Dist(B, Q); Q = B; }
	const float L = Z.Lut[32]; Z.Len = L;
	const float V0 = FMath::Clamp(Vel | (Z.P1 - Z.P0).GetSafeNormal(), 0.f, 20.f);
	float VP = FMath::Clamp(22.f + L * 2.4f, 40.f, 72.f) * ZIP_SPEED;
	for (int32 It = 0; It < 12; ++It)
	{
		const float DR = (V0 + VP) / 2.f * ZIP_RAMP, DB = (VP * VP - ZIP_VEND * ZIP_VEND) / (2.f * ZIP_BRAKE);
		if (DR + DB <= L * 0.92f || VP <= 12.f) break;
		VP *= 0.88f;
	}
	const float DR = (V0 + VP) / 2.f * ZIP_RAMP;
	const float DC = FMath::Max(0.f, L - DR - FMath::Max(0.f, (VP * VP - ZIP_VEND * ZIP_VEND) / (2.f * ZIP_BRAKE)));
	Z.V0 = V0; Z.VP = VP; Z.DR = DR; Z.DC = DC; Z.DB = L - DR - DC;
	Z.TC = ZIP_RAMP + DC / VP;
	const float VE = FMath::Sqrt(FMath::Max(0.f, VP * VP - 2.f * ZIP_BRAKE * Z.DB));
	Z.AB = Z.DB > 1e-3f ? (VP * VP - VE * VE) / (2.f * Z.DB) : ZIP_BRAKE;
	Z.Dur = Z.TC + (VP - VE) / FMath::Max(Z.AB, 1e-3f);
}

float USpiderMovementComponent::ZipDist(float Tau) const
{
	const FSpiderZip& Z = Zip;
	if (Tau <= ZIP_RAMP) return Z.V0 * Tau + (Z.VP - Z.V0) / ZIP_RAMP * Tau * Tau / 2.f;
	if (Tau <= Z.TC) return Z.DR + Z.VP * (Tau - ZIP_RAMP);
	const float Tb = FMath::Min(Tau, Z.Dur) - Z.TC;
	return FMath::Min(Z.Len, Z.DR + Z.DC + Z.VP * Tb - Z.AB * Tb * Tb / 2.f);
}

float USpiderMovementComponent::ZipArcE(float D) const
{
	const float* T = Zip.Lut;
	if (D >= T[32]) return 1.f;
	if (D <= 0.f) return 0.f;
	int32 K = 1;
	while (K < 32 && T[K] < D) ++K;
	return (K - 1 + (D - T[K - 1]) / FMath::Max(1e-6f, T[K] - T[K - 1])) / 32.f;
}

bool USpiderMovementComponent::StepZip(float H)
{
	if (Zip.bWallZip) return StepWallZip(H);
	FSpiderZip& Z = Zip;
	Z.T += H;
	const FRotator Rot = CharacterOwner ? CharacterOwner->GetActorRotation() : FRotator::ZeroRotator;
	// Space in the last ~0.35 s (or during the catch) = don't perch, vault off the anchor
	if (bJumpPressed)
	{
		bJumpPressed = false;
		if (Z.Phase == ESpiderZipPhase::Catch || (Z.Phase == ESpiderZipPhase::Flight && (1.f - Z.U) * Z.Dur < 0.35f)) Z.bLaunch = true;
	}
	// swing during the flight cancels the zip and swings at once, keeping its speed
	if (bSwingPressed && Z.Phase != ESpiderZipPhase::Fire)
	{
		bSwingPressed = false;
		const FVector SavedV = Velocity;
		SetMovementMode(MOVE_Falling);
		SwingCooldown = 0.f; SinceRelease = 0.4f; AirT = 0.2f;
		if (TryStartSwing()) return false;
		// nothing to swing from: the press used to drop him out of the zip into a fall. The zip carries on.
		Velocity = SavedV;
		SetMovementMode(MOVE_Custom, (uint8)ESpiderMoveMode::Zip);
	}
	if (Z.Phase == ESpiderZipPhase::Fire)
	{
		// the webs are shooting (a few frames): ground stays planted, air keeps its momentum; then launch
		FVector V = Velocity / M;
		if (Z.bFromGround) { V *= FMath::Exp(-7.f * H); V.Z = 0.f; }
		else { V *= FMath::Exp(-0.8f * H); V.Z -= 6.f * H; }
		Velocity = V * M;
		FHitResult Hit;
		SafeMoveUpdatedComponent(Velocity * H, Rot, true, Hit);
		if (Hit.bBlockingHit) SlideAlongSurface(Velocity * H, 1.f - Hit.Time, Hit.Normal, Hit, true);
		if (Z.T >= Z.FireDur)
		{
			Z.P0 = PosM();
			ZipCurve();
			Z.Tau = 0.f; Z.U = 0.f;
			Z.Phase = ESpiderZipPhase::Flight;
		}
		return true;
	}
	const FVector Prev = PosM();
	Z.Tau += H;
	Z.U = FMath::Min(1.f, Z.Tau / FMath::Max(Z.Dur, 1e-3f));
	const FVector P = ZipBez(ZipArcE(ZipDist(Z.Tau)));
	if (FVector::Dist(P, Z.P2) > 1.2f)
	{   // with collision: a facade / sill in the way ends the zip on it instead of flying into the building
		FHitResult Hit;
		bool bClear = SweepTo(P * M, Hit);
		if (!bClear && Hit.ImpactNormal.Z > 0.6f)
		{   // brushing the roof / ledge he is leaving (the arc dips toward a lower target): lift over it, don't cancel
			FHitResult Up;
			SweepTo(UpdatedComponent->GetComponentLocation() + FVector(0.f, 0.f, 60.f), Up);
			bClear = SweepTo(P * M + FVector(0.f, 0.f, 40.f), Hit);
		}
		if (!bClear)
		{   // slide along what is in the way and rejoin the arc on the next steps; only a block that lasts ends the zip.
			// It used to end at the first touch with Velocity = the distance actually moved (~0): he hung in mid-air.
			FHitResult Slide = Hit;
			SlideAlongSurface(P * M - UpdatedComponent->GetComponentLocation(), 1.f, Hit.Normal, Slide, true);
			Z.BlockT += H;
			if (Z.BlockT > 0.12f)
			{
				const FVector N = Hit.ImpactNormal;
				FVector Want = (P - Prev) / FMath::Max(H, 1e-4f);   // the zip's own speed, minus the part into the obstacle
				Want -= N * FMath::Min(0.f, Want | N);
				Velocity = Want * M;
				UE_LOG(LogTemp, Display, TEXT("SB_ZIP blocked pos=(%.1f,%.1f,%.1f) n=(%.2f,%.2f,%.2f) u=%.2f v=%.1f"), PosM().X, PosM().Y, PosM().Z,
					N.X, N.Y, N.Z, Z.U, Want.Size());
				SetMovementMode(MOVE_Falling);
				if (FMath::Abs(N.Z) < 0.35f) TryStartWall(Hit, true);
				return false;
			}
		}
		else Z.BlockT = FMath::Max(0.f, Z.BlockT - H);
	}
	else
	{   // the last 1.2 m into the perch: swept too (it was an unswept set, straight through a parapet lip)
		FHitResult Hit;
		if (!SweepTo(P * M, Hit) && Fits(P * M)) UpdatedComponent->SetWorldLocation(P * M);
	}
	const FVector V = (P - Prev) / FMath::Max(H, 1e-4f);
	Velocity = V * M;
	const float Sp = V.Size();
	if (Sp > 0.5f) Z.Pitch = FMath::Asin(FMath::Clamp(V.Z / Sp, -1.f, 1.f));
	if (Z.bWebs && Z.U >= 0.25f) Z.bWebs = false;          // the webs snap off the hands at ~25 % of the flight
	if (Z.Phase == ESpiderZipPhase::Flight && Z.Tau >= Z.TC) Z.Phase = ESpiderZipPhase::Catch;
	if (Z.U >= 1.f) { ArriveZip(); return false; }
	return true;
}

// traversal.js arriveZip: perch on the edge facing out (or vault on with Space)
void USpiderMovementComponent::ArriveZip()
{
	const FVector TravelV = Velocity / M;
	// nothing to stand on at the end (the target moved / was misjudged): don't fake a perch in mid-air, vault on
	if (!Zip.bLaunch && (!Fits(Zip.P2 * M) || !Supported(Zip.P2 * M) || !ClearPath(Zip.P2 * M)))
	{
		UE_LOG(LogTemp, Display, TEXT("SB_ZIP no footing at the end: vault on"));
		Zip.bLaunch = true;
	}
	if (Zip.bLaunch) { AnchorLaunch(TravelV); return; }
	UpdatedComponent->SetWorldLocation(Zip.P2 * M);
	const FVector Hn = Zip.Normal.GetSafeNormal2D();
	const FVector Face = (FMath::Abs(Zip.Normal.Z) < 0.5f && !Hn.IsNearlyZero()) ? Hn : TravelV.GetSafeNormal2D();
	if (!Face.IsNearlyZero()) UpdatedComponent->SetWorldRotation(Face.Rotation());
	Velocity = FVector::ZeroVector;
	UE_LOG(LogTemp, Display, TEXT("SB_ZIP arrive pos=(%.1f,%.1f,%.1f) floor=%.2f len=%.1f dur=%.2f vpeak=%.1f t=%.2f"),
		PosM().X, PosM().Y, PosM().Z, FeetM() - FloorAtM(PosM().X, PosM().Y, FeetM() + 0.5f), Zip.Len, Zip.Dur, Zip.VP, Zip.T);
	PerchNormal = Face.IsNearlyZero() ? FVector::ForwardVector : Face;
	bPerched = true; PerchT = 0.f;
	ZipCooldown = 0.15f; WallCooldown = 0.6f;
	SetMovementMode(MOVE_Walking);
}

// Space at a zip arrival: no perch, jump up + forward off the anchor keeping momentum
void USpiderMovementComponent::AnchorLaunch(const FVector& TravelV)
{
	FVector Hv(TravelV.X, TravelV.Y, 0.f);
	float Hs = Hv.Size();
	if (Hs < 2.f) { Hv = CameraForward.GetSafeNormal2D(); Hs = 0.f; } else Hv /= Hs;
	if (MoveInput.SizeSquared() > 0.09f) Hv = FMath::Lerp(Hv, MoveInput.GetSafeNormal2D(), 0.35f).GetSafeNormal();
	const float Fwd = FMath::Min(VMAX - 6.f, FMath::Max(Hs, 14.f) + 9.f);
	Velocity = (Hv * Fwd + FVector::UpVector * (13.f + FMath::Max(0.f, TravelV.Z) * 0.3f)) * M;
	SwingCooldown = 0.3f; WallCooldown = 0.3f; SinceRelease = 0.f; AirT = 0.f;
	Zip.bPointLaunch = true;
	SetMovementMode(MOVE_Falling);
}

// Space while perched: the big point launch (stick / camera heading, nudged outward, never into a facade)
void USpiderMovementComponent::PointLaunch()
{
	FVector Dir = MoveInput.SizeSquared() > 0.09f ? MoveInput.GetSafeNormal2D() : CameraForward.GetSafeNormal2D();
	const FVector Out = PerchNormal.GetSafeNormal2D();
	if (!Out.IsNearlyZero() && (Out | Dir) > -0.3f) Dir = FMath::Lerp(Dir, Out, 0.2f).GetSafeNormal();
	auto Blocked = [this](const FVector& D)
	{
		FHitResult Hit;
		return RayM(PosM() + FVector(0.f, 0.f, 1.5f), FVector(D.X, D.Y, 0.45f).GetSafeNormal(), 14.f, Hit) && FMath::Abs(Hit.ImpactNormal.Z) < 0.6f;
	};
	if (Blocked(Dir))
	{
		static const float Tries[] = { 0.4f, -0.4f, 0.8f, -0.8f, 1.2f, -1.2f, 1.6f, -1.6f, 2.2f, -2.2f, PI };
		bool bFound = false;
		for (float Da : Tries)
		{
			const FVector D = Dir.RotateAngleAxis(FMath::RadiansToDegrees(Da), FVector::UpVector);
			if (!Blocked(D)) { Dir = D; bFound = true; break; }
		}
		if (!bFound && !Out.IsNearlyZero()) Dir = Out;
	}
	Velocity = (Dir * POINT_FWD + FVector::UpVector * POINT_UP) * M;
	SwingCooldown = 0.35f; WallCooldown = 0.3f; SinceRelease = 0.f; AirT = 0.f;
	bPerched = false;
	Zip.bPointLaunch = true;
	SetMovementMode(MOVE_Falling);
}

// Insomniac web-zip with nothing targeted: a forward air dash on a short web
void USpiderMovementComponent::WebDash()
{
	if (IsSwinging()) ReleaseSwing(false);
	const FVector F = CameraForward.GetSafeNormal2D();
	FVector V = Velocity / M;
	const float Hs = FVector(V.X, V.Y, 0.f).Size();
	const float Sp = FMath::Min(FMath::Max(Hs + 11.f, 26.f), VMAX);
	V.X = F.X * Sp; V.Y = F.Y * Sp; V.Z = FMath::Max(V.Z, 3.5f);
	Velocity = V * M;
	Zip = FSpiderZip();
	Zip.TargetCm = UpdatedComponent->GetComponentLocation() + (F * 16.f + FVector(0.f, 0.f, 3.f)) * M;
	ZipCooldown = 0.45f; SinceRelease = 0.f;
	SetMovementMode(MOVE_Falling);
}

bool USpiderMovementComponent::StepWallZip(float H)
{
	if (bJumpPressed)
	{
		bJumpPressed = false;
		FVector Fwd = CameraForward.GetSafeNormal2D();
		if (Fwd.IsNearlyZero()) Fwd = UpdatedComponent->GetForwardVector().GetSafeNormal2D();
		Velocity = (Fwd * 24.f + FVector(0.f, 0.f, 11.f)) * M;
		ZipCooldown = 0.5f;
		SinceRelease = 0.f;
		SetMovementMode(MOVE_Falling);
		return false;
	}
	Zip.T += H;
	const float U = FMath::Clamp(Zip.T / Zip.Dur, 0.f, 1.f);
	const FVector Cur = FMath::Lerp(Zip.StartCm, Zip.TargetCm, FMath::SmoothStep(0.f, 1.f, U));
	{
		FHitResult Hit;
		if (!SweepTo(Cur, Hit))
		{   // an overhang / ledge on the way up: hold the wall there
			UE_LOG(LogTemp, Display, TEXT("SB_ZIP wall zip blocked z=%.1f n=(%.2f,%.2f,%.2f)"), PosM().Z, Hit.ImpactNormal.X, Hit.ImpactNormal.Y, Hit.ImpactNormal.Z);
			SetMovementMode(MOVE_Falling);
			FHitResult WallHit;
			// back onto the wall (its climb goes round the overhang); failing that, drift off it, never a dead stop in the air
			if (!RayM(PosM(), -Zip.Normal, 2.5f, WallHit) || !TryStartWall(WallHit, true)) Velocity = (Zip.Normal * 3.f + FVector(0.f, 0.f, 2.f)) * M;
			return false;
		}
	}
	const FVector Dir = (Zip.TargetCm - Zip.StartCm).GetSafeNormal();
	Velocity = Dir * FMath::Lerp(Zip.Speed0, Zip.Speed1, U) * M;
	if (U >= 1.f || FVector::Dist(Cur, Zip.TargetCm) < 150.f)
	{
		FHitResult WallHit;
		if (RayM(PosM(), -Zip.Normal, 2.5f, WallHit)) { TryStartWall(WallHit, true); return false; }
		Velocity = Dir * Zip.Speed1 * M;
		SetMovementMode(MOVE_Falling);
		return false;
	}
	return true;
}

// ------------------------------------------------------------------ anchors (anchors.js find)
bool USpiderMovementComponent::FindAnchor(const FVector& P, const FVector& Fwd, const FVector* Turn, float Speed, float FloorM, FVector& OutCm, bool& bOutLow) const
{
	bOutLow = false;
	const FVector Want = Turn ? (Fwd * 0.55f + *Turn * 0.9f).GetSafeNormal2D() : Fwd.GetSafeNormal2D();
	const FVector Right(-Want.Y, Want.X, 0.f);
	const float HAbove = P.Z - FloorM;
	// altitude band: the desired anchor sits ~30-40 m over the STREET (chains stay in the canyon); above the band the anchor
	// may be only slightly above the body, so the next arc dips back down instead of stair-stepping up the skyline
	const float StreetZ = GroundZ > -999.f ? FMath::Min(FloorM, GroundZ) : FloorM;
	const float Band = StreetZ + FMath::Clamp(30.f + Speed * 0.25f, 30.f, 40.f);
	const bool bHigh = P.Z > Band - 4.f;

	struct FPass { float Ahead, Up, MinAbove, MinL, MaxL, MinAhead, MaxLat, ElevLo, ElevHi; };
	FPass Passes[2] = {
		{ FMath::Clamp(12.f + Speed * 0.75f, 18.f, 40.f) * FMath::Clamp(HAbove / 20.f, 0.55f, 1.f),
		  FMath::Clamp(15.f + Speed * 0.25f, 15.f, 26.f) * FMath::Clamp(1.25f - (HAbove - 18.f) / 40.f, 0.4f, 1.f),
		  5.f, 9.f, 72.f, 2.f, 22.f, 0.5f, 1.3f },
		{ FMath::Clamp(16.f + Speed * 0.7f, 22.f, 46.f), 26.f, 4.f, 8.f, 95.f, 4.f, 40.f, 0.3f, 1.4f },
	};
	if (bHigh) for (FPass& Ps : Passes) { Ps.MinAbove = 1.5f; Ps.ElevLo = 0.12f; }
	static const float Lats[] = { 0.f, -6.f, 6.f, -12.f, 12.f, -18.f, 18.f, -26.f, 26.f, -34.f, 34.f };
	static const float Dzs[] = { 0.f, 6.f, -4.f };

	struct FCand { float Score; FVector Cm; };
	TArray<FCand, TInlineAllocator<40>> Cands;
	for (int32 Pi = 0; Pi < 2; ++Pi)
	{
		const FPass& Ps = Passes[Pi];
		const FVector D(P.X + Want.X * Ps.Ahead, P.Y + Want.Y * Ps.Ahead,
			FMath::Max(P.Z + Ps.MinAbove + 1.f, FMath::Min(P.Z + Ps.Up, Band)));
		Cands.Reset();
		for (float Lat : Lats)
		{
			if (Pi == 0 && FMath::Abs(Lat) > 30.f) continue;
			for (float Dz : Dzs)
			{
				const FVector Target = D + Right * Lat + FVector(0.f, 0.f, Dz);
				FHitResult Hit;
				if (!RayM(P, (Target - P).GetSafeNormal(), Ps.MaxL, Hit)) continue;
				const FVector N = Hit.ImpactNormal;
				if (FMath::Abs(N.Z) > 0.5f) continue;                       // facades only, not roofs / the street
				const FVector A = Hit.ImpactPoint / M;
				const FVector Rel = A - P;
				const float L = Rel.Size();
				if (L < Ps.MinL || L > Ps.MaxL || A.Z < P.Z + Ps.MinAbove) continue;
				if (((P - A) | N) < 4.f) continue;                          // well in front of the face, never the wall he is on
				const float Ahead = Rel | Want;
				if (Ahead < Ps.MinAhead) continue;
				const float LatA = Rel | Right;
				const float Elev = FMath::Atan2(Rel.Z, Rel.Size2D());
				float Score = FVector::Dist(A, D) / 10.f + FMath::Max(0.f, A.Z - D.Z) * 0.08f;
				Score += FMath::Max(0.f, FMath::Abs(LatA) - Ps.MaxLat) * 0.25f;
				Score += FMath::Max(0.f, Ps.ElevLo - Elev) * 4.f + FMath::Max(0.f, Elev - Ps.ElevHi) * 3.f;
				Score -= FMath::Min(Ahead, 40.f) * 0.02f;
				if (Turn)
				{   // corner swing: faces lining the new street, never walls blocking it
					const float Nd = N | *Turn;
					if (Nd < -0.5f) Score += 4.f; else if (FMath::Abs(Nd) < 0.5f) Score -= 0.5f;
				}
				Cands.Add({ Score, Hit.ImpactPoint });
			}
		}
		Cands.Sort([](const FCand& X, const FCand& Y) { return X.Score < Y.Score; });
		int32 Tries = 0;
		for (const FCand& C : Cands)
		{
			if (++Tries > 7) break;
			// cheap arc check: the body path from here down to the arc bottom must be clear
			const FVector A = C.Cm / M;
			const float Rope = FMath::Max(5.f, FMath::Min(FVector::Dist(P, A), A.Z - FloorM - 3.2f));
			const FVector Dd = FVector(A.X, A.Y, A.Z - Rope) - P;
			const float Len = Dd.Size();
			FHitResult Hb;
			if (Len >= 1.f && RayM(P, Dd / Len, Len, Hb) && Hb.ImpactNormal.Z <= 0.7f && Tries < 6) continue;
			OutCm = C.Cm;
			return true;
		}
	}
	if (HAbove > 3.f && !bHigh) return ConeRays(P, Want, OutCm);   // high up with nothing in the band: dive, don't grab the skyline
	return false;
}

bool USpiderMovementComponent::ConeRays(const FVector& P, const FVector& Fwd, FVector& OutCm) const
{
	// fallback (anchors.js coneRays): a ray cone ahead and up, the best facade hit ~30 m away at ~55 deg
	float Best = TNumericLimits<float>::Max();
	bool bFound = false;
	for (float E : { 0.95f, 1.15f, 0.75f, 1.3f })
		for (float Y : { 0.f, 0.35f, -0.35f, 0.7f, -0.7f, 1.05f, -1.05f })
		{
			const FVector Hd = Fwd.RotateAngleAxis(FMath::RadiansToDegrees(Y), FVector::UpVector);
			const FVector Dir = (Hd * FMath::Cos(E) + FVector::UpVector * FMath::Sin(E)).GetSafeNormal();
			FHitResult Hit;
			if (!RayM(P, Dir, 90.f, Hit) || Hit.ImpactPoint.Z / M < P.Z + 5.f || Hit.Distance / M < 9.f || Hit.ImpactNormal.Z > 0.7f) continue;
			const float Score = FMath::Abs(E - 0.95f) * 2.f + FMath::Abs(Y) * 1.2f + FMath::Abs(Hit.Distance / M - 30.f) / 20.f;
			if (Score < Best) { Best = Score; OutCm = Hit.ImpactPoint; bFound = true; }
		}
	return bFound;
}

// ------------------------------------------------------------------ swing (traversal.js tryStartSwing / startSwing / releaseSwing)
bool USpiderMovementComponent::TryStartSwing()
{
	const FVector P = PosM();
	FVector Fwd = TravelDir();
	if (MoveInput.SizeSquared() >= 0.02f)
	{   // the NEXT anchor follows the player's chosen heading
		const FVector WantH = MoveInput.GetSafeNormal2D();
		if ((WantH | Fwd) > -0.5f) Fwd = FMath::Lerp(Fwd, WantH, 0.6f).GetSafeNormal2D();
	}
	FVector TurnV = FVector::ZeroVector;
	const FVector* Turn = nullptr;
	if (MoveInput.SizeSquared() > 0.1f) { TurnV = MoveInput.GetSafeNormal2D(); if ((TurnV | Fwd) < 0.85f) Turn = &TurnV; }
	const float Floor = FloorAtM(P.X, P.Y, FeetM() + 0.1f);
	FVector A; bool bLow;
	if (!FindAnchor(P, Fwd, Turn, Velocity.Size() / M, Floor, A, bLow)) { NoAnchorT += 0.06f; return false; }
	NoAnchorT = 0.f;
	StartSwing(A, bLow, Fwd, Turn, Velocity.Size2D() / M);
	bGroundSwing = false;
	return true;
}

void USpiderMovementComponent::StartSwing(const FVector& AnchorCm, bool bLow, const FVector& Fwd, const FVector* Turn, float HorizSpeed)
{
	Chain = SinceSwing <= CHAIN_BUF ? FMath::Min(CHAIN_MAX, Chain + 1) : 0;   // momentum chain
	const bool bPrevRight = Swing.bRightHand;
	Swing = FSpiderSwing();
	FSpiderSwing& S = Swing;
	const FVector P = PosM(), A = AnchorCm / M;
	const float H = HalfM();
	S.AnchorCm = AnchorCm; S.bLow = bLow;
	S.Dir = Turn ? FMath::Lerp(Fwd, *Turn, 0.6f).GetSafeNormal2D() : Fwd.GetSafeNormal2D();

	// physics pivot: the anchor projected into the travel plane (corner turns steer the plane, never an offset pivot —
	// an offset pivot plus reel-in was the source of sideways position jumps); the web is still drawn to the real anchor
	const float Dx = A.X - P.X, Dy = A.Y - P.Y, Along = Dx * S.Dir.X + Dy * S.Dir.Y;
	S.Pivot = FVector(P.X + S.Dir.X * Along, P.Y + S.Dir.Y * Along, A.Z);
	const float L = FVector::Dist(P, S.Pivot);

	// no ground scraping: the bottom of the arc keeps the feet clear of the highest floor under it
	float FMax = -1000.f;
	for (float K : { 0.f, 0.5f, 1.f, 1.4f })
		FMax = FMath::Max(FMax, FloorAtM(P.X + (S.Pivot.X - P.X) * K, P.Y + (S.Pivot.Y - P.Y) * K, S.Pivot.Z - 2.f));
	// arc depth: dip toward the street but keep the feet over bus height; chained swings dip at most SWING_DIP (they climb)
	const float HEntry = P.Z - H - FMax;
	float BottomFeet = bLow ? 3.f : FMath::Max(FMax < 1.f ? 4.2f : 2.6f, FMath::Clamp(8.f + HEntry * 0.3f, 11.f, 18.f));
	if (!bLow) BottomFeet = FMath::Max(BottomFeet, HEntry - SWING_DIP);
	S.RopeTarget = FMath::Max(4.f, FMath::Min(L, S.Pivot.Z - FMax - H - BottomFeet));
	{   // arc depth without reel-in: raise the (virtual) pivot for a longer, flatter arc
		const float Y0 = P.Z, B = FMax + H + BottomFeet, Dyc = Y0 - B;
		const float Hd = FVector::Dist2D(S.Pivot, P);
		if (Dyc > 0.5f && S.Pivot.Z - L < B)
		{
			const float U = FMath::Min(70.f, (Hd * Hd - Dyc * Dyc) / (2.f * Dyc));
			if (U > S.Pivot.Z - Y0) S.Pivot.Z = Y0 + U;
			S.RopeTarget = FMath::Max(S.RopeTarget, FVector::Dist(P, S.Pivot) - 1.f);
		}
	}
	// dive catch: a web caught out of a fast dive slings the stored speed forward at the bottom of the arc
	{
		const float Sp0 = Velocity.Size() / M;
		const bool bFalling = Velocity.Z / M < -20.f || bDive;
		S.DiveK = bFalling && Sp0 > 24.f ? FMath::Clamp((Sp0 - 22.f) / 32.f, 0.f, 1.f) : 0.f;
	}
	S.Rope = FVector::Dist(P, S.Pivot);
	S.Y0 = P.Z;

	// momentum conservation: velocity rotated onto the arc tangent, keeping speed (dive speed becomes swing speed)
	FVector V = Velocity / M;
	const FVector Rd = (S.Pivot - P).GetSafeNormal();
	const float Sp = V.Size(), Vr = V | Rd;
	const FVector Tan = V - Rd * Vr;
	if (Tan.SizeSquared() > 0.01f) V = Tan.GetSafeNormal() * Sp * (Vr < 0.f ? 0.96f : 1.f);
	else if (Sp > 0.5f) V = S.Dir * Sp;
	if (HorizSpeed < 13.f)
	{   // web yank when starting slow, along the arc tangent (never toward the pivot, which would slacken the web)
		const FVector Yd = S.Dir - Rd * (S.Dir | Rd);
		if (Yd.SizeSquared() > 1e-3f) V += Yd.GetSafeNormal() * (13.f - HorizSpeed) * 0.85f;
	}
	CapSpeed(V, VMaxC());
	Velocity = V * M;

	const FVector Right(-S.Dir.Y, S.Dir.X, 0.f);
	const float LatA = Dx * Right.X + Dy * Right.Y;
	S.bRightHand = FMath::Abs(LatA) > 2.f ? LatA > 0.f : !bPrevRight;
	bDive = false;
	UE_LOG(LogTemp, Display, TEXT("SB_SWING start rope=%.1f target=%.1f ahead=%.1f lat=%.1f up=%.1f speed=%.1f chain=%d"),
		S.Rope, S.RopeTarget, Along, LatA, A.Z - P.Z, V.Size(), Chain);
	SetMovementMode(MOVE_Custom, (uint8)ESpiderMoveMode::Swing);
}

void USpiderMovementComponent::ReleaseSwing(bool bJump)
{
	// release inertia: the arc velocity carries over 1:1 plus a boost along it (+ the momentum chain)
	FVector V = Velocity / M;
	const float Sp = V.Size();
	if (Sp > 0.5f) V *= (Sp + RELEASE_BOOST + CHAIN_REL * Chain) / Sp;
	FVector Hv = V.GetSafeNormal2D();
	if (Hv.IsNearlyZero()) Hv = CharacterOwner->GetActorForwardVector().GetSafeNormal2D();
	if (!bJump) V.Z = FMath::Min(FMath::Max(V.Z, REL_UP_VY), FMath::Max(V.Z + REL_UP, REL_UP * 0.75f));
	else
	{   // jump-release: stronger forward push and a pop off the web; no new web until the apex
		V.X += Hv.X * SWING_JUMP; V.Y += Hv.Y * SWING_JUMP;
		V.Z = FMath::Min(SWING_JUMP_VY, FMath::Max(V.Z + SWING_JUMP_UP, SWING_JUMP_UP * 0.85f));
		bJumpRelHold = true;
	}
	V.X += Hv.X * REL_NOTRICK; V.Y += Hv.Y * REL_NOTRICK;
	if (!bJump)
	{   // altitude governor (PS5 feel: chains stay in the street canyon): above ~22 m over the street the release pop is
		// capped progressively and half the lift it would have added goes into forward speed instead
		const float StreetZ = GroundZ > -999.f ? GroundZ : PosM().Z - GetHeightAboveFloorM();
		const float Hgt = PosM().Z - StreetZ;
		const float K = FMath::Clamp((Hgt - 22.f) / 18.f, 0.f, 1.f);
		if (K > 0.f && V.Z > 2.f)
		{
			const float Cap = FMath::Lerp(V.Z, 2.f, K);
			const float Lost = V.Z - Cap;
			V.Z = Cap;
			V.X += Hv.X * Lost * 0.5f; V.Y += Hv.Y * Lost * 0.5f;
		}
	}
	const float Hs = V.Size2D(), Hl = FMath::Max(VMaxC(), Sp);
	if (Hs > Hl) { V.X *= Hl / Hs; V.Y *= Hl / Hs; }
	Velocity = V * M;
	SwingCooldown = bJump ? 0.35f : 0.05f;
	SinceRelease = 0.f; AirT = 0.f; RelT = 0.f;
	SetMovementMode(MOVE_Falling);
}

// ------------------------------------------------------------------ custom physics dispatch
void USpiderMovementComponent::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (IsSwinging())
	{
		if (DeltaTime < MIN_TICK_TIME) return;
		float Remaining = DeltaTime;
		while (Remaining > KINDA_SMALL_NUMBER && IsSwinging())
		{
			const float H = FMath::Min(Remaining, 1.f / 120.f);
			Remaining -= H;
			if (!StepSwing(H)) break;
		}
		if (!IsSwinging() && Remaining > MIN_TICK_TIME) StartNewPhysics(Remaining, Iterations + 1);
		return;
	}
	if (IsOnWall())
	{
		if (DeltaTime < MIN_TICK_TIME) return;
		float Remaining = DeltaTime;
		while (Remaining > KINDA_SMALL_NUMBER && IsOnWall())
		{
			const float H = FMath::Min(Remaining, 1.f / 60.f);
			Remaining -= H;
			if (!StepWall(H)) break;
		}
		if (!IsOnWall() && Remaining > MIN_TICK_TIME) StartNewPhysics(Remaining, Iterations + 1);
		return;
	}
	if (IsZipping())
	{
		if (DeltaTime < MIN_TICK_TIME) return;
		float Remaining = DeltaTime;
		while (Remaining > KINDA_SMALL_NUMBER && IsZipping())
		{
			const float H = FMath::Min(Remaining, 1.f / 60.f);
			Remaining -= H;
			if (!StepZip(H)) break;
		}
		if (!IsZipping() && Remaining > MIN_TICK_TIME) StartNewPhysics(Remaining, Iterations + 1);
		return;
	}
	Super::PhysCustom(DeltaTime, Iterations);
}

// ------------------------------------------------------------------ air (traversal.js stepAir), replaces the stock falling
void USpiderMovementComponent::PhysFalling(float DeltaTime, int32 Iterations)
{
	if (DeltaTime < MIN_TICK_TIME) return;
	float Remaining = DeltaTime;
	bool bFirst = true;
	while (Remaining > KINDA_SMALL_NUMBER && IsFalling())
	{
		const float H = FMath::Min(Remaining, 1.f / 120.f);
		Remaining -= H;
		const bool bGo = StepAir(H, Remaining, Iterations);
		if (bFirst) { bSwingPressed = false; bFirst = false; }   // a button edge counts for the first substep only
		if (!bGo) break;
	}
	if (!IsFalling() && Remaining > MIN_TICK_TIME) StartNewPhysics(Remaining, Iterations + 1);
}

bool USpiderMovementComponent::StepAir(float H, float& Remaining, int32 Iterations)
{
	FVector V = Velocity / M;
	AirT += H;
	const float HF = GetHeightAboveFloorM();
	// stick forward while falling fast tips into the head-first dive (faster fall + speed)
	const bool bWDive = (MoveInput | CameraForward.GetSafeNormal2D()) > 0.5f && AirT > 0.3f && (V.Z < -7.f || (bDive && V.Z < 0.f)) && HF > 6.f;
	bDive = bWDive && AirT > 0.08f && HF > 3.f;
	float Gr = G;
	if (!bDive && FMath::Abs(V.Z) < 3.5f) Gr *= 0.55f;   // apex hang time
	if (bDive) Gr *= 1.55f;
	// swing held with nothing to attach to: never a dead free-fall — a web-assisted glide-dive that trades height for
	// forward speed until something comes in range (the search keeps running every 60 ms)
	bGliding = bSwingHeld && !bDive && NoAnchorT > 0.15f && V.Z < -4.f && AirT > 0.3f && HF > 3.5f;
	if (bGliding)
	{
		Gr *= 0.5f;
		const float Hs0 = V.Size2D();
		FVector Hv0 = V.GetSafeNormal2D();
		if (Hv0.IsNearlyZero()) Hv0 = CameraForward.GetSafeNormal2D();
		const float Conv = FMath::Min(FMath::Max(0.f, -V.Z - 13.f), 18.f * H);   // descent beyond ~13 m/s becomes forward speed
		V.Z += Conv;
		V += Hv0 * FMath::Min(Conv * 0.9f + 3.f * H, FMath::Max(0.f, 34.f - Hs0));
	}
	V.Z = FMath::Max(V.Z - Gr * H, bDive ? -72.f : -56.f);
	if (bGliding && NoAnchorT < 4.f && HF < 12.f) V.Z = Damp(V.Z, -2.5f, 3.f, H);

	// air control: after a web release the release velocity owns the flight; the stick fades in over ~0.9 s
	RelT += H;
	const float RelK = FMath::Clamp((RelT - 0.35f) / 0.55f, 0.f, 1.f);
	const float Mag = FMath::Min(1.f, MoveInput.Size()) * RelK;
	const float Hs = V.Size2D();
	if (Mag > 0.05f)
	{
		const FVector In = MoveInput.GetSafeNormal2D();
		if (Hs < 9.f)
		{
			V.X += In.X * 16.f * Mag * H; V.Y += In.Y * 16.f * Mag * H;
			const float N = V.Size2D(), Cap = FMath::Max(9.f, Hs);
			if (N > Cap) { V.X *= Cap / N; V.Y *= Cap / N; }
		}
		else
		{
			const float Cur = FMath::Atan2(V.Y, V.X);
			const float D = FMath::FindDeltaAngleRadians(Cur, FMath::Atan2(In.Y, In.X));
			const float Na = Cur + FMath::Clamp(D, -1.9f * Mag * H, 1.9f * Mag * H);
			const float Sp = FMath::Abs(D) > 2.2f ? FMath::Max(6.f, Hs - 8.f * H) : Hs;   // pulling back = air brake
			V.X = FMath::Cos(Na) * Sp; V.Y = FMath::Sin(Na) * Sp;
		}
	}
	if (bDive)
	{
		const float N = V.Size2D();
		if (N > 2.f) { const float K = FMath::Min(N + 5.f * H, 38.f) / N; V.X *= K; V.Y *= K; }
	}
	if (Hs > 38.f + 3.5f * Chain) { V.X *= 1.f - 0.12f * H; V.Y *= 1.f - 0.12f * H; }
	if (Hs > 12.f && RelK >= 1.f && (SinceRelease < 0.4f || bSwingHeld)) Corridor(H, V);

	// move
	const FVector Delta = V * M * H;
	FHitResult Hit;
	SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);
	if (Hit.bBlockingHit)
	{
		if (V.Z <= 0.f && IsValidLandingSpot(UpdatedComponent->GetComponentLocation(), Hit))
		{   // landing
			Velocity = V * M;
			Remaining += H * (1.f - Hit.Time);
			ProcessLanded(Hit, Remaining, Iterations);
			Remaining = 0.f;
			return false;
		}
		const FVector N = Hit.ImpactNormal;
		if (FMath::Abs(N.Z) < 0.5f)
		{
			const FVector N2 = N.GetSafeNormal2D();
			const FVector Hv = V.GetSafeNormal2D();
			const float Into = Hv.IsNearlyZero() ? 0.f : -(Hv | N2);
			const bool bPushIn = (MoveInput | N2) < -0.4f;
			// chaining (swing held, or just released) and not deliberately steering into the wall: skip off it
			const bool bChaining = (bSwingHeld || RelT < 0.7f) && !bPushIn && V.Size2D() > 9.f;
			FHitResult Top;
			const FVector P = PosM();
			const bool bTall = RayM(FVector(P.X, P.Y, FeetM() + 1.25f), -N2, 1.5f, Top);   // the wall goes on above the knees
			const float Sp = V.Size();
			const bool bHard = Into > 0.55f && Sp > 9.f;   // a near head-on hit at speed: the wall run (never a cling)
			if ((bPushIn || (bHard && !bChaining) || (Into > 0.3f && Sp < 6.f)) && WallCooldown <= 0.f && bTall && WideWall(N2, Hit.ImpactPoint / M))
			{
				Velocity = V * M;
				bPushingIntoWall = bPushIn;
				const bool bStarted = TryStartWall(Hit, bHard || (bSwingHeld && Sp > 7.f) || Sp > 18.f);
				bPushingIntoWall = false;
				if (bStarted) return false;
			}
			const float Vn = V | N2;
			if (Vn < 0.f)
			{
				V -= N2 * Vn;
				// chaining through a facade graze: skip off it along the street (keeps the flow, never a wall-run up the tower)
				if (bChaining && -Vn > 3.f) { V += N2 * FMath::Clamp(-Vn * 0.25f, 1.5f, 4.f); WallCooldown = 0.25f; }
			}
		}
		else if (N.Z < -0.5f && V.Z > 0.f) V.Z = 0.f;
		SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}
	Velocity = V * M;

	// swing attach (held): search throttled; after a jump-release wait for the apex (a fresh press still grabs at once)
	if (bJumpRelHold && V.Z <= 0.f) bJumpRelHold = false;
	if (bSwingHeld && SwingCooldown <= 0.f && (!bJumpRelHold || bSwingPressed))
	{
		const bool bReady = bSwingPressed || (bGroundSwing && AirT > 0.14f) || (AirT > 0.1f && V.Z < 5.5f) || V.Z < -6.f;
		SearchT -= H;
		if (bReady && SearchT <= 0.f) { SearchT = 0.06f; if (TryStartSwing()) return false; }
	}
	return true;
}

// corridor keeping: swing / air chains stay in the street canyon (facades within 16 m at the sides push him back out)
void USpiderMovementComponent::Corridor(float H, FVector& V)
{
	CorrT -= H;
	if (CorrT <= 0.f)
	{
		CorrT = 0.05f; CorrPush = FVector::ZeroVector;
		const FVector Hv = V.GetSafeNormal2D();
		if (Hv.IsNearlyZero()) return;
		const FVector Right(-Hv.Y, Hv.X, 0.f);
		const float Sp = V.Size2D();
		const FVector P = PosM();
		for (float Sg : { 1.f, -1.f })
			for (float FwdK : { 0.f, 0.5f })
			{
				FHitResult Hit;
				if (!RayM(P, (Right * Sg + Hv * FwdK).GetSafeNormal(), 16.f, Hit) || FMath::Abs(Hit.ImpactNormal.Z) > 0.5f) continue;
				const float K = FMath::Clamp((16.f - Hit.Distance / M) / 11.f, 0.f, 1.f);   // 0 at 16 m .. 1 at 5 m
				CorrPush += Right * (-Sg * K * K * (FwdK > 0.f ? 0.6f : 1.f) * FMath::Min(1.f, Sp / 15.f));
			}
	}
	// the probe result changes in 50 ms steps: blend it in per substep so the push never arrives as a jolt
	CorrPushS = FMath::Lerp(CorrPushS, CorrPush, 1.f - FMath::Exp(-12.f * H));
	if (CorrPushS.SizeSquared() < 1e-4f) return;
	// don't fight a player deliberately steering into the wall (they want a wall-run)
	if (MoveInput.SizeSquared() > 0.1f && -(MoveInput | CorrPushS) / CorrPushS.Size() / MoveInput.Size() > 0.5f) return;
	V += CorrPushS * 24.f * H;
}

// look-ahead along the swing: a facade within ~0.9 s of travel bends the heading toward the canyon (rad this step)
float USpiderMovementComponent::FacadeAvoid(float H, const FVector& P, const FVector& V)
{
	AvoidT -= H;
	if (AvoidT <= 0.f)
	{
		AvoidT = 0.06f; AvoidRate = 0.f;
		const FVector Hv = V.GetSafeNormal2D();
		const float Hs = V.Size2D();
		FHitResult Hit;
		const float Look = FMath::Clamp(Hs * 0.9f, 8.f, 34.f);
		if (!Hv.IsNearlyZero() && Hs > 6.f && RayM(P, Hv, Look, Hit) && FMath::Abs(Hit.ImpactNormal.Z) < 0.5f)
		{
			const FVector N = Hit.ImpactNormal.GetSafeNormal2D();
			const float Into = -(Hv | N);
			if (Into > 0.25f)
			{   // turn toward the wall tangent that is closer to the current heading
				const FVector T(-N.Y, N.X, 0.f);
				const float Sd = (Hv | T) >= 0.f ? 1.f : -1.f;
				const float Urgency = FMath::Clamp(1.f - (Hit.Distance / M) / Look, 0.f, 1.f);
				const FVector Tgt = T * Sd + N * 0.3f;
				const float D = FMath::FindDeltaAngleRadians(FMath::Atan2(Hv.Y, Hv.X), FMath::Atan2(Tgt.Y, Tgt.X));
				AvoidRate = FMath::Clamp(D, -1.f, 1.f) * (0.6f + 2.2f * Urgency) * Into;
			}
		}
	}
	AvoidRateS = Damp(AvoidRateS, AvoidRate, 12.f, H);   // a stepped turn rate read as a twitch in the arc
	return AvoidRateS * H;
}

// is the contact a real facade (both sides of the contact present and coplanar)? Poles / posts are not wall-runnable
bool USpiderMovementComponent::WideWall(const FVector& N, const FVector& PointM) const
{
	const FVector T(-N.Y, N.X, 0.f);
	const float Z = PosM().Z;
	for (float Sd : { -1.f, 1.f })
	{
		const FVector O(PointM.X + N.X * 0.5f + T.X * Sd * 0.5f, PointM.Y + N.Y * 0.5f + T.Y * Sd * 0.5f, Z);
		FHitResult Hit;
		if (!RayM(O, -N, 1.1f, Hit) || FMath::Abs(Hit.ImpactNormal.Z) >= 0.5f || (Hit.ImpactNormal.GetSafeNormal2D() | N) <= 0.8f) return false;
	}
	return true;
}

// facade contact for the swing with a wider radius (capsule + 22 cm keeps the limbs out of the bricks): the swept hit, or
// the nearest facade inside that radius (he is pushed back out to it)
bool USpiderMovementComponent::FacadeContact(const FHitResult& Swept, FVector& OutN)
{
	if (Swept.bBlockingHit && FMath::Abs(Swept.ImpactNormal.Z) < 0.5f) { OutN = Swept.ImpactNormal.GetSafeNormal2D(); return true; }
	const float Rw = (CharacterOwner ? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleRadius() / M : 0.36f) + 0.22f;
	const FVector P = PosM();
	float Best = Rw;
	bool bHit = false;
	for (int32 I = 0; I < 8; ++I)
	{
		const FVector D = FRotator(0.f, I * 45.f, 0.f).Vector();
		FHitResult Hit;
		if (RayM(P, D, Rw, Hit) && FMath::Abs(Hit.ImpactNormal.Z) < 0.5f && Hit.Distance / M < Best)
		{
			Best = Hit.Distance / M; OutN = Hit.ImpactNormal.GetSafeNormal2D(); bHit = true;
		}
	}
	if (bHit)
	{
		FHitResult Out;
		SafeMoveUpdatedComponent(OutN * (Rw - Best) * M, UpdatedComponent->GetComponentQuat(), true, Out);
	}
	return bHit;
}

// rope wrap: a building between the body and the anchor (after steering round a corner) re-anchors ahead along the heading
// when a good anchor exists (the web is re-shot, never dropped), otherwise the web wraps on that building edge
void USpiderMovementComponent::RopeWrap(float H)
{
	FSpiderSwing& S = Swing;
	S.WrapT -= H;
	if (S.WrapT > 0.f) return;
	S.WrapT = 0.05f;
	const FVector P = PosM(), A = S.AnchorCm / M;
	FVector D = A - P;
	const float L = D.Size();
	if (L < 4.f) return;
	D /= L;
	FHitResult Hit;
	if (!RayM(P, D, L - 1.5f, Hit) || Hit.Distance / M < 1.5f) return;
	{
		const float Fl = FloorAtM(P.X, P.Y, FeetM() + 0.1f);
		FVector NA; bool bLow;
		if (FindAnchor(P, S.Dir, nullptr, Velocity.Size() / M, Fl, NA, bLow) && NA.Z / M > P.Z + 3.f)
		{
			const FVector An = NA / M;
			const float Al = (An.X - P.X) * S.Dir.X + (An.Y - P.Y) * S.Dir.Y;
			S.AnchorCm = NA; S.bLow = bLow;
			S.Pivot = FVector(P.X + S.Dir.X * Al, P.Y + S.Dir.Y * Al, An.Z);
			S.Rope = FVector::Dist(P, S.Pivot);
			S.RopeTarget = FMath::Max(4.f, S.Rope - 6.f);
			UE_LOG(LogTemp, Display, TEXT("SB_SWING reanchor t=%.2f"), S.T);
			return;
		}
	}
	const FVector Pw = Hit.ImpactPoint / M + Hit.ImpactNormal * 0.06f;
	const float Al = (Pw.X - P.X) * S.Dir.X + (Pw.Y - P.Y) * S.Dir.Y;
	S.AnchorCm = Pw * M;
	S.Pivot = FVector(P.X + S.Dir.X * Al, P.Y + S.Dir.Y * Al, Pw.Z);
	S.Rope = FVector::Dist(P, S.Pivot);
	S.RopeTarget = FMath::Min(S.RopeTarget, S.Rope);
	UE_LOG(LogTemp, Display, TEXT("SB_SWING wrap t=%.2f"), S.T);
}

bool USpiderMovementComponent::StepSwing(float H)
{
	FSpiderSwing& S = Swing;
	S.T += H;
	// the web is released ONLY by letting go of the swing button; Space lets go with a jump
	if (!bSwingHeld) { ReleaseSwing(false); return false; }
	if (bJumpPressed) { bJumpPressed = false; ReleaseSwing(true); return false; }

	FVector P = PosM(), V = Velocity / M;
	const float Hm = HalfM();
	V.Z -= GS * H;
	FVector Rd = S.Pivot - P;
	Rd /= FMath::Max(Rd.Size(), 1e-3f);
	const FVector In = MoveInput;   // camera-relative stick

	// steering: the desired heading is the stick direction; the whole swing (plane, velocity, virtual pivot) precesses
	// about the BODY toward it — the body path stays continuous, only the arc's heading turns. Facades ahead bend it away.
	{
		float DYaw = 0.f;
		if (In.SizeSquared() >= 0.02f)
		{
			const FVector W = In.GetSafeNormal2D();
			const float D = FMath::FindDeltaAngleRadians(FMath::Atan2(S.Dir.Y, S.Dir.X), FMath::Atan2(W.Y, W.X));
			if (FMath::Abs(D) < 2.6f) DYaw = FMath::Clamp(D, -1.7f * H, 1.7f * H) * FMath::Clamp(FMath::Abs(D) / 0.25f, 0.f, 1.f);
		}
		DYaw += FacadeAvoid(H, P, V);
		if (FMath::Abs(DYaw) > 1e-6f)
		{
			const float Deg = FMath::RadiansToDegrees(DYaw);
			S.Dir = S.Dir.RotateAngleAxis(Deg, FVector::UpVector).GetSafeNormal2D();
			V = V.RotateAngleAxis(Deg, FVector::UpVector);
			S.Pivot = P + (S.Pivot - P).RotateAngleAxis(Deg, FVector::UpVector);
		}
	}
	const FVector SideA(-S.Dir.Y, S.Dir.X, 0.f);
	// never grind along a facade: a wall within 2.5 m at the side pushes the body (and the virtual pivot) out to the street
	S.SideT -= H;
	if (S.SideT <= 0.f)
	{
		S.SideT = 0.05f; S.SideK = 0.f;
		for (float Sg : { 1.f, -1.f })
		{
			FHitResult Hh;
			if (RayM(P, SideA * Sg, 2.5f, Hh) && FMath::Abs(Hh.ImpactNormal.Z) < 0.5f)
			{
				S.SideN = Hh.ImpactNormal.GetSafeNormal2D();
				S.SideK = 1.f - (Hh.Distance / M) / 2.5f;
			}
		}
	}
	S.SideKS = Damp(S.SideKS, S.SideK, 14.f, H);
	if (S.SideKS > 1e-3f) { V += S.SideN * 10.f * S.SideKS * H; S.Pivot += S.SideN * 3.f * S.SideKS * H; }
	// keep the pendulum in its plane: sideways velocity decays (no drift into facades)
	V -= SideA * (V | SideA) * (1.f - FMath::Exp(-2.5f * H));
	Corridor(H, V);
	const float Spd = V.Size();

	// pump: stick along the swing while moving forward on the arc, strongest at the bottom, never past ~66 deg of arc
	const FVector Tan = V - Rd * (V | Rd);
	const float Push = In.SizeSquared() > 0.01f ? FMath::Clamp((In | S.Dir) / FMath::Max(In.Size(), 1e-3f), 0.f, 1.f) : 0.f;
	if (Push > 0.f && Tan.SizeSquared() > 0.01f && (Tan | S.Dir) > 0.f && S.TautT > 0.f)
	{
		const float E = 0.5f * Spd * Spd + GS * (P.Z - S.Pivot.Z);
		const float ECap = -GS * S.Rope * FMath::Cos(PUMP_MAX_ANG);
		const float Room = FMath::Clamp((ECap - E) / (GS * 1.5f), 0.f, 1.f);
		const float Bottom = FMath::Max(0.f, Rd.Z);
		V += Tan.GetSafeNormal() * (13.f * Bottom * Bottom * Push * Room * H);
	}
	// climb assist: on the rising half, with the stick along the swing, the web drives him until he is SWING_GAIN above the
	// height he attached at, so every swing exits higher than it began
	if (Push > 0.f && Tan.SizeSquared() > 0.01f && V.Z > 0.f && (Tan | S.Dir) > 0.f && S.TautT > 0.1f)
	{
		const float Short = S.Y0 + SWING_GAIN - P.Z;
		if (Short > 0.f) V += Tan.GetSafeNormal() * (FMath::Min(Short, 3.f) * 4.5f * Push * H);
	}
	// first-arc carry: before the first apex a web motor guarantees a minimum speed along the rising arc, so the opening
	// swing reaches the anchor's height instead of stalling
	if (!S.bApexed)
	{
		const float Ang = SwingAngle(P);
		if (Ang > 0.15f && Ang < 1.f && S.TautT > 0.05f && S.Tension > 0.05f)
		{
			const FVector Tg = S.Dir * FMath::Cos(Ang) + FVector::UpVector * FMath::Sin(Ang);
			const float Vt = V | Tg;
			if (Vt > -1.5f)
			{
				const float U = FMath::Clamp((Ang - 0.15f) / 0.85f, 0.f, 1.f);
				const float VMin = FMath::Clamp(0.72f * FMath::Sqrt(GS * S.Rope), 12.f, 22.f) * U * U * (3.f - 2.f * U);
				if (Vt < VMin) V += Tg * FMath::Min(VMin - Vt, 30.f * H);
			}
		}
	}
	// drag (a momentum chain slips through the air) and the soft top speed
	V *= FMath::Max(0.f, 1.f - SWING_DRAG * (1.f - 0.08f * Chain) * Spd * H);
	if (Spd > 44.f + 3.5f * Chain) V *= 1.f - 0.3f * H;
	// reel toward the target length (faster near the floor); a slack web on attach goes taut at once
	{
		const float Fl = FloorAtM(P.X, P.Y, P.Z - Hm + 0.2f);
		const float Clear = P.Z - Hm - Fl;
		if (Clear < 2.2f && V.Z < 0.f) S.RopeTarget = FMath::Min(S.RopeTarget, FMath::Max(3.f, S.Pivot.Z - (Fl + 2.4f + Hm)));
		const float Want = Damp(S.Rope, S.RopeTarget, Clear < 1.5f ? 10.f : (S.bLow || Clear < 4.f) ? 6.f : 3.2f, H);
		S.Rope = FMath::Max(Want, S.Rope - (Clear < 3.f ? 22.f : 14.f) * H);   // reel-in speed limit: never yanked along the rope
		const float LNow = FVector::Dist(P, S.Pivot);
		if (LNow < S.Rope && S.T < 0.6f) S.Rope = FMath::Max(S.RopeTarget, LNow);
		else if (LNow < S.Rope && P.Z < S.Pivot.Z - 0.5f) S.Rope = FMath::Max(S.RopeTarget, FMath::Max(LNow, S.Rope - 45.f * H));
	}
	CapSpeed(V, VMaxC());

	// move along the velocity with collision; floors / ceilings stop the vertical
	const FVector DeltaCm = V * M * H;
	const FRotator Rot = CharacterOwner ? CharacterOwner->GetActorRotation() : FRotator::ZeroRotator;
	FHitResult Hit;
	SafeMoveUpdatedComponent(DeltaCm, Rot, true, Hit);
	if (Hit.bBlockingHit)
	{
		if ((Hit.ImpactNormal.Z > 0.5f && V.Z < 0.f) || (Hit.ImpactNormal.Z < -0.5f && V.Z > 0.f)) V.Z = 0.f;
		SlideAlongSurface(DeltaCm, 1.f - Hit.Time, Hit.Normal, Hit, true);
	}
	P = PosM();

	// rope constraint (slack allowed): an elastic strand — springs up to WEB_STRETCH, then hard-stops
	float Tension = 0.f, L = FVector::Dist(P, S.Pivot);
	S.Stretch = 0.f;
	if (L > S.Rope)
	{
		const FVector D = (P - S.Pivot) / L;
		const float SMax = FMath::Min(S.Rope * WEB_STRETCH, 0.9f);
		float Ex = L - S.Rope;
		if (Ex >= SMax)
		{
			FHitResult Hit2;
			SafeMoveUpdatedComponent((S.Pivot + D * (S.Rope + SMax) - P) * M, Rot, true, Hit2);
			Ex = SMax;
		}
		const float Vr = V | D;
		V -= D * WEB_K * Ex * H;
		if (Ex >= SMax - 1e-4f && Vr > 0.f) V -= D * Vr;
		else V -= D * Vr * (1.f - FMath::Exp(-WEB_DAMP * H));
		S.Stretch = Ex / FMath::Max(SMax, 1e-3f);
		Tension = FMath::Clamp((V.SizeSquared() / FMath::Max(S.Rope, 1.f) + GS * FMath::Max(0.f, -D.Z)) / (GS * 2.6f), 0.f, 1.f);
		P = PosM();
		L = FVector::Dist(P, S.Pivot);
	}
	// slack: over the top without the speed to hold the circle, the body free-falls inside it and the web sags
	{
		const FVector Du = (P - S.Pivot) / FMath::Max(L, 1e-3f);
		const float Need = (V.SizeSquared() - FMath::Square(V | Du)) / FMath::Max(L, 1.f) - GS * Du.Z;
		const float SlackT = Tension < 0.05f ? FMath::Max(FMath::Clamp(-Need / (GS * 0.35f), 0.f, 1.f), FMath::Clamp(S.Rope - L, 0.f, 1.f)) : 0.f;
		if (SlackT > 0.2f) S.SlackT += H; else if (Tension > 0.05f) S.SlackT = 0.f;
		S.Slack = Damp(S.Slack, SlackT, SlackT > S.Slack ? 6.f : 14.f, H);
	}
	S.Tension = Damp(S.Tension, Tension, 12.f, H);
	if (Tension > 0.05f) S.TautT += H;

	// facade contact: the web stays attached; the pivot is never deeper toward the facade than the body, and a real impact
	// is a wall-skip along the facade (keeps ~88% of the speed) with a short cooldown so he does not grind
	S.KickCd -= H;
	S.Kick = FMath::Max(0.f, S.Kick - H / 0.4f);
	FVector CN;
	if (FacadeContact(Hit, CN))
	{
		P = PosM();
		const float Dn = (P.X - S.Pivot.X) * CN.X + (P.Y - S.Pivot.Y) * CN.Y;
		if (Dn > 0.f) { S.Pivot.X += CN.X * (Dn + 0.6f); S.Pivot.Y += CN.Y * (Dn + 0.6f); }
		const float Vn = V | CN;
		if (Vn < 0.f)
		{
			const float Sp0 = V.Size();
			V -= CN * Vn;
			// the skip only off a real facade: a sill / sign / awning grazed by the capsule just slides (it used to kick)
			if (-Vn > 3.5f && S.KickCd <= 0.f && Sp0 > 6.f && WideWall(CN, P - CN * 0.4f))
			{
				FVector Slide = V.GetSafeNormal();
				FVector AlongW = S.Dir - CN * (S.Dir | CN); AlongW.Z = 0.f;
				if (AlongW.SizeSquared() > 1e-4f) Slide += AlongW.GetSafeNormal() * 0.45f;
				Slide += FVector::UpVector * 0.35f;
				Slide -= CN * (Slide | CN);
				if (Slide.SizeSquared() < 1e-4f) Slide = FVector::UpVector;
				V = Slide.GetSafeNormal() * Sp0 * 0.88f + CN * FMath::Clamp(-Vn * 0.12f, 1.5f, 3.f);
				S.KickCd = 0.35f; S.Kick = 1.f;
			}
		}
	}
	// floor contact: never scrape — lift and keep going
	P = PosM();
	{
		const float F2 = FloorAtM(P.X, P.Y, P.Z - Hm + 0.4f);
		const float Feet = P.Z - Hm;
		if (Feet < F2 + 0.3f)
		{   // eased lift (~85 % in 0.1 s), not a snap: the centre ray flickers over cars / props and every snap was a bump.
			// The capsule sweep above already keeps him out of the geometry itself.
			FHitResult Hit3;
			const float Need = F2 + 0.3f - Feet;
			SafeMoveUpdatedComponent(FVector(0.f, 0.f, Need * FMath::Min(1.f, Need > 0.6f ? 30.f * H : 18.f * H) * M), Rot, true, Hit3);
			V.Z = FMath::Max(V.Z, 0.f);
		}
	}
	// phase / apex; the dive catch slings him as he passes the bottom of the first arc
	P = PosM();
	{
		const float PrevPh = S.T > H ? S.Phase : -1.f;
		const float Along = (P.X - S.Pivot.X) * S.Dir.X + (P.Y - S.Pivot.Y) * S.Dir.Y;
		S.Phase = FMath::Clamp(FMath::Atan2(Along, FMath::Max(S.Pivot.Z - P.Z, 0.01f)) / 1.25f, -1.f, 1.f);
		S.Angle = SwingAngle(P);
		if (S.DiveK > 0.f && !S.bDiveBoosted && PrevPh < 0.f && S.Phase >= 0.f && S.TautT > 0.05f && V.SizeSquared() > 1.f)
		{
			S.bDiveBoosted = true;
			V += V.GetSafeNormal() * (5.f + 9.f * S.DiveK);
			CapSpeed(V, VMaxC() + 6.f);
		}
		S.AngMax = FMath::Max(S.AngMax, S.Angle);
		if (!S.bApexed && ((S.Angle < S.AngMax - 0.06f && S.AngMax > 0.2f) || S.T > 4.f)) S.bApexed = true;
	}
	Velocity = V * M;
	// no auto-release: while the button is held he keeps swinging (pure rope physics); the web only wraps / re-anchors
	RopeWrap(H);
	return true;
}
