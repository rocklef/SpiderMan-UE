// Insomniac-style zip-point reticles (port of spiderbench src/ui/reticle.js): every candidate perch point gets a small dim
// ring, the highlighted target a bright ring with a centre dot, four slowly turning notch ticks, a pulse and a soft halo,
// popping in when the target changes.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SpiderHUD.generated.h"

UCLASS()
class SPIDERBENCH_API ASpiderHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void DrawHUD() override;

private:
	void Ring(const FVector2D& C, float R, float Thick, float Alpha, bool bFill = false);
	float T = 0.f, BestA = 0.f, Pop = 1.f;
	FVector LastBest = FVector::ZeroVector;
	double LastTime = 0.0;
	FString BuildStamp;
	float Veil = 1.f, VeilT = 0.f;   // startup black veil
	int32 Smooth = 0;
	bool bVeilDone = false;   // the game module's build time, bottom-left (and SB_BUILD in the log)
};
