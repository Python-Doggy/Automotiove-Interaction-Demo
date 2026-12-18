#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ShowcasePawn.generated.h"

class UCameraComponent;

/** 纯相机载体：绕车辆做轨道运动，支持预设机位 */
UCLASS()
class PANAMERATEST_API AShowcasePawn : public APawn
{
	GENERATED_BODY()

public:
	AShowcasePawn();

	virtual void Tick(float DeltaSeconds) override;

	void Orbit(float DeltaYaw, float DeltaPitch);
	void Zoom(float Delta);
	void ApplyPreset(int32 Index);

	/** 调试用：直接把轨道机位吸附到指定支点/角度，用于俯视核对场地布置 */
	void DebugLookAt(const FVector& InPivot, float InYaw, float InPitch, float InDistance);

	/** 切到第三人称追车镜头 */
	void StartChase(AActor* InTarget);
	void StopChase();
	bool IsChasing() const { return ChaseTarget.IsValid(); }

	/** 结算运镜：车后远处缓慢推进到近景（对标 E:\Render\结算运镜.mkv） */
	void StartResultCine(AActor* InTarget, float Duration);
	void SnapCineEnd() { CineTime = CineDuration; }
	void StopResultCine();
	bool IsInCine() const { return bCine; }

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

private:
	TWeakObjectPtr<AActor> ChaseTarget;
	FVector ChaseLocation = FVector::ZeroVector;
	FVector ChaseLookAt = FVector::ZeroVector;
	float ChaseYaw = 0.0f;
	bool bChaseInit = false;

	TWeakObjectPtr<AActor> CineTarget;
	bool bCine = false;
	float CineTime = 0.0f;
	float CineDuration = 5.0f;
	FVector CineStartLoc = FVector::ZeroVector;
	FVector CineEndLoc = FVector::ZeroVector;
	FVector CineLookAt = FVector::ZeroVector;
	FVector CineLookAtEnd = FVector::ZeroVector;
	FVector CineAnchor = FVector::ZeroVector;

	FVector Pivot = FVector(0.0f, 10.0f, 92.0f);
	FVector TargetPivot = FVector(0.0f, 10.0f, 92.0f);

	float Yaw = 40.0f;
	float Pitch = 12.0f;
	float Distance = 1180.0f;

	float TargetYaw = 40.0f;
	float TargetPitch = 12.0f;
	float TargetDistance = 1180.0f;
};
