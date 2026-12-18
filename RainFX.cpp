#include "RainFX.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

ARainFX::ARainFX()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Streaks = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Streaks"));
	Streaks->SetupAttachment(Root);
	Streaks->SetMobility(EComponentMobility::Movable);
	Streaks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Streaks->SetCastShadow(false);
	Streaks->bCastDynamicShadow = false;
	Streaks->bAffectDynamicIndirectLighting = false;
	Streaks->bAffectDistanceFieldLighting = false;
	Streaks->SetCanEverAffectNavigation(false);
	Streaks->SetGenerateOverlapEvents(false);
}

void ARainFX::Setup(UMaterialInterface* BaseMat)
{
	if (bBuilt || !Streaks)
	{
		return;
	}

	StreakMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube1.Cube1"));
	if (!StreakMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Rain] 找不到 Cube 网格，雨丝跳过"));
		return;
	}

	Streaks->SetStaticMesh(StreakMesh);
	Streaks->SetCullDistances(0, 0);

	if (BaseMat)
	{
		RainMat = UMaterialInstanceDynamic::Create(BaseMat, this);
		if (RainMat)
		{
			// 雨丝：几乎不吃光，靠一点点自发光保证在任何环境下都能看见一丝亮
			RainMat->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.13f, 0.14f, 0.16f));
			RainMat->SetScalarParameterValue(TEXT("Roughness"), 0.85f);
			RainMat->SetScalarParameterValue(TEXT("Metallic"), 0.0f);
			RainMat->SetVectorParameterValue(TEXT("Emissive"), FLinearColor(0.05f, 0.065f, 0.09f));
			Streaks->SetMaterial(0, RainMat);
		}
	}

	bBuilt = true;
	Rebuild();
}

void ARainFX::SetRainAmount(float InAmount)
{
	Amount = FMath::Clamp(InAmount, 0.0f, 1.0f);
	const int32 NewCount = FMath::RoundToInt(FMath::Lerp(1200.0f, float(MaxCount), Amount));
	if (NewCount != LiveCount)
	{
		LiveCount = NewCount;
		if (bBuilt)
		{
			Rebuild();
		}
	}
}

void ARainFX::Rebuild()
{
	if (!Streaks || !bBuilt)
	{
		return;
	}

	Streaks->ClearInstances();
	Offsets.Reset();
	Rots.Reset();
	Scales.Reset();
	Speeds.Reset();

	FRandomStream Rnd(20261206);
	Offsets.Reserve(LiveCount);
	Rots.Reserve(LiveCount);
	Scales.Reserve(LiveCount);
	Speeds.Reserve(LiveCount);

	for (int32 i = 0; i < LiveCount; ++i)
	{
		// 盒内均匀撒点，但偏向镜头附近，远处不浪费实例
		const FVector R(Rnd.FRandRange(-1.0f, 1.0f), Rnd.FRandRange(-1.0f, 1.0f), Rnd.FRandRange(-1.0f, 1.0f));
		const FVector P(R.X * HalfExtent.X * 0.92f, R.Y * HalfExtent.Y * 0.92f, R.Z * HalfExtent.Z);

		const float Speed = Rnd.FRandRange(1050.0f, 1750.0f);
		const FVector Vel(Wind.X, Wind.Y, -Speed);
		const FQuat Rot = FQuat::FindBetweenNormals(FVector::UpVector, Vel.GetSafeNormal());

		const float Len = Rnd.FRandRange(0.65f, 1.10f);   // 65~110cm
		const float Wide = Rnd.FRandRange(0.006f, 0.011f); // 0.6~1.1cm

		Offsets.Add(P);
		Rots.Add(Rot);
		Scales.Add(FVector(Wide, Wide, Len));
		Speeds.Add(Speed);

		Streaks->AddInstance(FTransform(Rot, P, FVector(Wide, Wide, Len)));
	}

	Xforms.Init(FTransform::Identity, LiveCount);
	UE_LOG(LogTemp, Log, TEXT("[Rain] 雨丝实例 %d"), LiveCount);
}

void ARainFX::SetRainActive(bool bInActive)
{
	bActive = bInActive;
	SetActorHiddenInGame(!bInActive);
	SetActorTickEnabled(bInActive);
	if (Streaks)
	{
		Streaks->SetVisibility(bInActive, true);
	}
}

void ARainFX::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bActive || !bBuilt || !Streaks || Offsets.Num() == 0)
	{
		return;
	}

	// 整个雨盒挂在镜头上，盒内坐标自己循环，永远看不到边界
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		SetActorLocation(Cam->GetCameraLocation());
	}

	const float Dt = FMath::Min(DeltaSeconds, 0.05f);
	const FVector WindStep(Wind * Dt);

	for (int32 i = 0; i < Offsets.Num(); ++i)
	{
		FVector& P = Offsets[i];

		P.Z -= Speeds[i] * Dt;
		P.X += WindStep.X;
		P.Y += WindStep.Y;

		if (P.Z < -HalfExtent.Z)
		{
			P.Z += HalfExtent.Z * 2.0f;
		}
		if (P.X > HalfExtent.X)
		{
			P.X -= HalfExtent.X * 2.0f;
		}
		else if (P.X < -HalfExtent.X)
		{
			P.X += HalfExtent.X * 2.0f;
		}
		if (P.Y > HalfExtent.Y)
		{
			P.Y -= HalfExtent.Y * 2.0f;
		}
		else if (P.Y < -HalfExtent.Y)
		{
			P.Y += HalfExtent.Y * 2.0f;
		}

		Xforms[i] = FTransform(Rots[i], P, Scales[i]);
	}

	Streaks->BatchUpdateInstancesTransforms(0, Xforms, false, false, true);
}
