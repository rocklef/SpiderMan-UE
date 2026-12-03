// Native anim instance (no Anim Blueprint). Its graph, built in C++:
//   clip layers (crossfades + weighted arc poses) -> procedural body layer -> Physics Control (Rigid Body With Control)
// The clip layer is what the animators made; the procedural layer bends it to the swing (web arm on the line, legs
// through the arc, spine wind, free-arm reach); Physics Control then simulates the limbs on springs toward that pose,
// so momentum shows: legs trail and whip, arms flail on release, the body jolts when the web catches.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimNodeSpaceConversions.h"
#include "AnimNode_RigidBodyWithControl.h"
#include "SpiderAnimInstance.generated.h"

class UAnimSequence;

struct FSpiderAnimExtra
{
	TObjectPtr<UAnimSequence> Seq = nullptr;
	float Weight = 0.f;
	float FixedTime = -1.f;   // < 0: sample at the layer's clock
};

struct FSpiderAnimLayer
{
	TObjectPtr<UAnimSequence> Seq = nullptr;
	float Time = 0.f, Rate = 1.f, Weight = 0.f, BlendTime = 0.2f;
	bool bLoop = true;
	bool bLoco = false;        // the phase-locked walk / jog / run / sprint blend instead of Seq
	TArray<FSpiderAnimExtra> Extras;
};

// one clip of the locomotion blend; Phase0 (left-foot touchdown) and natural speed are measured from the clip itself
struct FSpiderLocoClip
{
	TObjectPtr<UAnimSequence> Seq = nullptr;
	float Threshold = 0.f;     // m/s at which this clip is fully blended in
	float Dur = 1.f, Phase0 = 0.f, VNat = 0.f;
	bool bMeta = false;
};

// Procedural layer inputs, written on the game thread every frame. Angles in radians; directions in component space.
struct FSpiderProcedural
{
	float HipFlex = 0.f;       // + knees toward the chest, - legs trailing behind
	float KneeBend = 0.f;      // + bends both knees
	float LegSplit = 0.f;      // + left leg forward / right leg back (stride)
	float SpineTwist = 0.f;    // about the body's up axis
	float SpineArch = 0.f;     // + chest back (the strand under load)
	float SpineLean = 0.f;     // + chest forward (running lean); the head counters it to stay level
	float FistL = 0.f, FistR = 0.f;   // 0 open hand .. 1 closed fist
	float WebAim = 0.f;        // 0..1: web arm straightened along the strand
	bool bWebRight = true;
	FVector WebDir = FVector::ZeroVector;
	float ReachAim = 0.f;      // 0..1: free arm thrown toward ReachDir
	FVector ReachDir = FVector::ZeroVector;
	// wall climb (animator.js climbPose): weight, limb-cycle phase 0..1, stride (m), wall plane distance in front of the
	// component origin (cm), how much the limbs cycle (0 still .. 1 climbing), a clock for the breathing
	float ClimbW = 0.f, ClimbPhase = 0.f, ClimbStride = 0.7f, ClimbWall = 37.f, ClimbMove = 0.f, ClimbTime = 0.f;
	// crouch (perch): feet brought in under the body, knees forward instead of splayed (0..1)
	float KneesIn = 0.f;
	// the Mixamo suit: its own takes exactly as authored — no procedural edits at all (only the run's root drift is held in
	// place, since the game moves the character)
	bool bRaw = false;
	bool bGroundFeet = false;   // with bRaw: straighten turned-out standing feet (only while on the ground)
	bool bLockHips = true;      // with bRaw: hold the hips' horizontal travel at the rest spot (clips authored with travel)
};

// Physics Control strength multipliers per limb (1 = the default limb strength)
struct FSpiderPhysicsTone
{
	float Spine = 3.f, Head = 3.f, ArmL = 3.f, ArmR = 3.f, LegL = 3.f, LegR = 3.f;
};

struct FSpiderPoseNode : public FAnimNode_Base
{
	virtual void Evaluate_AnyThread(FPoseContext& Output) override;
};

struct FSpiderAnimProxy : public FAnimInstanceProxy
{
	FSpiderAnimProxy() { Construct(); }
	explicit FSpiderAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) { Construct(); }

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual FAnimNode_Base* GetCustomRootNode() override { return &ToLocal; }
	virtual void GetCustomNodes(TArray<FAnimNode_Base*>& OutNodes) override
	{
		OutNodes.Append({ &ToLocal, &Physics, &ToComponent, &Source });
	}

	void EvaluateLayers(FPoseContext& Out) const;
	void ApplyProcedural(FCompactPose& Pose);

	TArray<FSpiderAnimLayer> Layers;
	FSpiderProcedural Proc;
	mutable TArray<FSpiderLocoClip> Loco;   // metas filled lazily on the worker thread
	float LocoSpeed = 0.f, LocoPhase = 0.f;

	FSpiderPoseNode Source;
	FAnimNode_ConvertLocalToComponentSpace ToComponent;
	FAnimNode_RigidBodyWithControl Physics;
	FAnimNode_ConvertComponentToLocalSpace ToLocal;

private:
	void Construct();
	void EvaluateLayer(const FSpiderAnimLayer& L, FPoseContext& Out) const;
	void EvaluateLoco(FPoseContext& Out) const;
	void MeasureLocoClip(FSpiderLocoClip& C, const FPoseContext& Template) const;
	void Curl(FCompactPose& Pose, bool bRight, float Amount);
	void Climb(FCompactPose& Pose);
	void TuckKnees(FCompactPose& Pose);
	void Helpers(FCompactPose& Pose);
	// body axes in component space, from the reference pose (the mesh faces +Y)
	bool bAxes = false;
	bool bLevelShoulders = false;   // the Brand New Day (Mixamo) suit: clavicles back to its rest angle, arms kept
	FVector Up = FVector::UpVector, Fwd = FVector(0, 1, 0), Right = FVector(-1, 0, 0);
};

UCLASS(Transient, NotBlueprintable)
class SPIDERBENCH_API USpiderAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	// fade to Seq over BlendTime; a request for the clip already on top only updates its rate
	void Play(UAnimSequence* Seq, bool bLoop, float Rate, float BlendTime, float StartTime = 0.f);
	// weighted clips mixed over the playing layer (replaces last frame's set)
	void SetExtras(const TArray<FSpiderAnimExtra>& Extras);
	// scrub the top clip to T seconds (a clip sampled by a gameplay value, e.g. the swing cycle by the swing phase)
	void SetTime(float T) { if (Layers.Num() && !Layers.Last().bLoco) Layers.Last().Time = T; }
	UAnimSequence* GetCurrent() const { return Layers.Num() ? Layers.Last().Seq.Get() : nullptr; }
	// fade to the locomotion blend (driven by LocoSpeed); a no-op while it is already on top
	void PlayLoco(float BlendTime);
	bool IsLocoOnTop() const { return Layers.Num() && Layers.Last().bLoco; }
	void SetLocoClips(const TArray<FSpiderLocoClip>& Clips) { LocoClips = Clips; bLocoDirty = true; }

	TArray<FSpiderLocoClip> LocoClips;
	bool bLocoDirty = false;
	float LocoSpeed = 0.f;     // m/s, horizontal

	TArray<FSpiderAnimLayer> Layers;   // oldest first; the last one is fading in / playing
	FSpiderProcedural Proc;
	FSpiderPhysicsTone Tone;
	bool bPhysics = true;
	float PhysicsAlpha = 0.f;   // 0..1 weight of the limb simulation (faded in off the ground, out on landing)

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSpiderAnimProxy(this); }
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override { delete InProxy; }
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
};
