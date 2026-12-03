#include "SpiderAnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "TwoBoneIK.h"
#include "SpiderBones.h"

// ------------------------------------------------------------------ game thread: clip layers
void USpiderAnimInstance::Play(UAnimSequence* Seq, bool bLoop, float Rate, float BlendTime, float StartTime)
{
	if (!Seq) return;
	if (Layers.Num() && !Layers.Last().bLoco && Layers.Last().Seq == Seq) { Layers.Last().Rate = Rate; Layers.Last().bLoop = bLoop; return; }
	FSpiderAnimLayer L;
	L.Seq = Seq; L.bLoop = bLoop; L.Rate = Rate; L.Time = StartTime;
	L.BlendTime = FMath::Max(BlendTime, 0.f);
	L.Weight = (Layers.Num() == 0 || L.BlendTime <= 0.f) ? 1.f : 0.f;
	Layers.Add(L);
	while (Layers.Num() > 4) Layers.RemoveAt(0);
}

void USpiderAnimInstance::PlayLoco(float BlendTime)
{
	if (IsLocoOnTop()) return;
	FSpiderAnimLayer L;
	L.bLoco = true;
	L.BlendTime = FMath::Max(BlendTime, 0.f);
	L.Weight = (Layers.Num() == 0 || L.BlendTime <= 0.f) ? 1.f : 0.f;
	Layers.Add(L);
	while (Layers.Num() > 4) Layers.RemoveAt(0);
}

void USpiderAnimInstance::SetExtras(const TArray<FSpiderAnimExtra>& Extras)
{
	if (Layers.Num()) Layers.Last().Extras = Extras;
}

void USpiderAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	for (FSpiderAnimLayer& L : Layers)
	{
		const float Len = L.Seq ? L.Seq->GetPlayLength() : 0.f;
		L.Time += DeltaSeconds * L.Rate;
		if (Len > 0.f && !L.bLoop) L.Time = FMath::Clamp(L.Time, 0.f, Len);
	}
	if (Layers.Num())
	{
		FSpiderAnimLayer& Top = Layers.Last();
		Top.Weight = Top.BlendTime > 0.f ? FMath::Min(1.f, Top.Weight + DeltaSeconds / Top.BlendTime) : 1.f;
		if (Top.Weight >= 1.f && Layers.Num() > 1) Layers.RemoveAt(0, Layers.Num() - 1);   // fully covered: drop the rest
	}
}

// ------------------------------------------------------------------ proxy: graph + Physics Control setup
void FSpiderAnimProxy::Construct()
{
	ToComponent.LocalPose.SetLinkNode(&Source);
	Physics.ComponentPose.SetLinkNode(&ToComponent);
	ToLocal.ComponentPose.SetLinkNode(&Physics);

	// simulate relative to the body, feeding in a clamped share of its world motion: at 50-80 m/s a world-space
	// sim would tear the limbs off; this way the swing's accelerations and spins still swing them about
	Physics.SimulationSpace = ESimulationSpace::ComponentSpace;
	// on the ground the node is faded out (Alpha 0) and stops evaluating; when he takes off again the sim restarts
	// from the current animated pose instead of from wherever the limbs were left
	Physics.EvaluationResetTime = 0.15f;
	Physics.bEnableWorldGeometry = false;
	FSimSpaceSettings& S = Physics.SimSpaceSettings;
	S.WorldAlpha = 0.2f;
	S.VelocityScaleZ = 1.f;
	S.DampingAlpha = 0.f;
	S.MaxLinearVelocity = 1500.f;
	S.MaxAngularVelocity = 8.f;
	S.MaxLinearAcceleration = 900.f;    // ~0.9 g of apparent load: enough to swing the limbs, not drag the pose down
	S.MaxAngularAcceleration = 80.f;

	// limbs (the first limb to reach a bone claims it, so the spine comes last and picks up the pelvis)
	Physics.bEnableControls = true;
	Physics.bEnableCharacterSetupData = true;
	FPhysicsControlCharacterSetupData& Setup = Physics.CharacterSetupData;
	auto Limb = [&Setup](const TCHAR* Name, const TCHAR* Start, bool bWithParent)
	{
		FPhysicsControlLimbSetupData L;
		L.LimbName = Name; L.StartBone = Start; L.bIncludeParentBone = bWithParent;
		L.bCreateWorldSpaceControls = false;
		Setup.LimbSetupData.Add(L);
	};
	Limb(TEXT("ArmLeft"), TEXT("shoulder_L"), false);
	Limb(TEXT("ArmRight"), TEXT("shoulder_R"), false);
	Limb(TEXT("Head"), TEXT("neck"), false);
	Limb(TEXT("LegLeft"), TEXT("thigh_L"), false);
	Limb(TEXT("LegRight"), TEXT("thigh_R"), false);
	Limb(TEXT("Spine"), TEXT("spine"), true);
	Setup.DefaultWorldSpaceControlData.bEnabled = false;
	FPhysicsControlData& Joint = Setup.DefaultParentSpaceControlData;   // strength = spring frequency (Hz)
	Joint.bEnabled = true;
	Joint.AngularStrength = 3.f; Joint.AngularDampingRatio = 0.7f;
	Joint.LinearStrength = 3.f; Joint.LinearDampingRatio = 1.f;
	Setup.DefaultBodyModifierData.MovementType = EPhysicsMovementType::Simulated;
	Setup.DefaultBodyModifierData.CollisionType = ECollisionEnabled::NoCollision;
	// no gravity in the limb sim: the animation already carries the weight; the sim only adds momentum (lag, whip, flail)
	// on top, and a quarter of the animated pose is kept so the clip's shape always reads
	Setup.DefaultBodyModifierData.GravityMultiplier = 0.f;
	Setup.DefaultBodyModifierData.PhysicsBlendWeight = 0.6f;
	// the pelvis, spine, neck and head follow the animation exactly (a simulated torso folds and wobbles under the
	// swing's loads); only the arms and legs swing on springs from that rigid core
	FPhysicsControlModifierSparseData Core;
	Core.MovementType = EPhysicsMovementType::Kinematic;
	Core.CollisionType = ECollisionEnabled::NoCollision;
	Core.GravityMultiplier = 0.f;
	for (const TCHAR* Set : { TEXT("hips"), TEXT("Spine"), TEXT("Head") })
		Physics.InitialControlAndBodyModifierUpdates.ModifierParameters.Emplace(Set, Core);
}

void FSpiderAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	USpiderAnimInstance* AI = CastChecked<USpiderAnimInstance>(InAnimInstance);
	Layers = AI->Layers;
	Proc = AI->Proc;
	if (AI->bLocoDirty) { Loco = AI->LocoClips; AI->bLocoDirty = false; }
	LocoSpeed = AI->LocoSpeed;
	// locomotion cadence (animator.js locoPose): the phase runs at the clips' natural cycle rate scaled by
	// speed / natural speed, so the planted foot moves back at the body's speed
	if (Loco.Num())
	{
		int32 I = 0;
		while (I < Loco.Num() - 2 && LocoSpeed > Loco[I + 1].Threshold) ++I;
		const FSpiderLocoClip& A0 = Loco[I];
		const FSpiderLocoClip& A1 = Loco[FMath::Min(I + 1, Loco.Num() - 1)];
		const float W = &A0 == &A1 ? 0.f : FMath::SmoothStep(0.f, 1.f, (LocoSpeed - A0.Threshold) / FMath::Max(A1.Threshold - A0.Threshold, 0.01f));
		const float VN = FMath::Lerp(A0.bMeta ? A0.VNat : A0.Threshold, A1.bMeta ? A1.VNat : A1.Threshold, W);
		const float FN = FMath::Lerp(1.f / FMath::Max(A0.Dur, 0.1f), 1.f / FMath::Max(A1.Dur, 0.1f), W);
		const float Rate = FMath::Clamp(LocoSpeed / FMath::Max(VN, 0.3f), 0.6f, 1.7f);
		LocoPhase = FMath::Frac(LocoPhase + FN * Rate * DeltaSeconds);
	}
	Physics.Alpha = AI->bPhysics ? FMath::Clamp(AI->PhysicsAlpha, 0.f, 1.f) : 0.f;
	// per-limb tone for this frame (multiplies the default joint strength)
	auto Tone = [](float K)
	{
		FPhysicsControlSparseMultiplier X;
		X.AngularStrengthMultiplier = K;
		X.LinearStrengthMultiplier = FVector(K);
		return X;
	};
	TArray<FPhysicsControlNamedControlMultiplierParameters>& C = Physics.ControlAndModifierParameters.ControlMultiplierParameters;
	C.Reset();
	C.Emplace(TEXT("ParentSpace_Spine"), Tone(AI->Tone.Spine));
	C.Emplace(TEXT("ParentSpace_Head"), Tone(AI->Tone.Head));
	C.Emplace(TEXT("ParentSpace_ArmLeft"), Tone(AI->Tone.ArmL));
	C.Emplace(TEXT("ParentSpace_ArmRight"), Tone(AI->Tone.ArmR));
	C.Emplace(TEXT("ParentSpace_LegLeft"), Tone(AI->Tone.LegL));
	C.Emplace(TEXT("ParentSpace_LegRight"), Tone(AI->Tone.LegR));
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);   // runs the nodes' own pre-updates after this
}

// ------------------------------------------------------------------ worker thread: clips
namespace
{
	double ClipTime(const UAnimSequence* Seq, float T, bool bLoop)
	{
		const float Len = Seq->GetPlayLength();
		if (Len <= 0.f) return 0.0;
		return bLoop ? FMath::Fmod(FMath::Fmod(T, Len) + Len, Len) : FMath::Clamp(T, 0.f, Len);
	}
}

void FSpiderAnimProxy::EvaluateLayer(const FSpiderAnimLayer& L, FPoseContext& Out) const
{
	if (L.bLoco) { EvaluateLoco(Out); return; }
	{
		FAnimationPoseData Data(Out);
		L.Seq->GetAnimationPose(Data, FAnimExtractContext(ClipTime(L.Seq, L.Time, L.bLoop), false, {}, L.bLoop));
	}
	for (const FSpiderAnimExtra& E : L.Extras)
	{
		if (!E.Seq || E.Weight <= 0.001f) continue;
		FPoseContext Tmp(Out);
		FAnimationPoseData TmpData(Tmp);
		const float T = E.FixedTime >= 0.f ? E.FixedTime : L.Time;
		E.Seq->GetAnimationPose(TmpData, FAnimExtractContext(ClipTime(E.Seq, T, E.FixedTime < 0.f), false, {}, E.FixedTime < 0.f));
		FAnimationPoseData OutData(Out);
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(OutData, TmpData, 1.f - FMath::Clamp(E.Weight, 0.f, 1.f));
	}
}

void FSpiderAnimProxy::EvaluateLayers(FPoseContext& Output) const
{
	if (Layers.Num() == 0 || (!Layers[0].Seq && !Layers[0].bLoco)) { Output.ResetToRefPose(); return; }
	EvaluateLayer(Layers[0], Output);
	// each newer layer is blended over everything below it by its fade-in weight
	for (int32 I = 1; I < Layers.Num(); ++I)
	{
		const FSpiderAnimLayer& L = Layers[I];
		if ((!L.Seq && !L.bLoco) || L.Weight <= 0.f) continue;
		FPoseContext Next(Output);
		EvaluateLayer(L, Next);
		FAnimationPoseData OutData(Output), NextData(Next);
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(OutData, NextData, 1.f - FMath::SmoothStep(0.f, 1.f, L.Weight));
	}
}

// ------------------------------------------------------------------ worker thread: procedural body layer
namespace
{
	FCompactPoseBoneIndex FindBone(const FCompactPose& Pose, const TCHAR* Name)
	{
		const FBoneContainer& BC = Pose.GetBoneContainer();
		const FName Bone = SpiderBones::Resolve(BC.GetReferenceSkeleton(), FName(Name));   // SpiderRig name -> this suit's bone
		if (Bone.IsNone()) return FCompactPoseBoneIndex(INDEX_NONE);
		const int32 MeshIndex = BC.GetPoseBoneIndexForBoneName(Bone);
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	}

	// rotate a bone (and so its whole subtree) about its joint by a component-space rotation — independent of how the
	// imported bones' local axes happen to be oriented
	void RotateCS(FCompactPose& Pose, FCompactPoseBoneIndex Bone, const FQuat& Delta)
	{
		if (!Bone.IsValid() || Delta.Equals(FQuat::Identity, 1e-5f)) return;
		FCSPose<FCompactPose> CS;
		CS.InitPose(Pose);
		const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
		const FQuat BoneCS = CS.GetComponentSpaceTransform(Bone).GetRotation();
		const FQuat ParentCS = Parent.IsValid() ? CS.GetComponentSpaceTransform(Parent).GetRotation() : FQuat::Identity;
		Pose[Bone].SetRotation((ParentCS.Inverse() * (Delta * BoneCS)).GetNormalized());
	}

	// turn From so that the From -> To segment points along Dir (weighted)
	void AimCS(FCompactPose& Pose, FCompactPoseBoneIndex From, FCompactPoseBoneIndex To, const FVector& Dir, float W)
	{
		if (!From.IsValid() || !To.IsValid() || W <= 0.001f || Dir.IsNearlyZero()) return;
		FCSPose<FCompactPose> CS;
		CS.InitPose(Pose);
		const FVector Seg = (CS.GetComponentSpaceTransform(To).GetLocation() - CS.GetComponentSpaceTransform(From).GetLocation()).GetSafeNormal();
		if (Seg.IsNearlyZero()) return;
		const FQuat Full = FQuat::FindBetweenNormals(Seg, Dir.GetSafeNormal());
		RotateCS(Pose, From, FQuat::Slerp(FQuat::Identity, Full, FMath::Clamp(W, 0.f, 1.f)));
	}

	// The free-library (UAL) idle / land / roll / crouch clips stand with the right foot turned out ~44 deg — a relaxed
	// stance on their own rig that reads as a broken ankle on the suit. A standing foot more than MaxOut off the body's
	// forward is turned back by twisting the whole leg about its hip -> ankle line: knee and foot turn together and the
	// foot stays planted. Feet in a stride (lifted, toes behind) are left alone.
	void StraightenFeet(FCompactPose& Pose)
	{
		constexpr float MaxOut = 12.f;   // deg of natural toe-out kept
		auto RefPos = [&Pose](FCompactPoseBoneIndex B)
		{
			FTransform T = FTransform::Identity;
			for (; B.IsValid(); B = Pose.GetParentBoneIndex(B)) T = T * Pose.GetRefPose(B);
			return T.GetLocation();
		};
		const FCompactPoseBoneIndex FootL = FindBone(Pose, TEXT("foot_L")), ToeL = FindBone(Pose, TEXT("toe_L"));
		const FCompactPoseBoneIndex FootR = FindBone(Pose, TEXT("foot_R")), ToeR = FindBone(Pose, TEXT("toe_R"));
		if (!FootL.IsValid() || !ToeL.IsValid() || !FootR.IsValid() || !ToeR.IsValid()) return;
		// body forward: the reference pose's heel -> toe directions, averaged
		const FVector Fwd = ((RefPos(ToeL) - RefPos(FootL)).GetSafeNormal2D() + (RefPos(ToeR) - RefPos(FootR)).GetSafeNormal2D()).GetSafeNormal2D();
		if (Fwd.IsNearlyZero()) return;
		for (const TCHAR* S : { TEXT("L"), TEXT("R") })
		{
			const FCompactPoseBoneIndex Thigh = FindBone(Pose, *FString::Printf(TEXT("thigh_%s"), S));
			const FCompactPoseBoneIndex Foot = FindBone(Pose, *FString::Printf(TEXT("foot_%s"), S));
			const FCompactPoseBoneIndex Toe = FindBone(Pose, *FString::Printf(TEXT("toe_%s"), S));
			if (!Thigh.IsValid() || !Foot.IsValid() || !Toe.IsValid()) continue;
			FCSPose<FCompactPose> CS;
			CS.InitPose(Pose);
			const FVector Hip = CS.GetComponentSpaceTransform(Thigh).GetLocation();
			const FVector Ankle = CS.GetComponentSpaceTransform(Foot).GetLocation();
			const FVector FootV = CS.GetComponentSpaceTransform(Toe).GetLocation() - Ankle;
			const float Pitch = FMath::RadiansToDegrees(FMath::Atan2(FootV.Z, FootV.Size2D()));
			const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(FootV.Y, FootV.X) - FMath::Atan2(Fwd.Y, Fwd.X));
			const float Off = FMath::UnwindDegrees(Yaw);
			// a standing foot: sole roughly down (heel -> toe 15..60 deg below level) and the toes not behind
			if (Pitch > -15.f || Pitch < -60.f || FMath::Abs(Off) > 100.f || FMath::Abs(Off) <= MaxOut) continue;
			const FVector Axis = (Ankle - Hip).GetSafeNormal();
			if (Axis.IsNearlyZero()) continue;
			const FVector Want = FootV.RotateAngleAxis(FMath::Sign(Off) * MaxOut - Off, FVector::UpVector);
			const FVector A = FootV - Axis * (FootV | Axis), B = Want - Axis * (Want | Axis);
			if (A.IsNearlyZero() || B.IsNearlyZero()) continue;
			const float Ang = FMath::Atan2((A ^ B) | Axis, A | B);
			RotateCS(Pose, Thigh, FQuat(Axis, Ang));
		}
	}
}

void FSpiderAnimProxy::ApplyProcedural(FCompactPose& Pose)
{
	if (Proc.bRaw)
	{   // in place: the hips keep the take's height and sway but not its travel along the ground
		const FCompactPoseBoneIndex Hips = FindBone(Pose, TEXT("hips"));
		if (Hips.IsValid() && Proc.bLockHips)
		{
			FCSPose<FCompactPose> CS;
			CS.InitPose(Pose);
			const FVector Cur = CS.GetComponentSpaceTransform(Hips).GetLocation();
			FTransform RefCS = FTransform::Identity;
			for (FCompactPoseBoneIndex B = Hips; B.IsValid(); B = Pose.GetParentBoneIndex(B)) RefCS = RefCS * Pose.GetRefPose(B);
			const FVector Want = RefCS.GetLocation() + FVector::UpVector * ((Cur - RefCS.GetLocation()) | FVector::UpVector);
			const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Hips);
			const FTransform ParentCS = Parent.IsValid() ? CS.GetComponentSpaceTransform(Parent) : FTransform::Identity;
			Pose[Hips].SetTranslation(ParentCS.InverseTransformPosition(Want));
		}
		if (Proc.bGroundFeet) StraightenFeet(Pose);
		return;
	}
	if (!bAxes)
	{   // body axes from the reference pose: right = across the hips, forward = along the feet
		const FReferenceSkeleton& Ref = Pose.GetBoneContainer().GetReferenceSkeleton();
		auto RefPos = [&Ref](const TCHAR* N)
		{
			const int32 I = Ref.FindBoneIndex(SpiderBones::Resolve(Ref, FName(N)));
			return I == INDEX_NONE ? FVector::ZeroVector : FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref, I).GetLocation();
		};
		const FVector R = (RefPos(TEXT("thigh_R")) - RefPos(TEXT("thigh_L"))).GetSafeNormal2D();
		const FVector F = (RefPos(TEXT("toe_L")) - RefPos(TEXT("foot_L"))).GetSafeNormal2D();
		if (!R.IsNearlyZero()) Right = R;
		if (!F.IsNearlyZero()) Fwd = (F - Right * (F | Right)).GetSafeNormal();
		bLevelShoulders = SpiderBones::Resolve(Ref, FName(TEXT("hips"))) != FName(TEXT("hips"));
		bAxes = true;
	}
	if (bLevelShoulders)
	{   // the SpiderRig clips carry a shoulder shrug its helper bones hid: put each clavicle back to the suit's own rest
		// angle and counter-rotate the upper arm so the arm stays exactly where the clip put it
		for (const TCHAR* S : { TEXT("L"), TEXT("R") })
		{
			const FCompactPoseBoneIndex Clav = FindBone(Pose, *FString::Printf(TEXT("shoulder_%s"), S));
			const FCompactPoseBoneIndex Upper = FindBone(Pose, *FString::Printf(TEXT("upperArm_%s"), S));
			if (!Clav.IsValid() || !Upper.IsValid()) continue;
			FCSPose<FCompactPose> CS;
			CS.InitPose(Pose);
			const FQuat UpperCS = CS.GetComponentSpaceTransform(Upper).GetRotation();
			Pose[Clav].SetRotation(Pose.GetRefPose(Clav).GetRotation());
			CS.InitPose(Pose);
			Pose[Upper].SetRotation((CS.GetComponentSpaceTransform(Clav).GetRotation().Inverse() * UpperCS).GetNormalized());
		}
	}
	const FSpiderProcedural& P = Proc;
	const FVector Flex = FVector::CrossProduct(-Up, Fwd).GetSafeNormal();   // + swings a hanging leg forward

	// spine: wind toward the web hand on the downswing, arch back under load, lean into a run (a + angle about Flex
	// tips the chest back); the neck and head counter the lean so he keeps looking ahead
	static const TCHAR* Spine[] = { TEXT("spine"), TEXT("spine1"), TEXT("spine2") };
	static const float Share[] = { 0.3f, 0.35f, 0.35f };
	const float Pitch = P.SpineArch - P.SpineLean;
	for (int32 I = 0; I < 3; ++I)
		RotateCS(Pose, FindBone(Pose, Spine[I]), FQuat(Up, P.SpineTwist * Share[I]) * FQuat(Flex, Pitch * Share[I]));
	if (FMath::Abs(P.SpineLean) > 1e-3f)
	{
		RotateCS(Pose, FindBone(Pose, TEXT("neck")), FQuat(Flex, P.SpineLean * 0.45f));
		RotateCS(Pose, FindBone(Pose, TEXT("head")), FQuat(Flex, P.SpineLean * 0.35f));
	}

	// legs through the arc
	RotateCS(Pose, FindBone(Pose, TEXT("thigh_L")), FQuat(Flex, P.HipFlex + P.LegSplit));
	RotateCS(Pose, FindBone(Pose, TEXT("thigh_R")), FQuat(Flex, P.HipFlex - P.LegSplit));
	RotateCS(Pose, FindBone(Pose, TEXT("shin_L")), FQuat(Flex, -(P.KneeBend + FMath::Max(0.f, P.LegSplit) * 0.6f)));
	RotateCS(Pose, FindBone(Pose, TEXT("shin_R")), FQuat(Flex, -(P.KneeBend + FMath::Max(0.f, -P.LegSplit) * 0.6f)));

	// web arm straightened along the strand; free arm thrown toward the next web
	auto Arm = [&Pose](bool bR, const TCHAR* Part) { return FindBone(Pose, *FString::Printf(TEXT("%s_%s"), Part, bR ? TEXT("R") : TEXT("L"))); };
	if (P.WebAim > 0.001f)
	{
		AimCS(Pose, Arm(P.bWebRight, TEXT("upperArm")), Arm(P.bWebRight, TEXT("hand")), P.WebDir, P.WebAim);
		AimCS(Pose, Arm(P.bWebRight, TEXT("forearm")), Arm(P.bWebRight, TEXT("hand")), P.WebDir, P.WebAim * 0.8f);
	}
	if (P.ReachAim > 0.001f)
	{
		AimCS(Pose, Arm(!P.bWebRight, TEXT("upperArm")), Arm(!P.bWebRight, TEXT("hand")), P.ReachDir, P.ReachAim);
		AimCS(Pose, Arm(!P.bWebRight, TEXT("forearm")), Arm(!P.bWebRight, TEXT("hand")), P.ReachDir, P.ReachAim * 0.6f);
	}
	if (P.ClimbW > 0.001f) Climb(Pose);
	if (P.KneesIn > 0.001f) TuckKnees(Pose);
	Curl(Pose, false, P.FistL);
	Curl(Pose, true, P.FistR);
	Helpers(Pose);
}

void FSpiderAnimProxy::TuckKnees(FCompactPose& Pose)
{
	// the retargeted perch crouch spreads the longer Brand New Day thighs into a frog squat: keep each foot's height and
	// depth from the clip, pull it in toward the centre line, and bend the knee forward over the toes
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose);
	TArray<FBoneTransform> Out;
	for (const TCHAR* S : { TEXT("L"), TEXT("R") })
	{
		auto Bone = [&Pose, S](const TCHAR* Part) { return FindBone(Pose, *FString::Printf(TEXT("%s_%s"), Part, S)); };
		const FCompactPoseBoneIndex TH = Bone(TEXT("thigh")), SH = Bone(TEXT("shin")), FT = Bone(TEXT("foot"));
		if (!TH.IsValid() || !SH.IsValid() || !FT.IsValid()) continue;
		FTransform TA = CS.GetComponentSpaceTransform(TH), TB = CS.GetComponentSpaceTransform(SH), TC = CS.GetComponentSpaceTransform(FT);
		const FVector Hip = TA.GetLocation(), Foot = TC.GetLocation();
		const float Side = Foot | Right;   // lateral offset from the centre line
		const FVector Tgt = Foot - Right * (Side * 0.45f);                 // feet ~45 % closer to the centre line
		const FVector Pole = FMath::Lerp(Hip, Tgt, 0.5f) + Fwd * 60.f + Right * (FMath::Sign(Side) * 6.f);   // knees forward
		AnimationCore::SolveTwoBoneIK(TA, TB, TC, Pole, Tgt, false, 1.f, 1.f);
		Out.Add(FBoneTransform(TH, TA)); Out.Add(FBoneTransform(SH, TB)); Out.Add(FBoneTransform(FT, TC));
	}
	if (!Out.Num()) return;
	Out.Sort(FCompareBoneTransformIndex());
	CS.LocalBlendCSBoneTransforms(Out, FMath::Clamp(Proc.KneesIn, 0.f, 1.f));
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose);
}

void FSpiderAnimProxy::Climb(FCompactPose& Pose)
{
	// animator.js climbPose (user r6: natural wall climb, refs/wall/crawl_*): body long and close to the wall, diagonal
	// limb pairs — right hand reaching high while the left knee comes up, then the other pair. Planted limbs stay fixed on
	// the wall while the body travels past them (stance sweeps down at body speed), the swinging limb lifts ~10 cm off the
	// wall and reaches up. Wall frame in component space: Up along the climb, Fwd into the wall, Lft = his left.
	const FSpiderProcedural& P = Proc;
	const float W = FMath::Clamp(P.ClimbW, 0.f, 1.f), Ph = P.ClimbPhase, Ls = P.ClimbStride * 100.f, Zc = P.ClimbWall;
	const FVector Lft = -Right;
	auto At = [&](float X, float Y, float Z) { return Lft * X + Up * Y + Fwd * Z; };   // char space (cm)
	// limb offset along the wall: stance sweeps +Ls/2 -> -Ls/2 (65 %), swing returns with a lift
	auto Limb = [Ls](float Q, float& Y, float& Lift)
	{
		Q = FMath::Fmod(FMath::Fmod(Q, 1.f) + 1.f, 1.f);
		constexpr float SW = 0.35f;
		if (Q < 1.f - SW) { const float U = Q / (1.f - SW); Y = Ls * (0.5f - U); Lift = 0.f; return; }
		const float U = (Q - (1.f - SW)) / SW, E = U * U * (3.f - 2.f * U);
		Y = Ls * (-0.5f + E); Lift = FMath::Sin(PI * U);
	};
	const FCompactPoseBoneIndex Hips = FindBone(Pose, TEXT("hips"));
	if (!Hips.IsValid()) return;

	// body: hips close to the wall, a sway toward the planted foot, a small breath; shoulders turn toward the reaching
	// hand, head up looking along the climb
	const float Sway = FMath::Sin(Ph * 2.f * PI) * 4.5f * P.ClimbMove;
	const float Breathe = FMath::Sin(P.ClimbTime * 1.9f) * 0.8f;
	{
		FCSPose<FCompactPose> CS;
		CS.InitPose(Pose);
		const FVector Cur = CS.GetComponentSpaceTransform(Hips).GetLocation();
		const FVector Want = Lft * ((Cur | Lft) * 0.4f + Sway) + Up * (93.f + Breathe) + Fwd * (Zc - 42.f);
		const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Hips);
		const FTransform ParentCS = Parent.IsValid() ? CS.GetComponentSpaceTransform(Parent) : FTransform::Identity;
		Pose[Hips].SetTranslation(ParentCS.InverseTransformPosition(FMath::Lerp(Cur, Want, W)));
	}
	RotateCS(Pose, FindBone(Pose, TEXT("spine")), FQuat(Fwd, -Sway / 4.5f * 0.072f * W));
	RotateCS(Pose, FindBone(Pose, TEXT("spine2")), FQuat(Up, FMath::Sin(Ph * 2.f * PI - 0.6f) * 0.14f * P.ClimbMove * W));
	{
		const FQuat LookUp = FQuat::FindBetweenNormals(Fwd, (Fwd * FMath::Cos(0.25f) + Up * FMath::Sin(0.25f)).GetSafeNormal());
		RotateCS(Pose, FindBone(Pose, TEXT("neck")), FQuat::Slerp(FQuat::Identity, LookUp, 0.4f * W));
		RotateCS(Pose, FindBone(Pose, TEXT("head")), FQuat::Slerp(FQuat::Identity, LookUp, W));
	}

	// limbs: two-bone IK onto the wall; hands / feet keep their animated orientation
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose);
	TArray<FBoneTransform> Out;
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bL = Side == 0;
		const float Sx = bL ? 1.f : -1.f;
		const TCHAR* S = bL ? TEXT("L") : TEXT("R");
		auto Bone = [&Pose, S](const TCHAR* Part) { return FindBone(Pose, *FString::Printf(TEXT("%s_%s"), Part, S)); };
		float HY, HL, FY, FL;
		Limb(Ph + (bL ? 0.5f : 0.f), HY, HL);   // diagonal pairs: right hand + left foot share phase 0
		Limb(Ph + (bL ? 0.f : 0.5f), FY, FL);
		// the stride offsets stay at rest too (animator.js: the cling settles one hand high, the other low, one knee up);
		// scaling them to 0 when still gave a symmetric hands-up / frog-legged pose. Only the lift is motion-only.
		HL *= P.ClimbMove; FL *= P.ClimbMove;
		const FCompactPoseBoneIndex UA = Bone(TEXT("upperArm")), FA = Bone(TEXT("forearm")), HA = Bone(TEXT("hand"));
		const FCompactPoseBoneIndex TH = Bone(TEXT("thigh")), SH = Bone(TEXT("shin")), FT = Bone(TEXT("foot"));
		if (!UA.IsValid() || !FA.IsValid() || !HA.IsValid() || !TH.IsValid() || !SH.IsValid() || !FT.IsValid()) continue;
		const float ShY = CS.GetComponentSpaceTransform(UA).GetLocation() | Up;
		// hands a little wider than the shoulders, feet under the hips (the Brand New Day rig is longer-legged than the
		// SpiderRig: the browser's 30 cm stance and sideways knee aim splayed him into a frog)
		const FVector Hand = At(Sx * 30.f, ShY + 12.f + HY * 0.75f, Zc - 4.5f - 10.f * HL);
		const FVector Foot = At(Sx * 18.f, 30.f + FY * 0.85f, Zc - 8.f - 10.f * FL);
		const FVector HipJ = CS.GetComponentSpaceTransform(TH).GetLocation();
		struct FChain { FCompactPoseBoneIndex A, B, C; FVector Tgt, Pole; };
		const FChain Chains[2] = {
			{ UA, FA, HA, Hand, At(Sx * 55.f, ShY - 40.f, Zc - 50.f) },                                   // elbows down, not out
			{ TH, SH, FT, Foot, FMath::Lerp(HipJ, Foot, 0.5f) + At(Sx * 10.f, -30.f, -25.f) } };           // knees down, only a little out
		for (const FChain& C : Chains)
		{
			FTransform TA = CS.GetComponentSpaceTransform(C.A), TB = CS.GetComponentSpaceTransform(C.B), TC = CS.GetComponentSpaceTransform(C.C);
			AnimationCore::SolveTwoBoneIK(TA, TB, TC, C.Pole, C.Tgt, false, 1.f, 1.f);
			Out.Add(FBoneTransform(C.A, TA)); Out.Add(FBoneTransform(C.B, TB)); Out.Add(FBoneTransform(C.C, TC));
		}
	}
	if (!Out.Num()) return;
	Out.Sort(FCompareBoneTransformIndex());
	CS.LocalBlendCSBoneTransforms(Out, W);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(MoveTemp(CS), Pose);
}

void FSpiderAnimProxy::Helpers(FCompactPose& Pose)
{
	// animator.js helpers(): the SpiderRig's half-joint helper bones, recomputed after every pose edit as in the browser.
	// Deltoid / glute = a slerp from their rest rotation toward the base bone's local rotation (50 %; the deltoid share
	// grows to 72 % as the arm hangs down, otherwise the shoulder cap stands up as a hump). Forearm twist = half of the
	// hand's roll about the forearm axis, on top of its rest rotation.
	for (const TCHAR* S : { TEXT("L"), TEXT("R") })
	{
		auto B = [&Pose, S](const TCHAR* Part) { return FindBone(Pose, *FString::Printf(TEXT("%s_%s"), Part, S)); };
		const FCompactPoseBoneIndex Delt = B(TEXT("deltoid")), Upper = B(TEXT("upperArm")), Fore = B(TEXT("forearm"));
		const FCompactPoseBoneIndex Glute = B(TEXT("glute")), Thigh = B(TEXT("thigh"));
		const FCompactPoseBoneIndex Twist = B(TEXT("forearmTwist")), Hand = B(TEXT("hand"));
		auto Half = [&Pose](FCompactPoseBoneIndex H, FCompactPoseBoneIndex Base, float K)
		{
			if (!H.IsValid() || !Base.IsValid() || Pose.GetParentBoneIndex(H) != Pose.GetParentBoneIndex(Base)) return;
			Pose[H].SetRotation(FQuat::Slerp(Pose.GetRefPose(H).GetRotation(), Pose[Base].GetRotation(), K).GetNormalized());
		};
		if (Delt.IsValid() && Upper.IsValid() && Fore.IsValid())
		{
			FCSPose<FCompactPose> CS;
			CS.InitPose(Pose);
			const FVector Sh = CS.GetComponentSpaceTransform(Upper).GetLocation(), El = CS.GetComponentSpaceTransform(Fore).GetLocation();
			const float Len = FMath::Max(1e-3f, FVector::Dist(Sh, El));
			const float Down = -((El - Sh) | Up) / Len;   // 1 = arm hanging straight down
			Half(Delt, Upper, FMath::Lerp(0.5f, 0.72f, FMath::SmoothStep(0.f, 1.f, (Down - 0.15f) / 0.6f)));
		}
		Half(Glute, Thigh, 0.5f);
		if (Twist.IsValid() && Hand.IsValid())
		{
			const FVector Axis = Pose.GetRefPose(Hand).GetLocation().GetSafeNormal();   // forearm axis in its own space
			if (Axis.IsNearlyZero()) continue;
			const FQuat Rel = Pose.GetRefPose(Hand).GetRotation().Inverse() * Pose[Hand].GetRotation();
			const float D = Rel.X * Axis.X + Rel.Y * Axis.Y + Rel.Z * Axis.Z;   // swing-twist: keep the roll about Axis
			FQuat Roll(Axis.X * D, Axis.Y * D, Axis.Z * D, Rel.W);
			if (Roll.SizeSquared() < 1e-12f) continue;
			Roll.Normalize();
			Pose[Twist].SetRotation((FQuat::Slerp(FQuat::Identity, Roll, 0.5f) * Pose.GetRefPose(Twist).GetRotation()).GetNormalized());
		}
	}
}

void FSpiderAnimProxy::Curl(FCompactPose& Pose, bool bRight, float Amount)
{
	// rigdata.js curl: each finger folds about its knuckle hinge toward the palm (1.2 / 1.5 / 1.0 rad per segment at a
	// full fist). The hinge comes from the hand itself: across the knuckles, with the palm on the thumb's side
	if (Amount <= 0.01f) return;
	const TCHAR* S = bRight ? TEXT("R") : TEXT("L");
	auto Bone = [&Pose, S](const TCHAR* Part, int32 Seg) { return FindBone(Pose, *FString::Printf(TEXT("%s%d_%s"), Part, Seg, S)); };
	const FCompactPoseBoneIndex Index1 = Bone(TEXT("index"), 1), Pinky1 = Bone(TEXT("pinky"), 1), Thumb2 = Bone(TEXT("thumb"), 2);
	if (!Index1.IsValid() || !Pinky1.IsValid() || !Thumb2.IsValid()) return;
	FCSPose<FCompactPose> CS;
	CS.InitPose(Pose);
	auto Loc = [&CS](FCompactPoseBoneIndex B) { return CS.GetComponentSpaceTransform(B).GetLocation(); };
	const FVector Knuckle = (Loc(Pinky1) - Loc(Index1)).GetSafeNormal();
	const FVector ToThumb = Loc(Thumb2) - Loc(Index1);
	struct FFinger { FCompactPoseBoneIndex B[3]; FVector Axis; };
	TArray<FFinger, TInlineAllocator<4>> Fingers;
	for (const TCHAR* F : { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
	{
		FFinger Fi{ { Bone(F, 1), Bone(F, 2), Bone(F, 3) }, FVector::ZeroVector };
		if (!Fi.B[0].IsValid() || !Fi.B[1].IsValid()) continue;
		const FVector Dir = (Loc(Fi.B[1]) - Loc(Fi.B[0])).GetSafeNormal();
		FVector Palm = FVector::CrossProduct(Knuckle, Dir).GetSafeNormal();
		if ((ToThumb | Palm) < 0.f) Palm = -Palm;
		Fi.Axis = FVector::CrossProduct(Dir, Palm).GetSafeNormal();   // + rotates the finger toward the palm
		Fingers.Add(Fi);
	}
	static const float Seg[3] = { 1.2f, 1.5f, 1.f };
	for (const FFinger& Fi : Fingers)
		for (int32 K = 0; K < 3; ++K)
			RotateCS(Pose, Fi.B[K], FQuat(Fi.Axis, Seg[K] * Amount));
}

void FSpiderAnimProxy::MeasureLocoClip(FSpiderLocoClip& C, const FPoseContext& Template) const
{
	// animator.js locoMeta: phase 0 = left-foot touchdown, natural speed = how fast the planted foot travels back
	C.bMeta = true;
	if (!C.Seq) return;
	C.Dur = FMath::Max(C.Seq->GetPlayLength(), 0.1f);
	FPoseContext Tmp(Template);
	const FCompactPoseBoneIndex Foot = FindBone(Tmp.Pose, TEXT("foot_L"));
	if (!Foot.IsValid()) return;
	constexpr int32 N = 60;
	float H[N], F[N];
	for (int32 J = 0; J < N; ++J)
	{
		FAnimationPoseData Data(Tmp);
		C.Seq->GetAnimationPose(Data, FAnimExtractContext(double(C.Dur * J / N), false, {}, true));
		FCSPose<FCompactPose> CS;
		CS.InitPose(Tmp.Pose);
		const FVector L = CS.GetComponentSpaceTransform(Foot).GetLocation();
		H[J] = L | Up; F[J] = L | Fwd;
	}
	float Min = H[0];
	for (float X : H) Min = FMath::Min(Min, X);
	const float Band = Min + 1.5f;   // cm: "planted"
	int32 Touch = 0;
	for (int32 J = 0; J < N; ++J) if (H[J] < Band && H[(J + N - 1) % N] >= Band) { Touch = J; break; }
	C.Phase0 = float(Touch) / N;
	TArray<float> V;
	for (int32 J = 0; J < N; ++J)
	{
		const int32 K = (J + 1) % N;
		if (H[J] < Band && H[K] < Band) V.Add((F[J] - F[K]) / (C.Dur / N) / 100.f);
	}
	V.Sort();
	if (V.Num() > 4 && FMath::Abs(V[V.Num() / 2]) > 0.3f) C.VNat = FMath::Abs(V[V.Num() / 2]);
	else C.VNat = C.Threshold;
	UE_LOG(LogTemp, Display, TEXT("SB_LOCO %s dur=%.2fs phase0=%.2f natural=%.1f m/s"), *C.Seq->GetName(), C.Dur, C.Phase0, C.VNat);
}

void FSpiderAnimProxy::EvaluateLoco(FPoseContext& Out) const
{
	if (Loco.Num() == 0) { Out.ResetToRefPose(); return; }
	for (FSpiderLocoClip& C : Loco) if (!C.bMeta) MeasureLocoClip(C, Out);
	int32 I = 0;
	while (I < Loco.Num() - 2 && LocoSpeed > Loco[I + 1].Threshold) ++I;
	const FSpiderLocoClip& A0 = Loco[I];
	const FSpiderLocoClip& A1 = Loco[FMath::Min(I + 1, Loco.Num() - 1)];
	const float W = &A0 == &A1 ? 0.f : FMath::SmoothStep(0.f, 1.f, (LocoSpeed - A0.Threshold) / FMath::Max(A1.Threshold - A0.Threshold, 0.01f));
	{
		FAnimationPoseData Data(Out);
		A0.Seq->GetAnimationPose(Data, FAnimExtractContext(double(FMath::Frac(LocoPhase + A0.Phase0) * A0.Dur), false, {}, true));
	}
	if (W > 0.001f)
	{
		FPoseContext Tmp(Out);
		FAnimationPoseData TmpData(Tmp);
		A1.Seq->GetAnimationPose(TmpData, FAnimExtractContext(double(FMath::Frac(LocoPhase + A1.Phase0) * A1.Dur), false, {}, true));
		FAnimationPoseData OutData(Out);
		FAnimationRuntime::BlendTwoPosesTogetherInPlace(OutData, TmpData, 1.f - W);
	}
}

void FSpiderPoseNode::Evaluate_AnyThread(FPoseContext& Output)
{
	FSpiderAnimProxy* P = static_cast<FSpiderAnimProxy*>(Output.AnimInstanceProxy);
	P->EvaluateLayers(Output);
	// the Traversal model's root carries a 2x scale in the MESH rest pose (its geometry is built around it), but its shared
	// skeleton and every clip have the root at 1x: clips that key the root (swings, air poses, wall runs, zips) wrote 1x over
	// it and he shrank to half size, blends in between (1.4x, 1.7x). The root's scale is the mesh's, never the clip's.
	if (Output.Pose.GetNumBones() > 0)
	{
		const FCompactPoseBoneIndex Root(0);
		Output.Pose[Root].SetScale3D(Output.Pose.GetRefPose(Root).GetScale3D());
	}
	P->ApplyProcedural(Output.Pose);
}
