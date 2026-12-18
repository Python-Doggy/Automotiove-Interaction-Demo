// 三条测试赛道（零百 / 刹车 / 麋鹿）——全部运行时程序化搭建，
// 路面用「Road」材质、围栏与门架用「铁」、地坪用「墙」，与地图脚本尺寸一致。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TestTrackActor.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMesh;
class UMaterialInterface;
class UTextRenderComponent;
class UFont;

UENUM()
enum class ETestKind : uint8
{
	ZeroTo100 = 0,
	Braking = 1,
	Moose = 2
};

UCLASS()
class PANAMERATEST_API ATestTrackActor : public AActor
{
	GENERATED_BODY()

public:
	ATestTrackActor();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	FTransform GetStartTransform(ETestKind Kind) const;
	float GetRoadHalfWidth(ETestKind Kind) const;
	float GetGuardHalfWidth(ETestKind Kind) const;
	float GetTrackLength(ETestKind Kind) const;
	const TArray<FVector>& GetConeLocations(ETestKind Kind) const;

	/** 用模型的原始尺寸（scale=1 时的 cm）初始化麋鹿场地，内部会按测试缩放换算并重铺锥桶 */
	void SetVehicleSize(float WidthCm, float LengthCm);

	/** 测试态车身尺寸（cm），判定箱直接用这两个值 */
	float GetVehicleWidth() const { return VehicleWidth; }
	float GetVehicleLength() const { return VehicleLength; }

protected:
	struct FLane
	{
		FVector Origin = FVector::ZeroVector;
		float Length = 50000.0f;   // cm
		float RoadHalf = 200.0f;   // cm
		float GuardHalf = 190.0f;  // cm
		TArray<FVector> Cones;     // world space
	};

	void EnsureAssets();
	void ClearBuilt();
	void BuildAll();
	void BuildLane(FLane& Lane, ETestKind Kind);

	/** 按 ISO 3888-2 的五段式布局铺设麋鹿测试锥桶（A/B/C 区 + 两段过渡） */
	void BuildMooseCones(FLane& Lane);

	UInstancedStaticMeshComponent* MakeISM(USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Mat, bool bCastShadow = true, bool bCollide = false);
	void AddBox(UInstancedStaticMeshComponent* ISM, const FVector& Loc, const FVector& SizeMeters, const FRotator& Rot = FRotator::ZeroRotator);
	void AddMarker(USceneComponent* Parent, UInstancedStaticMeshComponent* Posts, const FVector& Loc, const FString& Label, float TextSize);
	void AddGantry(USceneComponent* Parent, UInstancedStaticMeshComponent* Iron, UInstancedStaticMeshComponent* Boards,
		float Y, float HalfRoad, const FString& Label);

	FLane Lanes[3];

	UPROPERTY()
	TObjectPtr<USceneComponent> Root;

	/** 麋鹿测试的锥桶 ISM 单独记一份，改尺寸时不用重建整条赛道 */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> MooseCones;

	UPROPERTY()
	TObjectPtr<USceneComponent> MooseRoot;

	/** 测试时车身缩放（展厅 1.0，测试 0.75），场地尺寸按它换算 */
	float TestCarScale = 0.75f;

	/** 场景里这台车在测试状态下的长 / 宽（cm） */
	float VehicleWidth = 193.7f * 0.75f;
	float VehicleLength = 504.9f * 0.75f;
	/** 真车（1:1）车宽，只用于 ISO 3888-2 的门宽公式；判定箱仍用上面的实测车身 */
	float CourseCarWidth = 193.7f;

	/** Fab 的交通锥自带橙 / 白两套材质，用了它就不要再用统一材质覆盖 */
	bool bFabCone = false;

	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> LaneRoots;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> AllMeshes;

	UPROPERTY()
	TArray<TObjectPtr<UTextRenderComponent>> AllTexts;

	UPROPERTY()
	TObjectPtr<UStaticMesh> PlaneMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> ConeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> RoadMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> IronMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> WallMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> WhiteMat;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ConeMat;

	UPROPERTY()
	TObjectPtr<UFont> SignFont;
};
