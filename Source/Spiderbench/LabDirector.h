// -AssetLab: the white-room asset lab. Builds a neutral studio (grid floor, white cyclorama, 1.8 m height pole, studio
// lights, Spider-Man standing beside every asset for scale) and photographs every city asset through a fixed list of
// test shots, one PNG each in Saved/AssetLab/shots/<category>/<asset>/<shot>.png:
//   people    turntable (0/90/180/270), one mid-clip side view per animation clip, deformation close-ups at the deepest
//             knee bend and the highest arm raise (times from Saved/AssetLab/measure.json, Tools/lab_measure.py)
//   vehicles  turntable, wheel close-ups at two spin angles (motion blur off), lights-on, six paint colours
//   props     turntable, lights-on
// -LabOnly=people|vehicles|props limits the run. Tools/lab_report.py turns the shots + measurements into the review.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LabDirector.generated.h"

class UCineCameraComponent;
class UStaticMeshComponent;
class UInstancedStaticMeshComponent;
class USkeletalMeshComponent;
class UDirectionalLightComponent;
class USkyLightComponent;
class UPostProcessComponent;
class UAnimSequence;
class UStaticMesh;
class USkeletalMesh;
class UMaterialParameterCollection;

UCLASS()
class SPIDERBENCH_API ALabDirector : public AActor
{
	GENERATED_BODY()

public:
	ALabDirector();
	virtual void Tick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EKind : uint8 { Person, Vehicle, Prop };
	struct FShot
	{
		EKind Kind = EKind::Prop;
		int32 Asset = 0;              // index into People / Statics
		FString Cat, Name, Tag;       // folder names and the shot id
		float Yaw = 0.f;              // subject turn (deg)
		FName Clip = NAME_None; float ClipT = 0.f;
		int32 Cam = 0;                // 0 full body / full object, 1 legs close-up, 2 arms close-up, 3 wheel close-up, 4 three-quarter
		float WheelAngle = 0.f, Night = 0.f;
		bool bPaints = false, bFirst = false;
	};
	struct FPerson { USkeletalMesh* Mesh = nullptr; FString Name; TArray<UAnimSequence*> Clips; };
	struct FStatic { UStaticMesh* Mesh = nullptr; FString Name; bool bVehicle = false; FVector Wheel = FVector::ZeroVector; };

	void BuildShots();
	void Setup(const FShot& S);
	void Capture(const FShot& S);

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<UCineCameraComponent> Cam;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Floor;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Wall;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cove;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Pole;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PoleTop;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Key;
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Rim;
	UPROPERTY() TObjectPtr<USkyLightComponent> Sky;
	UPROPERTY() TObjectPtr<UPostProcessComponent> Post;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> PersonComp;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> PropComp;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> CarComp;
	UPROPERTY() TObjectPtr<UMaterialParameterCollection> NightMPC;
	UPROPERTY() TArray<TObjectPtr<UObject>> KeepAlive;   // every loaded mesh / clip: People / Statics hold raw pointers the GC cannot see

	TArray<FPerson> People;
	TArray<FStatic> Statics;
	TArray<FShot> Shots;
	TSharedPtr<class FJsonObject> Measure;
	int32 Cur = -1, Wait = 0;
	float StartT = 0.f;
	FString OutDir;
};
