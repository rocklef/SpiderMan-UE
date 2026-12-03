// Procedural greybox Manhattan for tuning the swing: a street grid with long east-west blocks, contiguous street walls,
// podium towers toward midtown (the origin), rooftop water towers, and its own sun / sky / fog so any empty map works.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GreyboxCity.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMeshComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class USkyAtmosphereComponent;
class UExponentialHeightFogComponent;
class UPostProcessComponent;

UCLASS()
class SPIDERBENCH_API AGreyboxCity : public AActor
{
	GENERATED_BODY()

public:
	AGreyboxCity();
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(EditAnywhere, Category = "City") int32 Seed = 7;
	UPROPERTY(EditAnywhere, Category = "City") int32 BlocksX = 16;      // north-south count (+X = north)
	UPROPERTY(EditAnywhere, Category = "City") int32 BlocksY = 6;       // east-west count
	UPROPERTY(EditAnywhere, Category = "City") float BlockX = 70.f;     // m, block depth between streets
	UPROPERTY(EditAnywhere, Category = "City") float BlockY = 180.f;    // m, block length between avenues
	UPROPERTY(EditAnywhere, Category = "City") float StreetWidth = 18.f;
	UPROPERTY(EditAnywhere, Category = "City") float AvenueWidth = 30.f;
	// false: only the sun / sky / fog (the City map uses the imported browser city instead of grey boxes)
	UPROPERTY(EditAnywhere, Category = "City") bool bGreyboxGeometry = true;

private:
	void Build();

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ground;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Buildings;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Sidewalks;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UHierarchicalInstancedStaticMeshComponent> WaterTowers;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USkyAtmosphereComponent> Atmosphere;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UPostProcessComponent> Grade;
};
