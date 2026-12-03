#include "GreyboxCity.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace { constexpr float M = 100.f; }

AGreyboxCity::AGreyboxCity()
{
	PrimaryActorTick.bCanEverTick = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Grid(TEXT("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	auto MakeHism = [&](const TCHAR* Name, UStaticMesh* Mesh)
	{
		UHierarchicalInstancedStaticMeshComponent* C = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetStaticMesh(Mesh);
		if (Grid.Succeeded()) C->SetMaterial(0, Grid.Object);
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		return C;
	};
	Buildings = MakeHism(TEXT("Buildings"), Cube.Object);
	Sidewalks = MakeHism(TEXT("Sidewalks"), Cube.Object);
	WaterTowers = MakeHism(TEXT("WaterTowers"), Cylinder.Object);

	Ground = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ground"));
	Ground->SetupAttachment(Root);
	Ground->SetStaticMesh(Cube.Object);
	if (Grid.Succeeded()) Ground->SetMaterial(0, Grid.Object);
	Ground->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	// the browser's sun (render/sky.js: elevation 44, azimuth 70 from +X toward +Z = Unreal yaw 70 + 180, pointing
	// down): high enough for crisp sunlit / shaded facades, slightly warm. A low sun with a strong sky fill and haze
	// washed the whole city into one flat blue-white.
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(Root);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetRelativeRotation(FRotator(-44.f, -110.f, 0.f));
	Sun->SetIntensity(10.f);
	Sun->SetUseTemperature(true);
	Sun->SetTemperature(5600.f);
	Sun->SetAtmosphereSunLight(true);

	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(Root);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.f);    // shade reads as shade (was 1.6: sun and shade nearly the same)

	Atmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
	Atmosphere->SetupAttachment(Root);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(Root);
	Fog->SetFogDensity(0.0015f);   // a light grey-blue distance haze, not a white veil over the near blocks
	Fog->SetFogHeightFalloff(0.12f);

	// a touch more colour and contrast, warmer white balance (the browser grades toward warm golden light)
	Grade = CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grade"));
	Grade->SetupAttachment(Root);
	Grade->bUnbound = true;
	FPostProcessSettings& PP = Grade->Settings;
	PP.bOverride_ColorSaturation = true; PP.ColorSaturation = FVector4(1.12f, 1.12f, 1.12f, 1.f);
	PP.bOverride_ColorContrast = true;   PP.ColorContrast = FVector4(1.08f, 1.08f, 1.08f, 1.f);
	PP.bOverride_WhiteTemp = true;       PP.WhiteTemp = 6900.f;
}

void AGreyboxCity::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void AGreyboxCity::Build()
{
	FRandomStream R(Seed);
	TArray<FTransform> B, S, W;
	auto Box = [](TArray<FTransform>& Out, const FVector& Center, const FVector& Size)
	{   // engine cube / cylinder are 1 m with a centred pivot, so scale = size in metres
		Out.Add(FTransform(FRotator::ZeroRotator, Center * M, Size));
	};

	const float PX = BlockX + StreetWidth, PY = BlockY + AvenueWidth;
	const float MaxD = 0.5f * FVector2D(BlocksX * PX, BlocksY * PY).Size();
	for (int32 I = 0; I < BlocksX; ++I)
		for (int32 J = 0; J < BlocksY; ++J)
		{
			// the origin is a street / avenue intersection
			const float Cx = (I + 0.5f - BlocksX * 0.5f) * PX, Cy = (J + 0.5f - BlocksY * 0.5f) * PY;
			Box(S, FVector(Cx, Cy, 0.075f), FVector(BlockX, BlockY, 0.15f));
			const float Midtown = 1.f - FMath::Clamp(FVector2D(Cx, Cy).Size() / (MaxD * 0.6f), 0.f, 1.f);
			const int32 NX = 2, NY = R.RandRange(3, 5);
			const float LotX = BlockX / NX, LotY = BlockY / NY;
			for (int32 A = 0; A < NX; ++A)
				for (int32 C = 0; C < NY; ++C)
				{
					const float Lx = Cx - BlockX * 0.5f + (A + 0.5f) * LotX;
					const float Ly = Cy - BlockY * 0.5f + (C + 0.5f) * LotY;
					const float Sx = LotX - R.FRandRange(0.3f, 1.5f), Sy = LotY - R.FRandRange(0.3f, 3.f);
					float H = FMath::Lerp(16.f, 55.f, FMath::Pow(R.FRand(), 1.6f)) * (0.75f + 0.6f * Midtown);
					if (R.FRand() < 0.05f + 0.25f * Midtown) H = R.FRandRange(90.f, 230.f) * (0.6f + 0.4f * Midtown);
					if (H > 80.f)
					{   // podium + set-back tower
						const float Pod = R.FRandRange(18.f, 32.f), K = R.FRandRange(0.6f, 0.82f);
						Box(B, FVector(Lx, Ly, Pod * 0.5f), FVector(Sx, Sy, Pod));
						Box(B, FVector(Lx, Ly, H * 0.5f), FVector(Sx * K, Sy * K, H));
					}
					else
					{
						Box(B, FVector(Lx, Ly, H * 0.5f), FVector(Sx, Sy, H));
						if (R.FRand() < 0.3f)
						{
							const FVector Off(R.FRandRange(-0.25f, 0.25f) * Sx, R.FRandRange(-0.25f, 0.25f) * Sy, 0.f);
							Box(W, FVector(Lx, Ly, H + 3.5f) + Off, FVector(4.f, 4.f, 4.f));
						}
					}
				}
		}

	Buildings->ClearInstances();
	Sidewalks->ClearInstances();
	WaterTowers->ClearInstances();
	Ground->SetVisibility(bGreyboxGeometry);
	Ground->SetCollisionEnabled(bGreyboxGeometry ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (!bGreyboxGeometry) return;
	Buildings->AddInstances(B, false);
	Sidewalks->AddInstances(S, false);
	WaterTowers->AddInstances(W, false);
	Ground->SetRelativeLocation(FVector(0.f, 0.f, -0.5f * M));
	Ground->SetRelativeScale3D(FVector(BlocksX * PX + 600.f, BlocksY * PY + 600.f, 1.f));
}
