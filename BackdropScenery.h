// 远景层：车头方向的城市天际线、车尾方向的山脊，以及演示模式下的反光水面与波光。
// 全部程序化 + 实例化，不依赖任何贴图资产；远近差异本身就是视差。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BackdropScenery.generated.h"

class UInstancedStaticMeshComponent;
class USceneComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;

UCLASS()
class PANAMERATEST_API ABackdropScenery : public AActor
{
	GENERATED_BODY()

public:
	ABackdropScenery();

	virtual void Tick(float DeltaSeconds) override;

	/** StudioBase 传 M_Studio，所有远景材质都由它派生 */
	void Setup(UMaterialInterface* StudioBase);

	/** 0=白天 1=黑夜 2=黄昏 3=雨天 */
	void ApplyEnv(int32 EnvIndex);

	/** 水面与波光只在演示模式露出来，测试赛道下要藏掉 */
	void SetWaterVisible(bool bVisible);

private:
	UInstancedStaticMeshComponent* MakeISM(const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Mat);
	UMaterialInstanceDynamic* MakeMat(UMaterialInterface* Base, const FLinearColor& BaseColor, float Rough, float Metal, const FLinearColor& Emissive);

	void BuildCity();
	void BuildHills();
	void BuildWater();
	void BuildGlints();

	void LogMaterialParams();

	void RefreshBounds();

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CityFar;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CityMid;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CityNear;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CitySide;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> CityLights;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> HillFar;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> HillNear;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> WaterSurface;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> GlintGroups;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatCityFar;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatCityMid;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatCityNear;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatCitySide;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatCityLights;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatHillFar;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatHillNear;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatWater;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> MatGlints;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> StudioMatBase;

	float Time = 0.0f;
	float GlintPower = 0.5f;
	int32 CurEnv = 0;
	bool bBuilt = false;
	bool bWaterOn = true;
};
