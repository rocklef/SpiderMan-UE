#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "SpiderGameMode.generated.h"

UCLASS()
class SPIDERBENCH_API ASpiderGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASpiderGameMode();
	virtual void RestartPlayer(AController* NewPlayer) override;
	virtual void BeginPlay() override;

private:
	void EnsureCity();
};
