#include "SpiderTelemetry.h"
#include "SpiderMovementComponent.h"
#include "SpiderBones.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

const TCHAR* FSpiderTelemetry::ModeName(const ACharacter* Ch, const USpiderMovementComponent* SM)
{
	return SM->IsSwinging() ? TEXT("swing") : SM->IsZipping() ? TEXT("zip") : SM->IsOnWall() ? TEXT("wall")
		: SM->IsPerched() ? TEXT("perch") : SM->IsFalling() ? TEXT("air") : TEXT("ground");
}

void FSpiderTelemetry::Tick(ACharacter* Ch, const USpiderMovementComponent* SM, float Dt)
{
	if (!Ch || !SM || Dt <= 0.f) return;
	T += Dt;
	const TCHAR* Mode = ModeName(Ch, SM);
	ModeT.FindOrAdd(Mode) += Dt;
	const FVector P = Ch->GetActorLocation() / 100.f;

	if (T > 5.0)
	{
		FpsT += Dt; FpsFrames++;
		FpsWinT += Dt; FpsWinFrames++;
		if (FpsWinT >= 0.5f) { MinFps = FMath::Min(MinFps, FpsWinFrames / FpsWinT); FpsWinT = 0.f; FpsWinFrames = 0; }
	}

	const bool bGrounded = SM->IsMovingOnGround();
	if (bGrounded || FVector::Dist(P, StuckRef) > 0.3f) { StuckRef = P; StuckWinT = 0.f; bStuck = false; }
	else if ((StuckWinT += Dt) > 0.75f)
	{
		if (!bStuck)
		{
			bStuck = true; StuckEvents++;
			UE_LOG(LogTemp, Display, TEXT("SB_KPI stuck mode=%s pos=(%.1f,%.1f,%.1f) t=%.1f"), Mode, P.X, P.Y, P.Z, T);
		}
		StuckTime += Dt;
	}

	const bool bWeb = SM->IsSwinging() || SM->IsZipping() || SM->IsFalling();
	Streak = bWeb && !bStuck ? Streak + Dt : 0.f;
	BestStreak = FMath::Max(BestStreak, Streak);
	if (SM->IsSwinging()) { if (CurSwing == 0.f) Swings++; CurSwing += Dt; SwingTime += Dt; LongestSwing = FMath::Max(LongestSwing, CurSwing); }
	else CurSwing = 0.f;

	ProbeT += Dt;
	USkeletalMeshComponent* Mesh = Ch->GetMesh();
	if (ProbeT >= 0.1f && Mesh && Mesh->GetSkeletalMeshAsset())
	{
		ProbeT = 0.f;
		const FReferenceSkeleton& Ref = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		const FVector C = Ch->GetCapsuleComponent()->GetComponentLocation();
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SpiderInside), false, Ch);
		bool bAny = false;
		for (const TCHAR* B : { TEXT("head"), TEXT("hips"), TEXT("spine2"), TEXT("hand_L"), TEXT("hand_R"), TEXT("foot_L"), TEXT("foot_R") })
		{
			const FName Bone = SpiderBones::Resolve(Ref, B);
			if (Bone.IsNone()) continue;
			const FVector BL = Mesh->GetBoneLocation(Bone);
			FHitResult Hit;
			if (Ch->GetWorld()->LineTraceSingleByChannel(Hit, C, BL, ECC_Visibility, Q) && FVector::Dist(C, BL) - Hit.Distance > 5.f)
			{
				bAny = true;
				InsideBones.FindOrAdd(B)++;
				if (InsideLogs < 30)
				{
					InsideLogs++;
					UE_LOG(LogTemp, Display, TEXT("SB_KPI inside bone=%s depth=%.0fcm mode=%s pos=(%.1f,%.1f,%.1f) t=%.1f"),
						B, FVector::Dist(C, BL) - Hit.Distance, Mode, P.X, P.Y, P.Z, T);
				}
			}
		}
		Probes++;
		if (bAny) InsideProbes++;
		if (Probes % 5 == 0)
		{   // body size check: component scale, bone world scales, head-to-hips length
			auto Sc = [&](const TCHAR* B) { const FName N = SpiderBones::Resolve(Ref, B); return N.IsNone() ? -1.f : (float)Mesh->GetBoneTransform(Mesh->GetBoneIndex(N)).GetScale3D().GetMax(); };
			auto Ps = [&](const TCHAR* B) { const FName N = SpiderBones::Resolve(Ref, B); return N.IsNone() ? FVector::ZeroVector : Mesh->GetBoneLocation(N); };
			UE_LOG(LogTemp, Display, TEXT("SB_SIZE mode=%s comp=%.3f root=%.3f hips=%.3f spine2=%.3f head=%.3f hand=%.3f headHips=%.1f handSpan=%.1f"), Mode,
				Mesh->GetComponentScale().GetMax(), (float)Mesh->GetBoneTransform(0).GetScale3D().GetMax(), Sc(TEXT("hips")), Sc(TEXT("spine2")), Sc(TEXT("head")), Sc(TEXT("hand_L")),
				FVector::Dist(Ps(TEXT("head")), Ps(TEXT("hips"))), FVector::Dist(Ps(TEXT("hand_L")), Ps(TEXT("hand_R"))));
		}
	}
}

void FSpiderTelemetry::Smooth(const FVector& MeshCm, const FVector& CapCm, const FVector& CamCm, const FVector& VelCm, bool bSwing)
{
	if (!bSwing || T < 5.0) { SmoothFrames = 0; return; }
	const FVector Hv = VelCm.GetSafeNormal2D();
	if (!Hv.IsNearlyZero()) { LagSum += -((MeshCm - CapCm) | Hv); LagN++; }
	const FVector Rel = MeshCm - CamCm;
	const FVector D = Rel - PrevRel;
	if (SmoothFrames >= 2)
	{
		const float J = (D - PrevD).Size();
		JitSum += J; JitN++; JitMax = FMath::Max(JitMax, J);
	}
	PrevRel = Rel; PrevD = D; SmoothFrames++;
}

void FSpiderTelemetry::Summary()
{
	if (!bDone && T >= 1.0 && (LagN || JitN))
		UE_LOG(LogTemp, Display, TEXT("SB_KPI smooth swing_frames=%d mesh_lag=%.1fcm jitter mean=%.2fcm max=%.1fcm"),
			JitN, LagN ? LagSum / LagN : 0.0, JitN ? JitSum / JitN : 0.0, JitMax);
	if (bDone || T < 1.0) return;
	bDone = true;
	FString Modes;
	for (const TPair<FString, float>& M : ModeT) Modes += FString::Printf(TEXT(" %s=%.0f%%"), *M.Key, 100.f * M.Value / T);
	FString Bones;
	for (const TPair<FName, int32>& B : InsideBones) Bones += FString::Printf(TEXT(" %s:%d"), *B.Key.ToString(), B.Value);
	UE_LOG(LogTemp, Display, TEXT("SB_KPI summary time=%.0fs |%s | swings=%d mean=%.2fs longest=%.1fs | web_streak_best=%.1fs | stuck_events=%d stuck_time=%.1fs | inside=%.1f%% of probes (by bone%s) | fps mean=%.0f min=%.0f"),
		T, *Modes, Swings, Swings ? SwingTime / Swings : 0.f, LongestSwing, BestStreak, StuckEvents, StuckTime,
		Probes ? 100.f * InsideProbes / Probes : 0.f, *Bones, FpsT > 0.0 ? FpsFrames / FpsT : 0.0, MinFps < 999.f ? MinFps : 0.f);
}
