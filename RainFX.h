#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RainFX.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USceneComponent;
class UStaticMesh;

/**
 * 轻度降雨：一大团细长雨丝在一个跟随摄像机的盒子里下落并循环。
 * 每帧只做一次批量实例变换更新，开销很小；盒子随镜头走，所以永远看不到边界。
 */
UCLASS()
class PANAMERATEST_API ARainFX : public AActor
{
	GENERATED_BODY()

public:
	ARainFX();

	virtual void Tick(float DeltaSeconds) override;

	/** 建实例、给材质 */
	void Setup(UMaterialInterface* BaseMat);

	void SetRainActive(bool bInActive);
	bool IsRainActive() const { return bActive; }

	/** 雨量：0 = 毛毛雨，1 = 中雨 */
	void SetRainAmount(float InAmount);

private:
	void Rebuild();

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Streaks;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> RainMat;

	UPROPERTY()
	TObjectPtr<UStaticMesh> StreakMesh;

	TArray<FVector> Offsets;
	TArray<FQuat> Rots;
	TArray<FVector> Scales;
	TArray<float> Speeds;
	TArray<FTransform> Xforms;

	bool bActive = false;
	bool bBuilt = false;
	int32 MaxCount = 4400;
	int32 LiveCount = 2400;
	float Amount = 0.45f;

	FVector HalfExtent = FVector(1300.0f, 1300.0f, 1000.0f);
	FVector Wind = FVector(180.0f, 60.0f, 0.0f);
};
