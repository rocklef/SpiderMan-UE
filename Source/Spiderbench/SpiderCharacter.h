#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "SpiderAnimInstance.h"
#include "SpiderTelemetry.h"
#include "SpiderCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class USplineMeshComponent;
class UStaticMeshComponent;
class UInputAction;
class UInputMappingContext;
class UAnimSequence;
class USpiderMovementComponent;

UCLASS()
class SPIDERBENCH_API ASpiderCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ASpiderCharacter(const FObjectInitializer& ObjectInitializer);
	FVector WebHand(bool bRight = true) const { return HandLocation(bRight); }   // where fight webs leave from

	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	USpiderMovementComponent* GetSpiderMovement() const;
	// the boss fight (BruteFight.h): a combat pose held for Hold seconds (clip path under /Game/Character/Animation),
	// camera trauma, and the test pilot's stick
	void PlayCombat(const TCHAR* Path, float Hold, float Rate = 1.f, bool bLoop = false);
	void AddShake(float Trauma) { ShakeTrauma = FMath::Min(1.5f, ShakeTrauma + Trauma); }
	FVector2D FightMove = FVector2D::ZeroVector;
	bool bFightMove = false;
	bool bInFight = false;            // the boss fight is on: wider camera that frames Rhino, guard stance at rest
	FVector FightFocus = FVector::ZeroVector;

	// content folder the imported Spider-Man glTF (skeletal mesh + animation clips) lives in
	UPROPERTY(EditAnywhere, Category = "Spider")
	FString CharacterContentPath = TEXT("/Game/Characters/Spiderman");

	// rotation between the imported mesh's forward and the actor's +X
	UPROPERTY(EditAnywhere, Category = "Spider")
	float MeshYawOffset = -90.f;

	UPROPERTY(EditAnywhere, Category = "Spider")
	float MeshScale = 1.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	FSpiderTelemetry Telemetry;

	void OnMove(const FInputActionValue& Value);
	void OnMoveStop(const FInputActionValue& Value);
	void OnLook(const FInputActionValue& Value);
	void OnJumpStart(const FInputActionValue& Value);
	void OnJumpStop(const FInputActionValue& Value);
	void OnSwingStart(const FInputActionValue& Value);
	void OnSwingStop(const FInputActionValue& Value);
	void OnZipStart(const FInputActionValue& Value);

	void BuildInput();
	void LoadCharacterAssets();
	void UpdateWeb(float DeltaTime);
	void PostMoveUpdate(float DeltaTime);   // mesh / camera / anim, run by the movement component after it moved
	uint64 PostMoveFrame = 0;
	void UpdateBody(float DeltaTime);
	void UpdateCamera(float DeltaTime);
	void UpdateAnimation(float DeltaTime);
	void PlayClip(FName Name, bool bLoop, float Rate = 1.f, float Blend = 0.2f, float Start = 0.f);
	UAnimSequence* Clip(FName Name) const;
	void UpdateSwingPose(float DeltaTime);
	void UpdateBodyRig(float DeltaTime);
	void PickSwingStyle();
	FVector HandLocation(bool bRight) const;
	void TickAutoSwing(float DeltaTime);

	// per-swing body style (animator.js pickSwingStyle): weighted random, never twice in a row
	enum class ESwingStyle : uint8 { Classic, Tuck, Corkscrew, Superman, Reach, Kick };

	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> CameraBoom;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> FollowCamera;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USplineMeshComponent> WebLine;       // the web strands (spline meshes: curved,
	UPROPERTY(VisibleAnywhere) TObjectPtr<USplineMeshComponent> WebLineLeft;   // a little slack sag, M_Web fibre material)
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Placeholder;
	// the glTF imports as three skinned meshes on one skeleton (suit, eye lenses, web-line overlay); the extra two follow the body's pose
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<USkeletalMeshComponent>> Followers;

	UPROPERTY() TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY() TObjectPtr<UInputAction> MoveAction;
	UPROPERTY() TObjectPtr<UInputAction> LookAction;
	UPROPERTY() TObjectPtr<UInputAction> JumpAction;
	UPROPERTY() TObjectPtr<UInputAction> SwingAction;
	UPROPERTY() TObjectPtr<UInputAction> ZipAction;
	UPROPERTY() TObjectPtr<UInputAction> AttackAction;
	UPROPERTY() TObjectPtr<UInputAction> WebStrikeAction;
	UPROPERTY() TObjectPtr<UInputAction> DodgeAction;
	UPROPERTY() TObjectPtr<UInputAction> BossAction;
	void OnAttack(const FInputActionValue& Value);
	void OnWebStrike(const FInputActionValue& Value);
	void OnDodge(const FInputActionValue& Value);
	void OnBoss(const FInputActionValue& Value);
	FName CombatClip = NAME_None;
	float CombatT = 0.f, CombatRate = 1.f, ShakeTrauma = 0.f;
	bool bCombatLoop = false;

	UPROPERTY() TMap<FName, TObjectPtr<UAnimSequence>> Clips;

	FVector2D MoveAxis = FVector2D::ZeroVector;
	FQuat BodyQuat = FQuat::Identity;      // smoothed base orientation (web lean / dive pitch)
	FName CurrentClip = NAME_None;
	FName ReleaseTrick = NAME_None, LastTrick = NAME_None;
	float WebOut = 0.f;          // 0..1 web shoot-out progress
	float ClipT = 0.f;

	// swing pose state
	ESwingStyle Style = ESwingStyle::Classic, LastStyle = ESwingStyle::Classic;
	float StyleT = 0.f, StyleW = 0.f, StyleSide = 1.f;
	float SwingPh = 0.f, SwingFwd = 1.f, PrevAngle = 0.f, TwoW = 0.f, Bank = 0.f;
	// body / camera dynamics
	float VelYawPrev = 0.f, YawRate = 0.f, BodyBank = 0.f;
	float LookIdleT = 99.f, FovKick = 0.f, CamRoll = 0.f, PrevPhase = 0.f;
	// web snap-back after a release
	float RetractT = 99.f;
	FVector RetractAnchor = FVector::ZeroVector;
	bool bRetractRight = true;
	// procedural body layer + Physics Control tone, smoothed and handed to the anim instance each frame
	FSpiderProcedural RigProc;
	FSpiderPhysicsTone RigTone;
	float RigPhysics = 0.f;
	FVector PrevVel = FVector::ZeroVector;
	float AccFwd = 0.f;
	// Epic mocap (Game Animation Sample) ground set: jumps, landings
	bool bGasp = false;
	FName JumpClip = NAME_None, LandClip = NAME_None;
	float JumpT = 0.f, LandHold = 0.f, AirMinVz = 0.f;
	bool bWasSwinging = false;
	bool bWasFalling = false;
	bool bWasOnWall = false;
	bool bWasZipping = false;
	float LandT = 99.f;
	// wall climb limb cycle (animator.js climbPose)
	float ClimbPh = 0.f, ClimbMoveW = 0.f, ClimbTime = 0.f;
	// wall run frame (animator.js wallRun): heading along the wall, feet-pivot weight
	FVector WrHead = FVector::UpVector, LastWallN = FVector::ForwardVector;
	float WallRunW = 0.f, WallRunTarget = 0.f;
	FVector BodyPush = FVector::ZeroVector;   // mesh offset that keeps the limbs out of facades (UpdateBody)
	TArray<FName> PushBones;
	float ZipTestT = 0.f;
	// the Mixamo suit (/Game/Characters/MX): only its own takes, no procedural layer
	bool bPureMixamo = false;
	bool bTraversal = false;     // the traversal project's model + its own clips (/Game/Character)
	void UpdateMixamoAnimation(float DeltaTime);
	void UpdateTraversalAnimation(float DeltaTime);
	float MxAirT = 0.f, MxMinVz = 0.f, MxLandT = 99.f, MxLandStart = 0.f, MxSwingT = 0.f, MxSwingEntryEnd = 0.f, MxTierT = 0.f;
	bool MxJumped = false;
	float MxSwingPh = 0.f;
	float MxGroundT = 0.f;
	FName MxFlip = NAME_None, MxLastFlip = NAME_None;   // release flip playing / the last one (never twice in a row)       // time since he last stood on the ground       // smoothed swing phase that scrubs the swing cycle
	int32 MxLadder = 0;      // this swing's pose ladder: 0 two-handed, 1 one-handed spin on the web hand, 2 the kick
	bool MxKickRight = true;
	bool MxLeap = false;     // this air time began with a point / anchor launch (the leap pose on the rise)
	int32 MxCrawlDir = -1, MxLastCrawlDir = 0;   // wall crawl direction sector (0 = up the wall, clockwise in 45 deg steps)
	float MxCrawlDirT = 0.f;
	bool MxPullEntry = false;                    // this swing starts with the web pull / web shot move instead of the plain grab
	FName MxZipFly = NAME_None;                  // this zip's flight clip (straight, twirl, swirls)
	FName MxFlailClip = NAME_None;               // the flail after a plain release
	FName MxSpinClip = NAME_None; float MxSpinAt = 0.f;   // a mid-air spin / swirl this air time, and when it starts (s into the air)
	bool MxFlail = false;    // this air time began with a release and no trick (arms flail for a moment)
	int32 MxTier = 0;   // ground loco: 0 idle, 1 walk, 2 jog, 3 sprint (hysteresis + minimum hold)
	FName MxLandClip = NAME_None, MxSwingEntry = NAME_None;
	bool bAutoZipOnly = false;
	bool bAutoSwing = false;
	FName AutoClip = NAME_None;
	float AutoLogT = 0.f, AutoT = 0.f, AutoHeading = 0.f;
	int32 AutoFrames = 0;
};
