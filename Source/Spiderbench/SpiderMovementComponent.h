// Web-swing movement, ported from spiderbench src/player/traversal/traversal.js (stepSwing / startSwing / releaseSwing)
// and anchors.js. The swing runs in metres internally (the constants match the JS version 1:1) and converts to cm at the
// edges. Ground / air movement is the stock CharacterMovement walking / falling, tuned to the JS numbers.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SpiderMovementComponent.generated.h"

UENUM(BlueprintType)
enum class ESpiderMoveMode : uint8
{
	None = 0,
	Swing = 1,
	Wall = 2,
	Zip = 3,
};

struct FSpiderSwing
{
	FVector AnchorCm = FVector::ZeroVector;   // where the web is drawn (real building surface)
	FVector Pivot = FVector::ZeroVector;      // physics pivot (m) — the anchor projected into the travel plane, may be raised for arc depth
	FVector Dir = FVector::ForwardVector;     // horizontal swing-plane direction
	float Rope = 20.f, RopeTarget = 20.f;     // m
	float T = 0.f, Tension = 0.f, TautT = 0.f, Y0 = 0.f, Stretch = 0.f;
	float Slack = 0.f, SlackT = 0.f, WrapT = 0.f, DiveK = 0.f;
	bool bDiveBoosted = false;
	float Angle = 0.f, AngMax = -9.f, Phase = 0.f;
	float KickCd = 0.f, Kick = 0.f, SideT = 0.f, SideK = 0.f, SideKS = 0.f;   // SideKS: SideK smoothed per substep
	FVector SideN = FVector::ZeroVector;
	bool bApexed = false;
	bool bLow = false;
	bool bRightHand = true;
};

struct FSpiderWall
{
	FVector Normal = FVector::ForwardVector;  // outward normal of the wall
	FVector Point = FVector::ZeroVector;     // contact point on wall surface (m)
	FVector Move = FVector::ZeroVector;      // (X = tangent right, Y = up)
	FVector Up = FVector::UpVector;
	float RunV = 0.f;                        // upward speed in m/s
	bool bFast = false;
	bool bVaulting = false;
	bool bAuto = false;                      // entered at speed from the air: a PS5-style wall run that launches him off
	float T = 0.f;                           // time on this wall (s)
	float Carry = 0.f;                       // along-wall speed kept from the entry (m/s, + = Right)
	float VaultT = 0.f;
	float OverhangCd = 0.f;                  // retry delay for ClimbRoundOverhang after it found no way round
	FVector VaultStart = FVector::ZeroVector;
	FVector VaultTarget = FVector::ZeroVector;
};

// a perch point for the web-zip (zippoints.js): a roof edge / corner spot with its outward normal, or a flat roof spot
struct FSpiderZipPoint
{
	FVector PosCm = FVector::ZeroVector;      // on the roof surface, inset from the edge
	FVector Normal = FVector::UpVector;       // outward (horizontal) for edges, up for a plain roof spot
	FVector StandCm = FVector::ZeroVector;    // capsule centre where his whole body fits standing on it
	float DistM = 0.f;
	float Score = 0.f;
};

enum class ESpiderZipPhase : uint8 { Fire, Flight, Catch };

struct FSpiderZip
{
	FVector TargetCm = FVector::ZeroVector;
	FVector Normal = FVector::ForwardVector;
	FVector StartCm = FVector::ZeroVector;
	float T = 0.f;                // time in the zip (s)
	float Dur = 0.5f;
	float Speed0 = 46.f;          // m/s (wall zip)
	float Speed1 = 16.f;          // m/s (wall zip)
	bool bWallZip = false;
	bool bPointLaunch = false;
	// point zip (traversal.js startZip / zipCurve / stepZip): webs fire -> slingshot along a quadratic arc with a burst
	// ramp, cruise and constant braking -> catch -> perch
	ESpiderZipPhase Phase = ESpiderZipPhase::Fire;
	FVector P0 = FVector::ZeroVector, P1 = FVector::ZeroVector, P2 = FVector::ZeroVector;   // arc (m)
	FVector AnchorLCm = FVector::ZeroVector, AnchorRCm = FVector::ZeroVector;              // web ends (two webs)
	float Lut[33] = {};
	float Len = 0.f, V0 = 0.f, VP = 0.f, DR = 0.f, DC = 0.f, DB = 0.f, TC = 0.f, AB = 0.f;
	float Tau = 0.f, U = 0.f, FireDur = 0.05f, Pitch = 0.f;
	float BlockT = 0.f;           // how long the flight has been blocked (slides along it; ends the zip only past ~0.12 s)
	bool bWebs = false, bFromGround = false, bLaunch = false;
};

UCLASS()
class SPIDERBENCH_API USpiderMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	USpiderMovementComponent();

	// input, written by the character every frame
	FVector MoveInput = FVector::ZeroVector;   // world-space horizontal, camera-relative, length 0..1
	FVector CameraForward = FVector::ForwardVector;
	FVector AimOriginCm = FVector::ZeroVector;   // the camera's view (zip targeting)
	FVector AimDir = FVector::ForwardVector;
	bool bSwingHeld = false;
	bool bSwingPressed = false;                // edge, consumed by TickSpider
	bool bJumpPressed = false;                 // edge, consumed by the swing / zip step
	bool bZipPressed = false;                  // edge, consumed by TryStartZip

	bool IsSwinging() const { return MovementMode == MOVE_Custom && CustomMovementMode == (uint8)ESpiderMoveMode::Swing; }
	bool IsOnWall() const { return MovementMode == MOVE_Custom && CustomMovementMode == (uint8)ESpiderMoveMode::Wall; }
	bool IsZipping() const { return MovementMode == MOVE_Custom && CustomMovementMode == (uint8)ESpiderMoveMode::Zip; }

	const FSpiderSwing& GetSwing() const { return Swing; }
	const FSpiderWall& GetWall() const { return Wall; }
	const FSpiderZip& GetZip() const { return Zip; }
	const TArray<FSpiderZipPoint>& GetZipCandidates() const { return ZipCandidates; }
	const FSpiderZipPoint* GetZipTarget() const { return ZipBest >= 0 && ZipBest < ZipCandidates.Num() ? &ZipCandidates[ZipBest] : nullptr; }
	bool IsPerched() const { return bPerched && IsMovingOnGround(); }
	float GetPerchTime() const { return PerchT; }
	int32 GetChain() const { return Chain; }
	float GetTimeSinceRelease() const { return SinceRelease; }
	float GetWallLaunchT() const { return WallLaunchT; }   // time since a wall-run launch (s)
	bool IsWallLaunchRight() const { return bLaunchRight; }
	float GetHeightAboveFloorM() const;

	// timers, ground / air web logic; called from the character's Tick before movement
	void TickSpider(float DeltaTime);
	void ReleaseSwing(bool bJump);

	bool TryStartZip();
	bool TryStartWall(const FHitResult& WallHit, bool bRun);
	void LeaveWall();
	bool ClimbRoundOverhang();
	bool ClearPath(const FVector& ToCm) const;

	virtual float GetMaxSpeed() const override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// called at the end of this component's tick, after the capsule moved this frame: the owner places the mesh / camera
	// here (its own Tick runs BEFORE the movement, so anything placed there trailed the capsule by a frame -> swing judder)
	TFunction<void(float)> OnPostMove;

protected:
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;
	virtual void PhysFalling(float DeltaTime, int32 Iterations) override;   // traversal.js stepAir at 120 Hz

private:
	bool TryStartSwing();
	void StartSwing(const FVector& AnchorCm, bool bLow, const FVector& Fwd, const FVector* Turn, float HorizSpeed);
	bool StepSwing(float H);
	bool StepAir(float H, float& Remaining, int32 Iterations);
	void RopeWrap(float H);
	void Corridor(float H, FVector& V);
	bool WideWall(const FVector& N, const FVector& PointM) const;
	bool FacadeContact(const FHitResult& Swept, FVector& OutN);
	bool StepWall(float H);
	bool StepZip(float H);
	bool StepWallZip(float H);
	void UpdateZipTargets(float DeltaTime, bool bFull = false);
	bool PerchPointFromHit(const FHitResult& Hit, FSpiderZipPoint& Out) const;
	bool FindStand(FSpiderZipPoint& P) const;
	bool Fits(const FVector& CentreCm) const;     // the capsule fits here (no overlap with the city)
	bool Supported(const FVector& CentreCm) const;   // something to stand on under the capsule (a body-wide sweep down)
	bool SweepTo(const FVector& CentreCm, FHitResult& Hit);   // move with collision; false when blocked
	void StartPointZip(const FSpiderZipPoint& T);
	void ZipCurve();
	bool ZipClear() const;
	FVector ZipBez(float E) const;
	float ZipDist(float Tau) const;
	float ZipArcE(float D) const;
	void ArriveZip();
	void AnchorLaunch(const FVector& TravelV);
	void PointLaunch();
	void WebDash();
	float FacadeAvoid(float H, const FVector& P, const FVector& V);
	bool FindAnchor(const FVector& P, const FVector& Fwd, const FVector* Turn, float Speed, float FloorM, FVector& OutCm, bool& bOutLow) const;
	bool ConeRays(const FVector& P, const FVector& Fwd, FVector& OutCm) const;
	FVector TravelDir() const;

	// helpers (metres)
	FVector PosM() const;
	float HalfM() const;
	float FeetM() const { return PosM().Z - HalfM(); }
	float FloorAtM(float X, float Y, float FromZ) const;
	bool RayM(const FVector& From, const FVector& Dir, float Len, FHitResult& Hit) const;
	float VMaxC() const;
	void CapSpeed(FVector& V, float Max) const;
	float SwingAngle(const FVector& P) const;

	FSpiderSwing Swing;
	FSpiderWall Wall;
	FSpiderZip Zip;

	int32 Chain = 0;
	float SinceSwing = 99.f, SinceRelease = 99.f;
	float SwingCooldown = 0.f, SearchT = 0.f, AirT = 0.f;
	float WallCooldown = 0.f, ZipCooldown = 0.f;
	float WallLaunchT = 99.f;
	bool bPushingIntoWall = false;   // TryStartWall: the stick pushes into this wall (a deliberate cling, not a run)
	bool bLaunchRight = false;
	float AvoidT = 0.f, AvoidRate = 0.f, AvoidRateS = 0.f;   // the probes refresh at ~20 Hz; the S values blend per substep
	bool bJumpRelHold = false, bGroundSwing = false;
	float RelT = 99.f, NoAnchorT = 0.f, CorrT = 0.f;   // air: time since a web release, time without an anchor, corridor probe timer
	FVector CorrPush = FVector::ZeroVector, CorrPushS = FVector::ZeroVector;
	bool bDive = false, bGliding = false;
	FVector StuckRef = FVector::ZeroVector;   // stuck watchdog: where he was when the 0.75 s window started (m)
	float StuckT = 0.f;

	TArray<FSpiderZipPoint> ZipCandidates;
	TArray<FSpiderZipPoint> ZipPending;   // the sweep in progress (one pitch row per scan step)
	int32 ZipRow = 0;
	int32 ZipBest = -1;
	float ZipScanT = 0.f;
	float GroundZ = -1000.f;    // street level (m) for the zip points' 3 m minimum
	bool bPerched = false;      // standing on a zip perch (Space = point launch) until he walks off
	float PerchT = 0.f;
	FVector PerchNormal = FVector::ForwardVector;
};
