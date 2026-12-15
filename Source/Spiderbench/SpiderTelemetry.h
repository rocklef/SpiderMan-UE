// Play-session measurements (swing rebuild, Phase 0): stuck events, body parts inside buildings, web-travel streaks and
// frame rate. Runs in every session; SB_KPI lines go to the log while playing and one SB_KPI summary when it ends, so a
// test pilot or a real play session can be judged by numbers.
#pragma once

#include "CoreMinimal.h"

class ACharacter;
class USpiderMovementComponent;

struct FSpiderTelemetry
{
	void Tick(ACharacter* Ch, const USpiderMovementComponent* SM, float Dt);
	void Summary();
	// after the mesh is placed for this frame: how far the body trails the capsule along the travel (cm), and the jitter of
	// the body as the camera sees it (second difference of mesh-minus-camera, cm per frame^2), while swinging
	void Smooth(const FVector& MeshCm, const FVector& CapCm, const FVector& CamCm, const FVector& VelCm, bool bSwing);

private:
	static const TCHAR* ModeName(const ACharacter* Ch, const USpiderMovementComponent* SM);

	double T = 0.0;
	TMap<FString, float> ModeT;

	// frame rate (the first 5 s of shader / streaming warm-up are left out)
	float FpsWinT = 0.f, MinFps = 999.f;
	int32 FpsWinFrames = 0, FpsFrames = 0;
	double FpsT = 0.0;

	// stuck: less than 0.3 m of movement in 0.75 s while not standing on the ground
	FVector StuckRef = FVector::ZeroVector;
	float StuckWinT = 0.f, StuckTime = 0.f;
	int32 StuckEvents = 0;
	bool bStuck = false;

	// inside: a body part more than 5 cm behind a surface, seen from the capsule centre (10 probes a second)
	float ProbeT = 0.f;
	int32 Probes = 0, InsideProbes = 0, InsideLogs = 0;
	TMap<FName, int32> InsideBones;

	// web travel: unbroken time in swing / air / zip; swing durations
	float Streak = 0.f, BestStreak = 0.f, CurSwing = 0.f, SwingTime = 0.f, LongestSwing = 0.f;
	int32 Swings = 0;

	// swing smoothness
	double LagSum = 0.0, JitSum = 0.0;
	float JitMax = 0.f;
	int32 LagN = 0, JitN = 0, SmoothFrames = 0;
	FVector PrevRel = FVector::ZeroVector, PrevD = FVector::ZeroVector;

	bool bDone = false;
};
