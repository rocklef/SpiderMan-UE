#include "SpiderHUD.h"
#include "BruteFight.h"
#include "Misc/CommandLine.h"
#include "Misc/App.h"
#include "SpiderCharacter.h"
#include "SpiderMovementComponent.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "Engine/Engine.h"
#include "HAL/FileManager.h"
#include "Modules/ModuleManager.h"

void ASpiderHUD::Ring(const FVector2D& C, float R, float Thick, float Alpha, bool bFill)
{
	const FLinearColor Col(1.f, 1.f, 1.f, FMath::Clamp(Alpha, 0.f, 1.f));
	const FLinearColor Shadow(0.f, 0.f, 0.f, FMath::Clamp(Alpha * 0.45f, 0.f, 1.f));
	const int32 N = FMath::Clamp(FMath::RoundToInt(R * 1.2f), 10, 40);
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		const FVector2D O = Pass == 0 ? FVector2D(1.f, 1.5f) : FVector2D::ZeroVector;   // drop shadow first
		for (int32 I = 0; I < N; ++I)
		{
			const float A0 = 2.f * PI * I / N, A1 = 2.f * PI * (I + 1) / N;
			const FVector2D P0 = C + O + FVector2D(FMath::Cos(A0), FMath::Sin(A0)) * R;
			const FVector2D P1 = C + O + FVector2D(FMath::Cos(A1), FMath::Sin(A1)) * R;
			DrawLine(P0.X, P0.Y, P1.X, P1.Y, Pass == 0 ? Shadow : Col, Thick);
		}
	}
	if (bFill)
		for (float Rr = R - Thick * 0.5f; Rr > 0.5f; Rr -= FMath::Max(Thick * 0.8f, 1.f))
			for (int32 I = 0; I < N; ++I)
			{
				const float A0 = 2.f * PI * I / N, A1 = 2.f * PI * (I + 1) / N;
				DrawLine(C.X + FMath::Cos(A0) * Rr, C.Y + FMath::Sin(A0) * Rr, C.X + FMath::Cos(A1) * Rr, C.Y + FMath::Sin(A1) * Rr, Col, Thick);
			}
}

void ASpiderHUD::BeginPlay()
{
	Super::BeginPlay();
	// which build is this: the loaded game module's file time (local), shown on screen and logged
	const FString Dll = FModuleManager::Get().GetModuleFilename(FName(TEXT("Spiderbench")));
	const FDateTime Utc = IFileManager::Get().GetTimeStamp(*Dll);
	const FDateTime Local = Utc + (FDateTime::Now() - FDateTime::UtcNow());
	BuildStamp = FString::Printf(TEXT("build %s"), *Local.ToString(TEXT("%Y-%m-%d %H:%M:%S")));
	UE_LOG(LogTemp, Display, TEXT("SB_BUILD %s (%s)"), *BuildStamp, *Dll);
}

void ASpiderHUD::DrawHUD()
{
	Super::DrawHUD();
	if (FParse::Param(FCommandLine::Get(), TEXT("Cinematic"))) return;   // clean frames for video capture
	if (ABruteFight* F = ABruteFight::Get()) F->DrawHUD(this, Canvas);   // the boss fight
	if (Canvas && Veil > 0.f)
	{   // startup: black until 20 smooth frames in a row (the first second's shader / streaming hitches stay hidden),
		// then a 0.4 s fade in; never longer than 4 s
		const float RealDt = FApp::GetDeltaTime();
		VeilT += RealDt;
		Smooth = RealDt < 1.f / 45.f ? Smooth + 1 : 0;
		if (Smooth >= 20 || VeilT > 4.f) bVeilDone = true;
		if (bVeilDone) Veil = FMath::Max(0.f, Veil - RealDt / 0.4f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, Veil), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	}
	if (Canvas && !BuildStamp.IsEmpty())
		DrawText(BuildStamp, FLinearColor(1.f, 1.f, 1.f, 0.55f), 12.f, Canvas->ClipY - 24.f, GEngine ? GEngine->GetSmallFont() : nullptr, 1.f);
	APlayerController* PC = GetOwningPlayerController();
	const ASpiderCharacter* Ch = PC ? Cast<ASpiderCharacter>(PC->GetPawn()) : nullptr;
	if (!Ch || !Canvas) return;
	const USpiderMovementComponent* SM = Ch->GetSpiderMovement();
	if (!SM) return;
	const double Now = GetWorld()->GetTimeSeconds();
	const float Dt = LastTime > 0.0 ? FMath::Clamp(float(Now - LastTime), 0.f, 0.1f) : 0.f;
	LastTime = Now;
	T += Dt;
	const float S = FMath::Clamp(Canvas->ClipY / 1080.f * 1.15f, 0.8f, 1.3f);
	const FSpiderZipPoint* Best = SM->GetZipTarget();
	if (SM->IsZipping()) Best = nullptr;

	// candidates: small dim rings
	if (!SM->IsZipping())
		for (const FSpiderZipPoint& P : SM->GetZipCandidates())
		{
			if (Best && &P == Best) continue;
			FVector2D Sc;
			if (!PC->ProjectWorldLocationToScreen(P.PosCm, Sc, false)) continue;
			const float R = (5.5f - FMath::Min(2.f, P.DistM / 25.f)) * S;
			Ring(Sc, R, 1.6f * S, 0.55f);
			Ring(Sc, 1.3f * S, 1.3f * S, 0.5f, true);
		}

	// highlighted target
	BestA += ((Best ? 1.f : 0.f) - BestA) * (1.f - FMath::Exp(-12.f * Dt));
	if (Best && FVector::DistSquared(Best->PosCm, LastBest) > 1.f) { Pop = 0.f; LastBest = Best->PosCm; }
	Pop = FMath::Min(1.f, Pop + Dt / 0.18f);
	if (!Best || BestA < 0.02f) return;
	FVector2D Sc;
	if (!PC->ProjectWorldLocationToScreen(Best->PosCm, Sc, false)) return;
	const float E = 1.f - FMath::Pow(1.f - Pop, 3.f);
	const float Pulse = 1.f + 0.06f * FMath::Sin(T * 6.f);
	const float R = (13.f - FMath::Min(4.f, Best->DistM / 15.f)) * S * (1.6f - 0.6f * E) * Pulse;
	const float A = BestA * (0.55f + 0.45f * E);
	Ring(Sc, R, 2.2f * S, 0.95f * A);
	Ring(Sc, 3.f * S, 2.f * S, 0.95f * A, true);
	const FLinearColor Col(1.f, 1.f, 1.f, 0.95f * A);
	const float Rot = T * 1.4f;
	for (int32 I = 0; I < 4; ++I)
	{
		const float An = Rot + I * PI / 2.f;
		const FVector2D D(FMath::Cos(An), FMath::Sin(An));
		const FVector2D P0 = Sc + D * (R + 3.f * S), P1 = Sc + D * (R + 8.f * S);
		DrawLine(P0.X, P0.Y, P1.X, P1.Y, Col, 2.4f * S);
	}
	Ring(Sc, R * 1.9f, 1.f * S, 0.25f * A * (0.5f + 0.5f * FMath::Sin(T * 3.f)));
}
