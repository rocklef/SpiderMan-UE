#include "SpiderGameMode.h"
#include "SpiderCharacter.h"
#include "SpiderHUD.h"
#include "GreyboxCity.h"
#include "CityLife.h"
#include "StreetProps.h"
#include "TrailerDirector.h"
#include "LabDirector.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"

ASpiderGameMode::ASpiderGameMode()
{
	DefaultPawnClass = ASpiderCharacter::StaticClass();
	HUDClass = ASpiderHUD::StaticClass();   // zip-point reticles
}

void ASpiderGameMode::EnsureCity()
{
	if (FParse::Param(FCommandLine::Get(), TEXT("AssetLab"))) return;   // the white-room lab has no city
	if (TActorIterator<AGreyboxCity>(GetWorld())) return;
	GetWorld()->SpawnActor<AGreyboxCity>(FVector::ZeroVector, FRotator::ZeroRotator);
}

void ASpiderGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (FParse::Param(FCommandLine::Get(), TEXT("AssetLab")))
	{   // -AssetLab (on the Greybox map): clear the map's greybox city, build the white-room lab instead
		for (TActorIterator<AGreyboxCity> It(GetWorld()); It; ++It) It->Destroy();
		GetWorld()->SpawnActor<ALabDirector>(FVector::ZeroVector, FRotator::ZeroRotator);
		return;
	}
	// traffic + pedestrians on the imported browser city (its road network lives in Data/citylife.json)
	if (GetWorld()->GetMapName().Contains(TEXT("City")) && !FParse::Param(FCommandLine::Get(), TEXT("NoLife")) && !TActorIterator<ACityLife>(GetWorld()))
		GetWorld()->SpawnActor<ACityLife>(FVector::ZeroVector, FRotator::ZeroRotator);
	// street furniture at the browser game's own placements (Data/props_browser.json); -NoProps leaves it out
	if (GetWorld()->GetMapName().Contains(TEXT("City")) && !FParse::Param(FCommandLine::Get(), TEXT("NoProps")) && !TActorIterator<AStreetProps>(GetWorld()))
		GetWorld()->SpawnActor<AStreetProps>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (FParse::Param(FCommandLine::Get(), TEXT("Trailer")))   // cinematic capture director (TrailerDirector.h)
		GetWorld()->SpawnActor<ATrailerDirector>(FVector::ZeroVector, FRotator::ZeroRotator);
}

void ASpiderGameMode::RestartPlayer(AController* NewPlayer)
{
	EnsureCity();
	// without a PlayerStart in the map, start at the midtown intersection looking up the avenue
	if (NewPlayer && !TActorIterator<APlayerStart>(GetWorld()))
	{
		RestartPlayerAtTransform(NewPlayer, FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, 120.f)));
		return;
	}
	Super::RestartPlayer(NewPlayer);
}
