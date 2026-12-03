// -Trailer: a cinematic director for capturing trailer footage of the autopilot run. It takes the view away from the
// gameplay camera with its own cine camera (real lenses, tracked focus, film post), cuts between shot types (opening
// crane, ground cameras planted on his path with the crowd and traffic, hero front / side tracking / drone shots, and
// slow-motion orbits on web-release flips), and saves one frame per tick to Saved/Screenshots/<platform>/trailer/
// (run with -benchmark -fps=30 for a fixed timestep; every cut is logged as SB_SHOT frame=N type=X).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrailerDirector.generated.h"

class UCineCameraComponent;
class ACharacter;

UCLASS()
class SPIDERBENCH_API ATrailerDirector : public AActor
{
	GENERATED_BODY()

public:
	ATrailerDirector();
	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EShot : uint8 { Establish, GroundPass, CrowdLow, HeroFront, Side, Drone, DroneHigh, Stunt, Street };

	void StartShot(EShot Type, float Duration);
	void PickNext();
	bool PlantGround(float HeightCm, float LeadS);
	FVector Clear(const FVector& From, const FVector& To) const;
	void ApplyLook(EShot Type);

	UPROPERTY() TObjectPtr<UCineCameraComponent> Cam;
	TWeakObjectPtr<ACharacter> Hero;

	EShot Shot = EShot::Establish;
	float ShotT = 0.f, ShotLen = 4.f, TotalT = 0.f, Seconds = 60.f, Warmup = 3.f, StuntCool = 0.f;
	int32 Frame = 0, Playlist = 0;
	float Side = 1.f;
	FVector Fixed = FVector::ZeroVector;     // planted camera position (ground shots)
	FVector Dir = FVector::ForwardVector;    // his heading when the shot started
	FVector CamPos = FVector::ZeroVector, LookAt = FVector::ZeroVector;
	FVector Offset = FVector::ZeroVector, LookOff = FVector::ZeroVector;   // hero-relative camera rig (moving shots)
	bool bSnap = true, bCapture = true;
	float RigR = 0.f;          // smoothed clear distance of the rig (shrinks at once, grows back slowly)
	int32 Blocked = 0, Stunts = 0;
	EShot LastShot = EShot::Establish;
	bool bInspect = false;      // -Inspect: storefront survey (curb camera, shop level + signs), 2 frames per stop
	int32 Stop = 0;
	void TickInspect(float Dt);
};
