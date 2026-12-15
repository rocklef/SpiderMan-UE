// Street furniture on the imported browser city, at the browser game's own placements (Data/props_browser.json: per prop
// pool, [x, y, z, ry] in browser metres, dumped from src/world/props.js buildProps). Each pool is drawn with realistic
// scanned props where Patch's library has one (/Game/CityLife/PropsHQ: Poly Haven, CC0) and with the browser's own
// low-poly models elsewhere (/Game/CityLife/Props), one hierarchical instanced mesh per part, distance culled.
// Browser (x, y, z) -> UE (x, z, y) * 100; browser yaw ry -> UE yaw -ry (deg); both prop kinds face the roadway along
// local +Y (browser local +z), so one rule places them all.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "StreetProps.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;

UCLASS()
class SPIDERBENCH_API AStreetProps : public AActor
{
	GENERATED_BODY()

public:
	AStreetProps();
	// the boss fight (BruteFight.h): props within R of P come off the street, handed back to be thrown about
	struct FSmashed { UStaticMesh* Mesh = nullptr; TArray<UMaterialInterface*> Mats; FTransform T; };
	int32 SmashAround(const FVector& P, float R, int32 Max, TArray<FSmashed>& Out);

protected:
	virtual void BeginPlay() override;

private:
	UHierarchicalInstancedStaticMeshComponent* Comp(const FString& MeshPath, float CullM);

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TMap<FString, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> Comps;
	TMap<FString, TArray<FTransform>> Pending;
};
