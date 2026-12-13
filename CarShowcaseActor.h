// 帕拉梅拉展台车 —— 所有部件都绕「骨骼自己的头」旋转，
// 因为美术在绑骨时就是把骨骼放在铰链位置上的（车门在门轴、尾门在车顶后沿、尾翼在翼片前缘）。
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CarShowcaseActor.generated.h"

class UPoseableMeshComponent;
class UPointLightComponent;
class USpotLightComponent;
class UMaterialInstanceDynamic;

UENUM()
enum class ETurnMode : uint8
{
	Off = 0,
	Left = 1,
	Right = 2,
	Hazard = 3
};

/** 车漆颜色预设：只改基础色，金属度 / 粗糙度 / 清漆都不动 */
UENUM(BlueprintType)
enum class ECarPaint : uint8
{
	White = 0,
	Silver = 1,
	Blue = 2,
	Black = 3,
	Red = 4
};

UCLASS()
class PANAMERATEST_API ACarShowcaseActor : public AActor
{
	GENERATED_BODY()

public:
	ACarShowcaseActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	// ---------------- 交互 ----------------
	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void ToggleDoor(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void ToggleHatch();

	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void ToggleSpoiler();

	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void ToggleHeadlights();

	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void ToggleTurnLeft();

	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void ToggleTurnRight();

	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void ToggleHazard();

	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void ToggleBrake();

	// ---------------- 状态 ----------------
	bool IsDoorOpen(int32 Index) const;
	bool IsHatchOpen() const { return bHatchOpen; }
	bool IsSpoilerUp() const { return bSpoilerUp; }
	bool AreHeadlightsOn() const { return bHeadlights; }
	bool IsBraking() const { return bBrake; }
	ETurnMode GetTurnMode() const { return TurnMode; }
	bool IsBlinkOn() const { return bBlinkOn; }

	// ---------------- 自动演示用 ----------------
	void SetHeadlights(bool bOn);
	void SetHatchOpen(bool bOn);
	void SetSpoilerUp(bool bOn);
	void SetBrake(bool bOn);
	void SetTurnMode(ETurnMode Mode);
	void SetFastBlink(bool bFast) { bFastBlink = bFast; }
	void SetDoorOpen(int32 Index, bool bOpen);

	// ---------------- 车漆 ----------------
	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void SetPaintColor(ECarPaint InColor);
	ECarPaint GetPaintColor() const { return PaintColor; }

	// ---------------- 驾驶（测试赛道） ----------------
	void SetDriveMode(bool bOn);
	void ResetDrivePose(const FTransform& Pose);
	void DriveStep(float DeltaSeconds, float Throttle, float Steer, float BrakeInput);
	// 天气（雨天湿滑）对动力/制动的影响系数：1.0 = 干燥
	void SetWeatherScale(float InAccelScale, float InBrakeScale)
	{
		AccelScale = InAccelScale;
		BrakeScale = InBrakeScale;
	}
	float GetSpeedKph() const { return FMath::Abs(SpeedCmS) * 0.036f; }
	float GetTripMeters() const { return TripCm * 0.01f; }
	bool IsDriveMode() const { return bDriveMode; }
	void DebugSetSpeed(float Kph) { SpeedCmS = Kph / 0.036f; }

protected:
	struct FWheelState
	{
		FName Bone;
		FTransform Base = FTransform::Identity;
		bool bFront = false;
		float Radius = 36.0f;
	};

	struct FDoorState
	{
		FName Bone;
		float Sign = 1.0f;
		float MaxAngle = 60.0f;
		float Current = 0.0f;
		bool bOpen = false;
		FTransform Base = FTransform::Identity;
	};

	UPROPERTY()
	TObjectPtr<UPoseableMeshComponent> CarMesh;

	UPROPERTY()
	TObjectPtr<USpotLightComponent> HeadlightL;

	UPROPERTY()
	TObjectPtr<USpotLightComponent> HeadlightR;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> TaillightL;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> TaillightR;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> TurnFL;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> TurnFR;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> TurnRL;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> TurnRR;

	/** 高位刹车灯补光（尾门顶部） */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> BrakeFill;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> HeadGlowL;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> HeadGlowR;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> HeadPoolL;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> HeadPoolR;

private:
	void SetupBones();
	void SetupMaterials();
	void LayoutLights();
	void ApplyBones(float DeltaSeconds);
	void UpdateLights();

	/** 把骨骼绕组件空间的 Pivot 旋转 WorldRot */
	void RotateBoneAround(FName Bone, const FTransform& Base, const FQuat& WorldRot, const FVector& PivotComp);

	void SetEmissive(const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Mats, const FLinearColor& Color);

	void ApplyTurnMode(ETurnMode Mode);

	TArray<FDoorState> Doors;
	TArray<FWheelState> Wheels;

	FName HatchBone = FName(TEXT("Hatch_Rear"));
	FName SpoilerBone = FName(TEXT("Spoiler_01_Center"));
	FTransform HatchBase;
	FTransform SpoilerBase;
	bool bHasHatch = false;
	bool bHasSpoiler = false;

	float HatchCurrent = 0.0f;
	float SpoilerCurrent = 0.0f;

	bool bHatchOpen = false;
	bool bSpoilerUp = false;
	bool bHeadlights = false;
	bool bBrake = false;
	ETurnMode TurnMode = ETurnMode::Off;

	// 驾驶状态
	bool bDriveMode = false;
	float SpeedCmS = 0.0f;
	float AccelScale = 1.0f;
	float BrakeScale = 1.0f;
	float SteerAngle = 0.0f;
	float WheelSpin = 0.0f;
	float TripCm = 0.0f;

	float BlinkTimer = 0.0f;
	bool bBlinkOn = false;
	bool bFastBlink = false;

	FVector CarForward = FVector(0, 1, 0);
	FVector CarRight = FVector(-1, 0, 0);
	FVector CarUp = FVector(0, 0, 1);
	FVector BoundsCenter = FVector::ZeroVector;
	FVector BoundsExtent = FVector(100, 240, 70);

	TArray<TObjectPtr<UMaterialInstanceDynamic>> HeadMats;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TailMats;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TurnLMats;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TurnRMats;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> HighMountMats;
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PaintMats;
	ECarPaint PaintColor = ECarPaint::White;
	FLinearColor PaintWhite = FLinearColor(0.82f, 0.83f, 0.84f, 1.0f);
};


