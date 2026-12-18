#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "CarShowcaseActor.h"
#include "ShowcaseGameMode.h"
#include "TestTrackActor.h"
#include "ShowcasePlayerController.generated.h"

class SShowcaseUI;
class AShowcasePawn;

UCLASS()
class PANAMERATEST_API AShowcasePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AShowcasePlayerController();

	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION() void ViewKey0();
	UFUNCTION() void ViewKey1();
	UFUNCTION() void ViewKey2();
	UFUNCTION() void ViewKey3();
	UFUNCTION() void ViewKey4();
	UFUNCTION() void ViewKey5();
	UFUNCTION() void KeyRestart();
	UFUNCTION() void KeyExitTest();
	UFUNCTION() void KeyResultOrExit();
	UFUNCTION() void KeyLights();
	UFUNCTION() void KeyToggleNight();

	// ---- 展台动作 ----
	void OnDoor(int32 Index);
	void OnHatch();
	void OnSpoiler();
	void OnHeadlights();
	void OnTurnLeft();
	void OnTurnRight();
	void OnHazard();
	void OnBrake();

	// ---- 展台状态 ----
	bool IsDoorOpen(int32 Index) const;
	bool IsHatchOpen() const;
	bool IsSpoilerUp() const;
	bool IsHeadlightsOn() const;
	bool IsBraking() const;
	ETurnMode GetTurnMode() const;

	void ApplyView(int32 Index);
	int32 GetView() const { return CurrentView; }

	FText GetStatusText() const;

	ACarShowcaseActor* GetCar() const;

	// ---- 测试赛道 ----
	void StartTest(ETestKind Kind);
	void ExitTest();
	void RestartTest();
	void ShowResult();

	/** 自动截图用：按住油门 / 松油门 */
	void DebugHoldThrottle(bool bIn) { bDebugThrottle = bIn; }
	void DebugHoldBrake(bool bIn) { bDebugBrake = bIn; }
	void DebugSteer(float v) { DebugSteerValue = v; }
	/** 自动验证用：车速达到该值时自动松油门、踩满刹车 */
	void DebugAutoBrakeAt(float Kph) { DebugAutoBrakeKph = Kph; }

	/** 自动截图用：直接结算（给一组成绩，走和 O 键完全一样的结算流程） */
	void DebugForceResult(float InEntrySpeed, float InValue);
	void SetNightMode(bool bNight);
	bool IsNightMode() const;

	/** 环境：白天 / 黑夜 / 黄昏 / 雨天 */
	void SetEnvMode(EShowcaseEnv InEnv);
	EShowcaseEnv GetEnvMode() const;
	EShowcaseEnv GetNextEnv() const;
	bool IsInTest() const { return bInTest; }
	bool IsAutoShot() const { return bAutoShot; }
	ETestKind GetTestKind() const { return TestKind; }

	bool HasResult() const { return bResultReady; }
	bool IsShowingResult() const { return bShowResult; }
	FText GetResultText() const;
	FText GetSpeedText() const;
	FText GetMetricText() const;
	FText GetHintText() const;
	FText GetTestTitleCN() const;
	FText GetTestTitleEN() const;

protected:
	void HandleOrbitInput(float DeltaSeconds);
	void TickTest(float DeltaSeconds);
	void ResetRunMetrics();
	void StartAutoShot();
	void TickAutoShot(float DeltaSeconds);
	void Shot(const FString& Name);

	UPROPERTY()
	TObjectPtr<ACarShowcaseActor> Car;

	UPROPERTY()
	TObjectPtr<AShowcasePawn> ShowcasePawn;

	UPROPERTY()
	TObjectPtr<ATestTrackActor> Track;

	TSharedPtr<SShowcaseUI> UI;

	int32 CurrentView = 0;

	// ---- 测试状态 ----
	ETestKind TestKind = ETestKind::ZeroTo100;
	bool bInTest = false;
	bool bResultReady = false;
	bool bShowResult = false;
	bool bTiming = false;
	bool bBrakeMeasuring = false;
	float TestTime = 0.0f;
	float EntrySpeed = 0.0f;
	float BrakeDistance = 0.0f;
	float BrakeStartTrip = 0.0f;
	float FinishTime = 0.0f;
	float MooseStartY = 0.0f;
	float BlinkTime = 0.0f;

	// ABS 状态机：>80 km/h 急刹触发 → 常亮 1s → 0.1s 频闪 → 2s 后加双闪 → 车速 <10 收尾
	bool bAbsActive = false;
	bool bAbsLocked = false;
	bool bHazardLatch = false;
	bool bHazardOn = false;
	bool bSpoilerRaised = false;
	float AbsTime = 0.0f;
	int32 ConeHits = 0;
	/** 每个锥桶是否已经撞过（锥桶数量会随 ISO 场地变化，不能用位掩码） */
	TArray<uint8> ConeHit;

	/** 判定箱：测试态车身的半宽 / 半长 / 全高（cm），锥桶撞到车身包围盒才算撞倒 */
	float CarBoxHalfWidth = 72.6f;
	float CarBoxHalfLength = 189.3f;
	float CarBoxHeight = 106.4f;

	// ---- 自动演示 / 截图 ----
	struct FShotStep
	{
		float Wait = 1.0f;
		TFunction<void()> Action;
	};

	bool bDebugThrottle = false;
	float DebugAutoBrakeKph = 0.0f;
	bool bDebugBrake = false;
	float DebugSteerValue = 0.0f;
	bool bAutoShot = false;
	TArray<FShotStep> ShotSteps;
	int32 ShotIndex = 0;
	float ShotTimer = 0.0f;
};
