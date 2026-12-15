// The boss fight: Rhino, using the imported Rhino Skeletal Mesh and its native animation set.
//   ABruteFight   the director: Rhino drops into the city and rampages (cars thrown, street furniture smashed, people
//                 running), Spider-Man's heroic entry (slow motion, title card), five rounds across five city locations
//                 (the street, a chase down an avenue, the rooftops, the final stand), slow motion on big hits, the HUD
//   ABruteBoss    punches, an overhead ground slam, the shoulder charge (he crashes into walls and is left dazed), lifts
//                 cars and throws them, leaps across the city between rounds
//   AFlungProp    a car, a lamp post or a chunk of debris in flight: its own ballistic tumble with sphere sweeps against
//                 the city (no physics asset needed), settles flat on a face
// Rhino's imported mesh is scaled from 1.38 m to 2.9 m; his imported clips drive the fight animations.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "BruteFight.generated.h"

class UAnimSequence;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class ASpiderCharacter;
class ACityLife;
class AStreetProps;
class ABruteFight;

// ------------------------------------------------------------------ a crossfading clip player for the boss
struct FBruteLayer { TObjectPtr<UAnimSequence> Seq = nullptr; float Time = 0.f, Rate = 1.f, Weight = 0.f, Blend = 0.2f; bool bLoop = true; };

struct FBrutePoseNode : public FAnimNode_Base { virtual void Evaluate_AnyThread(FPoseContext& Output) override; };

struct FBruteAnimProxy : public FAnimInstanceProxy
{
	FBruteAnimProxy() {}
	explicit FBruteAnimProxy(UAnimInstance* I) : FAnimInstanceProxy(I) {}
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual FAnimNode_Base* GetCustomRootNode() override { return &Node; }
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& OutNodes) override { OutNodes.Add(&Node); }
	TArray<FBruteLayer> Layers;
	FBrutePoseNode Node;
};

UCLASS(Transient, NotBlueprintable)
class SPIDERBENCH_API UBruteAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
public:
	void Play(UAnimSequence* Seq, bool bLoop, float Rate, float Blend, float Start = 0.f, bool bRestart = false);
	TArray<FBruteLayer> Layers;
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FBruteAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
};

// ------------------------------------------------------------------ anything flying
UCLASS()
class SPIDERBENCH_API AFlungProp : public AActor
{
	GENERATED_BODY()
public:
	AFlungProp();
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	// parts share one transform (a car's body, glass, brakes and wheels are modelled in car space)
	void Init(ABruteFight* InFight, const TArray<UStaticMesh*>& Meshes, const TArray<TArray<UMaterialInterface*>>& Mats, const FTransform& T, bool bIsCar);
	void InitDebris(ABruteFight* InFight, UStaticMesh* Cube, UMaterialInterface* Mat, const FVector& P, float Size, const FVector& Vel);
	FVector Centre() const { return GetActorLocation() + GetActorQuat().RotateVector(LocalCentre); }
	void SetCentre(const FVector& C, const FQuat& Q) { SetActorLocationAndRotation(C - Q.RotateVector(LocalCentre), Q); }
	void Throw(const FVector& Vel, float SpinDegS);

	FVector V = FVector::ZeroVector;
	FVector SpinAxis = FVector::RightVector;
	float Spin = 0.f;                  // deg/s
	FVector Extent = FVector(100.f);   // half size (cm, scaled, local axes)
	FVector LocalCentre = FVector::ZeroVector;   // box centre from the actor origin (cm, scaled, local axes)
	float Radius = 50.f;               // collision sphere
	int32 Thrower = 0;                   // 1 thrown by Rhino (hurts Spider-Man), 2 thrown by Spider-Man (hurts Rhino)
	bool bHeld = false, bRest = false, bCar = false, bDebris = false;
	float Life = 0.f, MaxLife = 30.f, RestT = 0.f, HeldT = 0.f;
private:
	TWeakObjectPtr<ABruteFight> Fight;
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Parts;
	FQuat RestQ = FQuat::Identity;
	float RestH = 50.f, RestZ = 0.f;
	FVector Scale0 = FVector::OneVector;
};

// ------------------------------------------------------------------ Rhino
class USplineMeshComponent;

UENUM()
enum class EBrute : uint8 { Idle, Drop, Rampage, Chase, Punch, Slam, ChargeWind, Charge, Skid, Stunned, Fetch, Lift, Hold, Throw, Stagger, Roar, Travel, LeapWind, Leap, Land, Taunt, Defeated };

UCLASS()
class SPIDERBENCH_API ABruteBoss : public ACharacter
{
	GENERATED_BODY()
public:
	ABruteBoss();
	virtual void Tick(float DeltaTime) override;
	virtual void Landed(const FHitResult& Hit) override;

	void Setup(ABruteFight* InFight);
	void Enter(EBrute S);
	EBrute GetState() const { return State; }
	bool IsStunImmune() const { return StunImmuneT > 0.f; }
	float StateTime() const { return T; }
	// damage from Spider-Man: the armour soaks light hits unless he is dazed; enough at once staggers him
	void TakeHit(float Damage, const FVector& Dir, bool bHeavy, bool bStun);
	void TravelTo(const FVector& P, bool bLeap);
	void FaceTowards(const FVector& P, float DegS, float Dt);
	FVector Chest() const { return GetActorLocation() + FVector(0, 0, 70.f); }
	FVector Head() const { return GetActorLocation() + FVector(0, 0, 150.f); }
	bool IsVulnerable() const { return State == EBrute::Stunned; }
	AFlungProp* GetHeld() const { return Held; }
	float ArmourK = 1.f;        // damage taken; goes up once his shoulder plate is torn off
	int32 PlateCracks = 0;      // web pulls on the shoulder plate while he is dazed
	float StunBonus = 0.f;      // added to the next daze (the divider crash, tangled legs)
	float WindExtra = 0.f;      // added to the next charge wind-up (the tutorial charge)
	bool IsAttacking() const;
	void DropHeld();

	float HP = 4800.f, MaxHP = 4800.f;
	float MinHP = 0.f;          // the director's floor until he reaches the next part of the city
	float Rage = 1.f;           // cooldown / wind-up scale per round (lower = faster)
	float SlowT = 0.f;          // webbed feet
	float FlashT = 0.f;         // armour flashes white when hit
	bool bFighting = false;
	FVector Home = FVector::ZeroVector;   // where he rampages
	int32 Hits = 0, Detours = 0, Grounded = 0;
	float BlockT = 0.f, DetourT = 0.f, FallT = 0.f; FVector DetourDir = FVector::ZeroVector;
	// ChoreoRoom rules (ChoreoRoom/UE_PORT_PLAN.md): attack budget and rest beats, stun resistance, contact-frame timing
	float StunResist = 0.f, Budget = 1.f;
	int32 String = 0, StringMax = 3;
	int32 Phase() const { return HP < MaxHP * 0.5f ? 2 : 1; }
	bool IsRecovering() const;   // the punishable tail of an attack, and the taunt
	bool bHitHigh = false;      // the last blow landed high: Hit_Head, else Hit_Chest
	void DrainBudget(float A) { Budget = FMath::Max(0.f, Budget - A); }
	int32 NPunch = 0, NSlam = 0, NCharge = 0, NThrow = 0, NLeap = 0, NTaunt = 0;
	float HelplessT = 0.f, FightT = 0.f;
	float StateSec[24] = {}, DistSec[4] = {};   // diagnostics: time per state while fighting; in Chase: near, mid, far, Spidey high
	int32 ThinkN = 0, ThinkIdle = 0;
	float AirT = 0.f;   // diagnostics: airborne outside a leap or the drop

private:
	void Anim(const TCHAR* Name, bool bLoop, float Rate = 1.f, float Blend = 0.2f, bool bRestart = false);
	float Len(const TCHAR* Name) const;
	void Think();
	void StepCharge(float Dt);
	void Trample(float Reach);   // cars and street furniture in front of him go flying
	void Move(const FVector& To, float Speed);
	void BuildArmour();
	void UpdateArmour();
	void Ballistic(const FVector& To, float Apex);
	void Next();   // back to what he was doing: chasing Spider-Man, rampaging, or on his way across the city

	struct FPlate { FName A, B; int32 Shape = 0; FVector Size = FVector(30.f); FVector Off = FVector::ZeroVector; int32 Mat = 0; };
	TArray<FPlate> PlateDef;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Plates;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PlateMats;
	TWeakObjectPtr<ABruteFight> Fight;
	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	UPROPERTY() TObjectPtr<AFlungProp> Held;
	EBrute State = EBrute::Idle;
	float T = 0.f, ThinkT = 0.f;
	float CdPunch = 0.f, CdSlam = 3.f, CdCharge = 4.f, CdThrow = 2.f;
	bool bStruck = false;        // this attack already landed / fired
	FVector ChargeDir = FVector::ForwardVector;
	FVector Target = FVector::ZeroVector, LastPos = FVector::ZeroVector, ThrowAt = FVector::ZeroVector;
	FVector CarSpot = FVector::ZeroVector;
	float StuckT = 0.f, Poise = 0.f, RampageT = 0.f, LeapT = 0.f;
	float StunImmuneT = 0.f, CloseT = 0.f, SinceThrow = 0.f; bool bForceThrow = false;   // no stun-lock; a throw after 20 s up close
	FVector RampageAim = FVector::ZeroVector;
	bool bTravelLeap = false, bTravelling = false, bJab = true;
	float Dur = 1.f, HitAt = 0.5f, TrampleT = 0.f, CarT = 0.f;
	float Wind = 0.f, ActiveEnd = 0.f, RecoverFrom = 99.f, StrikeRate = 1.f, CdLeap = 4.f;
	bool bWound = true, bChain = false, bQuake = false;
	void SetAttack(const TCHAR* Clip, float WindS, float Rate);
	FVector LiftFrom = FVector::ZeroVector;
	FName Cur = NAME_None;
};

// ------------------------------------------------------------------ the director
UENUM()
enum class EFightState : uint8 { Calm, Rampage, Entry, Fight, Travel, Down, Finale, Done };

UCLASS()
class SPIDERBENCH_API ABruteFight : public AActor
{
	GENERATED_BODY()
public:
	ABruteFight();
	virtual void Tick(float DeltaTime) override;
	static ABruteFight* Get() { return Instance.Get(); }

	// Spider-Man's buttons
	void PlayerAttack();
	void PlayerWeb();
	void PlayerDodge();
	void Summon();               // B: start now / rematch
	bool ChargeHitsDivider(const FVector& P);   // round 1: his charge runs into the concrete divider
	void DrawHUD(class AHUD* H, class UCanvas* C);

	// the boss's effects
	void HitPlayer(float Damage, const FVector& Push, const TCHAR* What);
	void Warn(float Lead);                       // spider-sense: something lands in Lead seconds
	void Shockwave(const FVector& P, float R, float Damage, bool bHurtsPlayer);
	void Smash(const FVector& P, float R, const FVector& Push, int32 MaxProps = 6);   // street furniture
	AFlungProp* FlingCar(const FVector& Near, float MaxD, const FVector& Vel, int32 Who);
	AFlungProp* TakeCar(const FVector& Near, float MaxD);   // lifted, not flying yet
	bool CarNear(const FVector& P, float MaxD, FVector& Out) const;
	bool RoadAhead(const FVector& P, const FVector& Dir, float Ahead, FVector& Out) const;
	float RoadDist(const FVector& P) const;
	int32 RoadOn = 0, RoadN = 0, RoadRampageOn = 0, RoadRampageN = 0, RoadFightOn = 0, RoadFightN = 0, RoadChargeOn = 0, RoadChargeN = 0;
	void Debris(const FVector& P, int32 N, float Speed);
	void Shake(const FVector& P, float Strength, float Range = 6000.f);
	void Slow(float Scale, float RealSeconds);
	float SlowedReal = 0.f;   // diagnostics: real seconds the world ran below 0.9 speed
	float FsSec[8] = {};   // diagnostics: fight-state time while the boss is fighting
	void Hitstop(int32 Frames);   // a frame-exact freeze, released at once (never the eased slow motion)
	void Banner(const FString& Title, const FString& Sub, float Seconds);
	void OnBossDamaged(float Damage);
	void OnArrived();            // he reached the next part of the city
	void OnLanded(bool bFirstDrop);

	ASpiderCharacter* Spidey() const;
	ABruteBoss* GetBoss() const { return Boss; }
	bool PlayerDodging() const { return DodgeT > 0.f; }
	float GroundZ(const FVector& P) const;
	EFightState GetFightState() const { return State; }

	UPROPERTY() TObjectPtr<ACityLife> Life;
	UPROPERTY() TObjectPtr<AStreetProps> Props;
	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
	UPROPERTY() TObjectPtr<UMaterialInterface> ShapeMat;
	UPROPERTY() TObjectPtr<UMaterialInterface> ArmourMat;   // /Game/Boss/M_BossArmour: Color, Metallic, Roughness, Glow
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DebrisMat;
	int32 DebrisAlive = 0;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	static TWeakObjectPtr<ABruteFight> Instance;
	void Go(EFightState S);
	void Begin();
	void PickArenas(const FVector& From);
	bool StreetNear(const FVector& Near, float MinD, float MaxD, bool bBig, FVector& Out) const;
	bool FindRoof(const FVector& Near, FVector& Out) const;
	void StartRound(int32 R);
	void Strike(float Damage, bool bHeavy);
	void Detach(ASpiderCharacter* S) const;
	void Cocoon(bool bFull = true);
	bool Seal();
	void ClearStrands();
	void Knock(const FVector& Push);
	void AutoPilot(float RealDt);
	void StepPlayer(float Dt);
	void StepProps(float Dt);
	void StepEntry(float Dt);
	void WebBeamTo(const FVector& To);
	void ThrowCaught();          // a caught car goes back at him
	void SetDownSafely();        // ... or comes down gently, clear of the crowd: a rescue and an opening
	void BuildDivider(const FVector& At, const FVector& Along);
	void ClearDivider();
	void PlaceStrand(USplineMeshComponent* M, const FVector& A, const FVector& B, float ThickCm) const;
	void Cleanup();
	bool CanSee(const FVector& P) const;

	UPROPERTY() TObjectPtr<ABruteBoss> Boss;
	UPROPERTY() TArray<TObjectPtr<AFlungProp>> Flying;
	UPROPERTY() TObjectPtr<USplineMeshComponent> WebBeam;
	UPROPERTY() TObjectPtr<USplineMeshComponent> TetherBeam;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Divider;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Strands;
	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> WebMat;
	EFightState State = EFightState::Calm;
	float T = 0.f, Clock = 0.f;
	float Delay = 20.f;
	TArray<FVector> Arenas;
	TArray<FString> ArenaName;
	TArray<bool> ArenaRoof;
	int32 Round = 0;            // 0..4: Midtown, avenue, rooftops, plaza, waterfront
	float PlayerHP = 100.f, LastHitT = -99.f;
	// player combat state
	int32 Combo = 0;
	float ComboT = 9.f, AttackCd = 0.f, WebCd = 0.f, DodgeCd = 0.f, DodgeT = 0.f, LungeT = 0.f, DiveT = 0.f;
	float SenseT = 0.f, SenseLead = 0.f, FocusT = 0.f, HitFlash = 0.f, PerfectT = 0.f;
	bool bLungeHit = false;
	TWeakObjectPtr<AFlungProp> Caught;
	float CatchT = 0.f;
	float BeamT = 0.f;
	FVector BeamTo = FVector::ZeroVector;
	// presentation
	FString BTitle, BSub;
	float BannerT = 0.f, BannerDur = 0.f, Letterbox = 0.f, LetterboxWant = 0.f, HintT = 0.f;
	float SlowScale = 1.f, SlowLeft = 0.f, CurDilation = 1.f, FreezeLeft = 0.f;
	float BossBarTrail = 1.f;
	FString Hint;
	// the entry
	FVector EntryFrom = FVector::ZeroVector, EntryLand = FVector::ZeroVector;
	float EntryT = 0.f, EntryDur = 1.3f;
	bool bEntryLanded = false, bEntryCar = false;
	float SealCd = 0.f;
	bool bSensed = false, bSealed = false;   // story beats: spider-sense fired; Rhino webbed down mid-fight
	TWeakObjectPtr<AFlungProp> EntryLamp;
	FVector LampRest = FVector::ZeroVector;
	// round 1 and the web moves
	FVector DividerAt = FVector::ZeroVector, DividerDir = FVector::ForwardVector;
	bool bDividerUp = false, bCounter = false;
	int32 Tutorial = 0;          // 1 dodge the charge, 2 web strike him, 3 combo, 4 catch a car, 5 done
	TWeakObjectPtr<AFlungProp> TetherA, TetherB;
	float TetherT = 0.f, CounterT = 0.f, LegWebT = 0.f;
	int32 LegWebs = 0, Rescues = 0, Tethers = 0, Counters = 0, Trips = 0, DividersBroken = 0;
	EFightState BeforeDown = EFightState::Fight;
	// test pilot (-BossTest) and stationary Rhino-only presentation shot
	bool bTest = false, bShowcase = false;
	float ShotEvery = 0.f, QuitAfter = 0.f, LogT = 0.f, RealClock = 0.f, PilotT = 0.f;
	int32 ShotN = 0;
	int32 PlayerHits = 0, BossHitsOnPlayer = 0, Dodges = 0, Perfects = 0, Catches = 0, CarsThrown = 0, PropsSmashed = 0, Downs = 0;
	float FpsSum = 0.f; int32 FpsN = 0; float FpsMin = 999.f;
	double GameMs = 0.0, RenderMs = 0.0, GpuMs = 0.0; int32 MsN = 0, Hitches = 0;   // -BossTest perf log
	TArray<FString> Reached;
	friend class ABruteBoss;
};
