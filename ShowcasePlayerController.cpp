#include "ShowcasePlayerController.h"

#include "CarShowcaseActor.h"
#include "ShowcasePawn.h"
#include "ShowcaseUI.h"
#include "ShowcaseGameMode.h"
#include "TestTrackActor.h"
#include "EngineUtils.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

AShowcasePlayerController::AShowcasePlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;
}

void AShowcasePlayerController::BeginPlay()
{
	Super::BeginPlay();

	Car = Cast<ACarShowcaseActor>(UGameplayStatics::GetActorOfClass(GetWorld(), ACarShowcaseActor::StaticClass()));
	Track = Cast<ATestTrackActor>(UGameplayStatics::GetActorOfClass(GetWorld(), ATestTrackActor::StaticClass()));
	ShowcasePawn = Cast<AShowcasePawn>(GetPawn());

	if (IsLocalController())
	{
		bShowMouseCursor = true;

		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);

		if (GEngine && GEngine->GameViewport)
		{
			UI = SNew(SShowcaseUI).Controller(this);
			GEngine->GameViewport->AddViewportWidgetContent(UI.ToSharedRef(), 10);
		}
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("autoshot")))
	{
		StartAutoShot();
	}
}

void AShowcasePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	InputComponent->BindAxis(TEXT("OrbitYaw"));
	InputComponent->BindAxis(TEXT("OrbitPitch"));
	InputComponent->BindAxis(TEXT("Zoom"));

	// 键盘统一在 Tick 里轮询（WasInputKeyJustPressed）：
	// 本工程是 Enhanced Input，InputComponent->BindKey 的旧式绑定收不到按键，
	// 之前 L / O 按了没反应就是这个原因。WASD 一直能用，因为它们是轮询的。
}

void AShowcasePlayerController::ViewKey0() { ApplyView(0); }
void AShowcasePlayerController::ViewKey1() { ApplyView(1); }
void AShowcasePlayerController::ViewKey2() { ApplyView(2); }
void AShowcasePlayerController::ViewKey3() { ApplyView(3); }
void AShowcasePlayerController::ViewKey4() { ApplyView(4); }
void AShowcasePlayerController::ViewKey5() { ApplyView(5); }

void AShowcasePlayerController::KeyRestart()
{
	if (bInTest)
	{
		RestartTest();
	}
}

void AShowcasePlayerController::KeyExitTest()
{
	if (bInTest)
	{
		ExitTest();
	}
}

void AShowcasePlayerController::KeyResultOrExit()
{
	if (!bInTest)
	{
		return;
	}
	// O：跑完 → 结算（镜头推进 + 中央成绩）；结算中 → 回展台；没跑完 → 直接退
	if (bShowResult)
	{
		ExitTest();
	}
	else if (bResultReady)
	{
		ShowResult();
	}
	else
	{
		ExitTest();
	}
}

void AShowcasePlayerController::KeyLights()
{
	if (Car)
	{
		Car->SetHeadlights(!Car->AreHeadlightsOn());
	}
}

void AShowcasePlayerController::KeyToggleNight()
{
	// N 键循环：白天 → 黑夜 → 黄昏 → 雨天 → 白天
	SetEnvMode(GetNextEnv());
}

void AShowcasePlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!Car)
	{
		Car = Cast<ACarShowcaseActor>(UGameplayStatics::GetActorOfClass(GetWorld(), ACarShowcaseActor::StaticClass()));
	}
	if (!Track)
	{
		Track = Cast<ATestTrackActor>(UGameplayStatics::GetActorOfClass(GetWorld(), ATestTrackActor::StaticClass()));
	}

	// ---- 键盘（轮询，见 SetupInputComponent 里的说明）----
	if (WasInputKeyJustPressed(EKeys::One)) { ViewKey0(); }
	if (WasInputKeyJustPressed(EKeys::Two)) { ViewKey1(); }
	if (WasInputKeyJustPressed(EKeys::Three)) { ViewKey2(); }
	if (WasInputKeyJustPressed(EKeys::Four)) { ViewKey3(); }
	if (WasInputKeyJustPressed(EKeys::Five)) { ViewKey4(); }
	if (WasInputKeyJustPressed(EKeys::Six)) { ViewKey5(); }
	if (WasInputKeyJustPressed(EKeys::L)) { KeyLights(); }
	if (WasInputKeyJustPressed(EKeys::O)) { UE_LOG(LogTemp, Warning, TEXT("[Key] O")); KeyResultOrExit(); }
	if (WasInputKeyJustPressed(EKeys::R)) { KeyRestart(); }
	if (WasInputKeyJustPressed(EKeys::N)) { KeyToggleNight(); }
	if (WasInputKeyJustPressed(EKeys::Escape)) { UE_LOG(LogTemp, Warning, TEXT("[Key] ESC")); KeyExitTest(); }

	if (bInTest)
	{
		TickTest(DeltaSeconds);
	}
	else
	{
		HandleOrbitInput(DeltaSeconds);
	}

	if (bAutoShot)
	{
		TickAutoShot(DeltaSeconds);
	}
}

void AShowcasePlayerController::HandleOrbitInput(float DeltaSeconds)
{
	if (!ShowcasePawn)
	{
		ShowcasePawn = Cast<AShowcasePawn>(GetPawn());
	}
	if (!ShowcasePawn)
	{
		return;
	}

	float YawInput = GetInputAxisValue(TEXT("OrbitYaw"));
	float PitchInput = GetInputAxisValue(TEXT("OrbitPitch"));
	const float ZoomInput = GetInputAxisValue(TEXT("Zoom"));

	if (FMath::IsNearlyZero(YawInput) && FMath::IsNearlyZero(PitchInput) && FMath::IsNearlyZero(ZoomInput))
	{
		// 鼠标左键拖拽
		if (IsInputKeyDown(EKeys::LeftMouseButton) && FSlateApplication::IsInitialized())
		{
			const FVector2D Delta = FSlateApplication::Get().GetCursorPos() - FSlateApplication::Get().GetLastCursorPos();
			YawInput = Delta.X * 0.35f;
			PitchInput = Delta.Y * 0.18f;
		}
	}

	if (!FMath::IsNearlyZero(YawInput) || !FMath::IsNearlyZero(PitchInput))
	{
		ShowcasePawn->Orbit(YawInput * 0.6f * 60.0f * DeltaSeconds * 1.4f, PitchInput * 0.35f * 60.0f * DeltaSeconds * 1.2f);
		CurrentView = -1;
	}
	if (!FMath::IsNearlyZero(ZoomInput))
	{
		ShowcasePawn->Zoom(-ZoomInput * 600.0f * DeltaSeconds);
	}
}

// ======================= 对外动作 =======================

ACarShowcaseActor* AShowcasePlayerController::GetCar() const
{
	return Car;
}

void AShowcasePlayerController::OnDoor(int32 Index)
{
	if (Car)
	{
		Car->ToggleDoor(Index);
	}
}

void AShowcasePlayerController::OnHatch()
{
	if (Car)
	{
		Car->ToggleHatch();
	}
}

void AShowcasePlayerController::OnSpoiler()
{
	if (Car)
	{
		Car->ToggleSpoiler();
	}
}

void AShowcasePlayerController::OnHeadlights()
{
	if (Car)
	{
		Car->ToggleHeadlights();
	}
}

void AShowcasePlayerController::OnTurnLeft()
{
	if (Car)
	{
		Car->ToggleTurnLeft();
	}
}

void AShowcasePlayerController::OnTurnRight()
{
	if (Car)
	{
		Car->ToggleTurnRight();
	}
}

void AShowcasePlayerController::OnHazard()
{
	if (Car)
	{
		Car->ToggleHazard();
	}
}

void AShowcasePlayerController::OnBrake()
{
	if (Car)
	{
		Car->ToggleBrake();
	}
}

bool AShowcasePlayerController::IsDoorOpen(int32 Index) const { return Car && Car->IsDoorOpen(Index); }
bool AShowcasePlayerController::IsHatchOpen() const { return Car && Car->IsHatchOpen(); }
bool AShowcasePlayerController::IsSpoilerUp() const { return Car && Car->IsSpoilerUp(); }
bool AShowcasePlayerController::IsHeadlightsOn() const { return Car && Car->AreHeadlightsOn(); }
bool AShowcasePlayerController::IsBraking() const { return Car && Car->IsBraking(); }
ETurnMode AShowcasePlayerController::GetTurnMode() const { return Car ? Car->GetTurnMode() : ETurnMode::Off; }

void AShowcasePlayerController::ApplyView(int32 Index)
{
	if (bInTest)
	{
		return;
	}
	if (!ShowcasePawn)
	{
		ShowcasePawn = Cast<AShowcasePawn>(GetPawn());
	}
	if (ShowcasePawn)
	{
		ShowcasePawn->ApplyPreset(Index);
		CurrentView = Index;
		UE_LOG(LogTemp, Log, TEXT("[Showcase] ApplyView %d ok"), Index);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Showcase] ApplyView %d 失败：没有 Pawn"), Index);
	}
}

FText AShowcasePlayerController::GetStatusText() const
{
	if (!Car)
	{
		return FText::FromString(TEXT("车辆加载中…"));
	}

	TArray<FString> Parts;
	Parts.Add(Car->AreHeadlightsOn() ? TEXT("大灯 开") : TEXT("大灯 关"));

	switch (Car->GetTurnMode())
	{
	case ETurnMode::Left:   Parts.Add(TEXT("左转向")); break;
	case ETurnMode::Right:  Parts.Add(TEXT("右转向")); break;
	case ETurnMode::Hazard: Parts.Add(TEXT("双闪")); break;
	default: break;
	}

	if (Car->IsBraking())
	{
		Parts.Add(TEXT("刹车"));
	}
	if (Car->IsHatchOpen())
	{
		Parts.Add(TEXT("尾门 开"));
	}
	if (Car->IsSpoilerUp())
	{
		Parts.Add(TEXT("尾翼 升起"));
	}

	return FText::FromString(FString::Join(Parts, TEXT("   ·   ")));
}

// ======================= 测试赛道 =======================

void AShowcasePlayerController::ResetRunMetrics()
{
	bResultReady = false;
	bTiming = false;
	bBrakeMeasuring = false;
	TestTime = 0.0f;
	EntrySpeed = 0.0f;
	BrakeDistance = 0.0f;
	BrakeStartTrip = 0.0f;
	FinishTime = 0.0f;
	ConeHits = 0;
	ConeHit.Reset();
	MooseStartY = 0.0f;
}

void AShowcasePlayerController::StartTest(ETestKind Kind)
{
	if (!Car || !Track)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Test] 车辆或赛道未就绪"));
		return;
	}

	if (!ShowcasePawn)
	{
		ShowcasePawn = Cast<AShowcasePawn>(GetPawn());
	}

	TestKind = Kind;
	bAbsActive = false;
	bAbsLocked = false;
	bHazardLatch = false;
	bHazardOn = false;
	AbsTime = 0.0f;
	BlinkTime = 0.0f;
	if (Car)
	{
		Car->SetFastBlink(false);
		Car->SetTurnMode(ETurnMode::Off);
	}
	bInTest = true;
	bShowResult = false;
	ResetRunMetrics();

	const FTransform StartPose = Track->GetStartTransform(Kind);
	Car->SetDriveMode(false);
	Car->ResetDrivePose(StartPose);
	// 测试里车缩到 0.75（用户要求），展台里恢复 1.0
	Car->SetActorScale3D(FVector(0.75f));
	Car->SetActorLocation(FVector(StartPose.GetLocation().X, StartPose.GetLocation().Y, StartPose.GetLocation().Z));
	Car->SetDriveMode(true);

	if (Kind == ETestKind::Moose)
	{
		// 判定箱取测试态车身的真实宽/长（车长沿本地 Y、车宽沿本地 X）
		CarBoxHalfWidth = Track->GetVehicleWidth() * 0.5f;
		CarBoxHalfLength = Track->GetVehicleLength() * 0.5f;
		CarBoxHeight = 1.419f * 0.75f * 100.0f;
		ConeHit.Init(0, Track->GetConeLocations(Kind).Num());
		UE_LOG(LogTemp, Log, TEXT("[Moose] 判定箱 半宽=%.1f 半长=%.1f 高=%.1f 锥数=%d"),
			CarBoxHalfWidth, CarBoxHalfLength, CarBoxHeight, ConeHit.Num());
	}

	for (int32 i = 0; i < 4; ++i)
	{
		Car->SetDoorOpen(i, false);
	}
	Car->SetHatchOpen(false);
	Car->SetSpoilerUp(false);
	bSpoilerRaised = false;
	Car->SetBrake(false);
	Car->SetTurnMode(ETurnMode::Off);
	Car->SetHeadlights(GetEnvMode() != EShowcaseEnv::Day);

	if (AShowcaseGameMode* GM = GetWorld()->GetAuthGameMode<AShowcaseGameMode>())
	{
		GM->SetTestMode(true);
	}

	if (ShowcasePawn)
	{
		ShowcasePawn->StopResultCine();
		ShowcasePawn->StartChase(Car);
	}

	CurrentView = -1;
	UE_LOG(LogTemp, Log, TEXT("[Test] 进入测试 %d"), static_cast<int32>(Kind));
}

void AShowcasePlayerController::RestartTest()
{
	StartTest(TestKind);
}

void AShowcasePlayerController::DebugForceResult(float InEntrySpeed, float InValue)
{
	if (!bInTest)
	{
		return;
	}
	EntrySpeed = InEntrySpeed;
	if (TestKind == ETestKind::Braking)
	{
		BrakeDistance = InValue;
	}
	else if (TestKind == ETestKind::ZeroTo100)
	{
		FinishTime = InValue;
	}
	bResultReady = true;
	ShowResult();
}

void AShowcasePlayerController::ShowResult()
{
	if (!bInTest || bShowResult)
	{
		return;
	}
	bShowResult = true;
	bResultReady = true;

	if (Car)
	{
		// 不瞬停：保留驾驶模式，由 TickTest 里的 50% 刹车把车慢慢刹停
		Car->SetBrake(true);
	}

	// 结算运镜：从车后远处缓慢推进到近景（照 E:\Render\结算运镜.mkv 的走法）
	if (ShowcasePawn && Car)
	{
		ShowcasePawn->StartResultCine(Car, 5.0f);
	}
	UE_LOG(LogTemp, Log, TEXT("[Test] 结算 UI 显示"));
}

void AShowcasePlayerController::ExitTest()
{
	UE_LOG(LogTemp, Warning, TEXT("[Test] ExitTest 被调用"));
	bInTest = false;
	bResultReady = false;
	bShowResult = false;

	if (Car)
	{
		Car->SetDriveMode(false);
		Car->SetActorScale3D(FVector(1.0f));
		Car->ResetDrivePose(FTransform(FRotator::ZeroRotator, FVector(0.0f, 0.0f, 0.0f)));
		Car->SetBrake(false);
		Car->SetTurnMode(ETurnMode::Off);
		Car->SetFastBlink(false);
		Car->SetSpoilerUp(false);
		bSpoilerRaised = false;
		Car->SetHeadlights(false);
	}
	bAbsActive = false;
	bAbsLocked = false;
	bHazardLatch = false;
	bHazardOn = false;
	AbsTime = 0.0f;

	if (ShowcasePawn)
	{
		ShowcasePawn->StopChase();
		ShowcasePawn->StopResultCine();
	}

	if (AShowcaseGameMode* GM = GetWorld()->GetAuthGameMode<AShowcaseGameMode>())
	{
		GM->SetTestMode(false);
	}

	ApplyView(0);
	UE_LOG(LogTemp, Log, TEXT("[Test] 返回展台"));
}

void AShowcasePlayerController::SetNightMode(bool bNight)
{
	SetEnvMode(bNight ? EShowcaseEnv::Night : EShowcaseEnv::Day);
}

void AShowcasePlayerController::SetEnvMode(EShowcaseEnv InEnv)
{
	if (AShowcaseGameMode* GM = GetWorld()->GetAuthGameMode<AShowcaseGameMode>())
	{
		GM->SetEnvironment(InEnv);
	}
	if (Car)
	{
		// 赛道里除白天外都自动开灯；展台只有黄昏/雨天自动开灯，白天黑夜保持手动（L 键）
		const bool bAutoLights = bInTest || InEnv == EShowcaseEnv::Dusk || InEnv == EShowcaseEnv::Rain;
		if (bAutoLights)
		{
			Car->SetHeadlights(InEnv != EShowcaseEnv::Day);
		}
		const bool bWet = (InEnv == EShowcaseEnv::Rain);
		Car->SetWeatherScale(bWet ? 0.90f : 1.0f, bWet ? 0.85f : 1.0f);
	}
	UE_LOG(LogTemp, Log, TEXT("[Env] 环境=%d 动力系数=%.2f 制动系数=%.2f"),
		(int32)InEnv, (InEnv == EShowcaseEnv::Rain) ? 0.90f : 1.0f, (InEnv == EShowcaseEnv::Rain) ? 0.85f : 1.0f);
}

EShowcaseEnv AShowcasePlayerController::GetEnvMode() const
{
	if (const AShowcaseGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AShowcaseGameMode>() : nullptr)
	{
		return GM->GetEnvironment();
	}
	return EShowcaseEnv::Day;
}

EShowcaseEnv AShowcasePlayerController::GetNextEnv() const
{
	switch (GetEnvMode())
	{
	case EShowcaseEnv::Night: return EShowcaseEnv::Dusk;
	case EShowcaseEnv::Dusk:  return EShowcaseEnv::Rain;
	case EShowcaseEnv::Rain:  return EShowcaseEnv::Day;
	default:                  return EShowcaseEnv::Night;
	}
}

bool AShowcasePlayerController::IsNightMode() const
{
	if (const AShowcaseGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<AShowcaseGameMode>() : nullptr)
	{
		return GM->IsNight();
	}
	return false;
}

FText AShowcasePlayerController::GetTestTitleCN() const
{
	switch (TestKind)
	{
	case ETestKind::Braking: return FText::FromString(TEXT("制动测试"));
	case ETestKind::Moose:   return FText::FromString(TEXT("麋鹿测试"));
	default:                 return FText::FromString(TEXT("零百加速"));
	}
}

FText AShowcasePlayerController::GetTestTitleEN() const
{
	switch (TestKind)
	{
	case ETestKind::Braking: return FText::FromString(TEXT("B R A K I N G   T E S T"));
	case ETestKind::Moose:   return FText::FromString(TEXT("M O O S E   T E S T"));
	default:                 return FText::FromString(TEXT("0 – 1 0 0   K M / H"));
	}
}

FText AShowcasePlayerController::GetSpeedText() const
{
	const float Speed = Car ? Car->GetSpeedKph() : 0.0f;
	return FText::FromString(FString::Printf(TEXT("%03d"), FMath::RoundToInt(Speed)));
}

FText AShowcasePlayerController::GetMetricText() const
{
	switch (TestKind)
	{
	case ETestKind::Braking:
		return FText::FromString(FString::Printf(TEXT("制动距离   %.1f m"), BrakeDistance));
	case ETestKind::Moose:
		return FText::FromString(FString::Printf(TEXT("入口 %.0f km/h   撞锥 %d 个"), EntrySpeed, ConeHits));
	default:
		return FText::FromString(FString::Printf(TEXT("用时   %.2f s"), bResultReady ? FinishTime : TestTime));
	}
}

FText AShowcasePlayerController::GetResultText() const
{
	switch (TestKind)
	{
	case ETestKind::Braking:
		return FText::FromString(FString::Printf(TEXT("制动距离  %.1f m      %.0f km/h → 0"), BrakeDistance, EntrySpeed));
	case ETestKind::Moose:
		return FText::FromString(ConeHits == 0
			? FString::Printf(TEXT("通过  ·  0 撞锥     入口 %.0f km/h"), EntrySpeed)
			: FString::Printf(TEXT("撞倒 %d 个锥桶     入口 %.0f km/h"), ConeHits, EntrySpeed));
	default:
		return FText::FromString(FString::Printf(TEXT("0–100 km/h   %.2f s"), FinishTime));
	}
}

FText AShowcasePlayerController::GetHintText() const
{
	return FText::FromString(TEXT("W 加速    S 刹车    A / D 转向    L 车灯    N 环境    R 重新开始    O 结算 / 退出"));
}

void AShowcasePlayerController::TickTest(float DeltaSeconds)
{
	if (!Car || !Track)
	{
		return;
	}

	float Throttle = 0.0f;
	float BrakeInput = 0.0f;
	float Steer = 0.0f;

	if (IsInputKeyDown(EKeys::W) || IsInputKeyDown(EKeys::Up))
	{
		Throttle = 1.0f;
	}
	if (IsInputKeyDown(EKeys::S) || IsInputKeyDown(EKeys::Down) || IsInputKeyDown(EKeys::SpaceBar))
	{
		BrakeInput = 1.0f;
	}
	if (IsInputKeyDown(EKeys::D) || IsInputKeyDown(EKeys::Right))
	{
		Steer += 1.0f;
	}
	if (IsInputKeyDown(EKeys::A) || IsInputKeyDown(EKeys::Left))
	{
		Steer -= 1.0f;
	}

	if (bDebugThrottle)
	{
		Throttle = 1.0f;
		BrakeInput = 0.0f;
	}
	if (bDebugBrake)
	{
		Throttle = 0.0f;
		BrakeInput = 1.0f;
	}
	if (DebugSteerValue != 0.0f)
	{
		Steer = DebugSteerValue;
	}
	if (DebugAutoBrakeKph > 0.0f && Car->GetSpeedKph() >= DebugAutoBrakeKph)
	{
		DebugAutoBrakeKph = 0.0f;
		bDebugThrottle = false;
		bDebugBrake = true;
	}

	// 结算态：有速度 → 保持 50% 刹车慢慢滑停；已停住 → 刹车强度 0，只点亮刹车灯
	if (bShowResult)
	{
		Throttle = 0.0f;
		Steer = 0.0f;
		BrakeInput = (Car->GetSpeedKph() > 0.5f) ? 0.5f : 0.0f;
	}

	// 雨天湿滑：动力 −10%、满制动强度 −15%
	const bool bWet = (GetEnvMode() == EShowcaseEnv::Rain);
	Car->SetWeatherScale(bWet ? 0.90f : 1.0f, bWet ? 0.85f : 1.0f);

	Car->DriveStep(DeltaSeconds, Throttle, Steer, BrakeInput);

	if (bDebugThrottle)
	{
		static float AccLogNext = 0.0f;
		if (TestTime >= AccLogNext)
		{
			AccLogNext = TestTime + 0.5f;
			UE_LOG(LogTemp, Log, TEXT("[Acc] t=%.2f v=%.1f kph"), TestTime, Car->GetSpeedKph());
		}
	}

	// 刹车灯：结算态（按 O）＝刹车 50% + 刹车灯常亮；行驶中按 ABS 状态机
	BlinkTime += DeltaSeconds;
	const float SpeedNow = Car->GetSpeedKph();

	if (bShowResult)
	{
		// 结算态：保留 50% 刹车滑停（不再瞬间停死），刹车灯常亮
		bAbsActive = false;
		AbsTime = 0.0f;
		if (bHazardOn || bHazardLatch)
		{
			bHazardLatch = false;
			bHazardOn = false;
			Car->SetTurnMode(ETurnMode::Off);
		}
		Car->SetBrake(true);
	}
	else
	{
		// 松开刹车且还没走完 ABS 流程 → 立即取消双闪
		if (BrakeInput <= 0.5f && bAbsActive)
		{
			bAbsActive = false;
			AbsTime = 0.0f;
			if (bHazardOn)
			{
				UE_LOG(LogTemp, Warning, TEXT("[ABS] Cancel v=%.1f"), SpeedNow);
				bHazardOn = false;
				bHazardLatch = false;
				Car->SetTurnMode(ETurnMode::Off);
			}
		}

		// 未锁存时松开刹车 → 直接灭刹车灯
		if (BrakeInput <= 0.5f && !bHazardLatch)
		{
			Car->SetBrake(false);
		}

		// 仅在 >80 km/h 时进入 ABS
		if (BrakeInput > 0.5f && !bAbsActive && !bHazardLatch && SpeedNow > 80.0f)
		{
			bAbsActive = true;
			AbsTime = 0.0f;
			UE_LOG(LogTemp, Warning, TEXT("[ABS] Trigger v=%.1f"), SpeedNow);
		}

		if (bAbsActive)
		{
			AbsTime += DeltaSeconds;
			if (AbsTime < 1.0f)
			{
				// 阶段 1：先常亮 1 秒
				Car->SetBrake(true);
			}
			else if (AbsTime < 3.0f)
			{
				// 阶段 2：0.1s 亮 / 0.1s 灭 频闪
				Car->SetBrake(FMath::Fmod(AbsTime, 0.2f) < 0.1f);
			}
			else
			{
				// 阶段 3：闪满 2 秒后加双闪——双闪独立按 0.55s 节拍，刹车灯继续走自己的 0.1s 频闪
				if (!bHazardOn)
				{
					bHazardOn = true;
					Car->SetFastBlink(false);
					Car->SetTurnMode(ETurnMode::Hazard);
					UE_LOG(LogTemp, Warning, TEXT("[ABS] HazardOn t=%.2f v=%.1f"), AbsTime, SpeedNow);
				}
				Car->SetBrake(FMath::Fmod(AbsTime, 0.2f) < 0.1f);
			}

			if (SpeedNow < 9.5f)
			{
				// 降到 10 km/h 以下：ABS 段结束，双闪锁存，等车速再次 >11 才关（留 1.5 的迟滞防抖）
				UE_LOG(LogTemp, Warning, TEXT("[ABS] End v=%.1f t=%.2f"), SpeedNow, AbsTime);
				bAbsActive = false;
				AbsTime = 0.0f;
				bHazardLatch = bHazardOn;
			}
		}
		else if (bHazardLatch)
		{
			// 双闪锁存：只有车速重新超过 11 km/h 才解除；刹车灯按"是否踩着刹车"独立工作
			if (SpeedNow > 11.0f)
			{
				UE_LOG(LogTemp, Warning, TEXT("[ABS] HazardOff v=%.1f"), SpeedNow);
				bHazardLatch = false;
				bHazardOn = false;
				Car->SetTurnMode(ETurnMode::Off);
			}
			Car->SetBrake(BrakeInput > 0.5f);
		}
		else if (!bAbsActive && BrakeInput > 0.5f && !bHazardOn)
		{
			Car->SetBrake(true);
		}
	}

	// 护栏：把车挡在赛道内（硬边界，撞上掉速）
	const FVector LaneOrigin = Track->GetStartTransform(TestKind).GetLocation();
	const float Guard = Track->GetGuardHalfWidth(TestKind) - 90.0f;
	FVector Loc = Car->GetActorLocation();
	bool bHitWall = false;
	bool bSnap = false;
	// 死死压住路面高度，车不会往地里沉（只修正高度，不扣速——扣速会让车根本开不动）
	if (FMath::Abs(Loc.Z - LaneOrigin.Z) > 0.5f)
	{
		Loc.Z = LaneOrigin.Z;
		bSnap = true;
	}
	if (Loc.X - LaneOrigin.X > Guard)
	{
		Loc.X = LaneOrigin.X + Guard;
		bHitWall = true;
	}
	else if (Loc.X - LaneOrigin.X < -Guard)
	{
		Loc.X = LaneOrigin.X - Guard;
		bHitWall = true;
	}
	if (Loc.Y < LaneOrigin.Y - 800.0f)
	{
		Loc.Y = LaneOrigin.Y - 800.0f;
		bHitWall = true;
	}
	if (Loc.Y > LaneOrigin.Y + Track->GetTrackLength(TestKind) - 1200.0f)
	{
		Loc.Y = LaneOrigin.Y + Track->GetTrackLength(TestKind) - 1200.0f;
		bHitWall = true;
	}
	if (bSnap || bHitWall)
	{
		Car->SetActorLocation(Loc);
	}
	if (bHitWall)
	{
		Car->DebugSetSpeed(Car->GetSpeedKph() * 0.55f);
	}

	const float Speed = Car->GetSpeedKph();
	const float Trip = Car->GetTripMeters();

	// 测试中的主动尾翼：>80 升起，<50 降下（用和展台一样的骨骼动画，滞回避免来回抖）
	if (!bSpoilerRaised && Speed > 80.0f)
	{
		bSpoilerRaised = true;
		Car->SetSpoilerUp(true);
	}
	else if (bSpoilerRaised && Speed < 50.0f)
	{
		bSpoilerRaised = false;
		Car->SetSpoilerUp(false);
	}

	if (!bResultReady)
	{
		if (Speed > 1.0f)
		{
			bTiming = true;
		}
		if (bTiming)
		{
			TestTime += DeltaSeconds;
		}
	}

	if (TestKind == ETestKind::ZeroTo100)
	{
		if (!bResultReady && bTiming && Speed >= 100.0f)
		{
			bResultReady = true;
			FinishTime = TestTime;
		}
	}
	else if (TestKind == ETestKind::Braking)
	{
		if (!bResultReady)
		{
			if (!bBrakeMeasuring && BrakeInput > 0.5f && Speed > 25.0f)
			{
				bBrakeMeasuring = true;
				BrakeStartTrip = Trip;
				EntrySpeed = Speed;
			}
			if (bBrakeMeasuring && Speed < 1.2f)
			{
				bResultReady = true;
				BrakeDistance = Trip - BrakeStartTrip;
			}
		}
	}
	else
	{
		const TArray<FVector>& Cones = Track->GetConeLocations(TestKind);
		if (Cones.Num() > 0)
		{
			const float ZoneStart = Cones[0].Y;
			const float ZoneEnd = Cones.Last().Y;

			if (!bResultReady && ZoneStart > 0.0f && Loc.Y > ZoneStart - 3500.0f && EntrySpeed <= 0.0f)
			{
				EntrySpeed = Speed;
			}

			if (ConeHit.Num() != Cones.Num())
			{
				ConeHit.Init(0, Cones.Num());
			}

			for (int32 i = 0; i < Cones.Num(); ++i)
			{
				if (ConeHit[i])
				{
					continue;
				}

				// 判定箱：把锥桶换到车身坐标系，落在车身包围盒（含锥桶底盘半径容差）内就算撞倒
				const FVector D = Cones[i] - Loc;
				const float YawRad = FMath::DegreesToRadians(Car->GetActorRotation().Yaw);
				const float Cy = FMath::Cos(YawRad);
				const float Sy = FMath::Sin(YawRad);
				const float LX = D.X * Cy + D.Y * Sy;
				const float LY = -D.X * Sy + D.Y * Cy;

				const float HalfW = CarBoxHalfWidth + 12.0f;
				const float HalfL = CarBoxHalfLength + 12.0f;
				if (FMath::Abs(LX) <= HalfW && FMath::Abs(LY) <= HalfL)
				{
					ConeHit[i] = 1;
					++ConeHits;
				}
			}

			if (!bResultReady && Loc.Y > ZoneEnd + 3500.0f)
			{
				bResultReady = true;
			}
		}
	}
}

// ======================= 自动演示 =======================

void AShowcasePlayerController::Shot(const FString& Name)
{
	FScreenshotRequest::RequestScreenshot(Name, true, false);
	APawn* P = GetPawn();
	UE_LOG(LogTemp, Log, TEXT("[Showcase] SHOT %s cam=%s view=%d"), *Name,
		P ? *P->GetActorLocation().ToCompactString() : TEXT("none"), CurrentView);
}

void AShowcasePlayerController::StartAutoShot()
{
	bAutoShot = true;
	ShotIndex = 0;
	ShotTimer = 0.0f;
	ShotSteps.Reset();

	auto Add = [this](float Wait, TFunction<void()> Fn)
	{
		FShotStep S;
		S.Wait = Wait;
		S.Action = MoveTemp(Fn);
		ShotSteps.Add(S);
	};

	if (FParse::Param(FCommandLine::Get(), TEXT("wingtest")))
	{
		// 只拍尾翼：放下 / 升起 / 尾门全开
		Add(5.0f, [this]() { ApplyView(3); });
		Add(2.5f, [this]() { Shot(TEXT("W1_down")); });
		Add(0.6f, [this]() { if (Car) Car->SetSpoilerUp(true); });
		Add(2.5f, [this]() { Shot(TEXT("W2_up")); });
		Add(0.6f, [this]() { if (Car) { Car->SetHatchOpen(true); } });
		Add(3.0f, [this]() { Shot(TEXT("W3_hatch")); });
		Add(1.0f, [this]() { if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); } });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("skytest")))
	{
		auto Sky = [this](float B)
		{
			if (AShowcaseGameMode* GM = GetWorld()->GetAuthGameMode<AShowcaseGameMode>())
			{
				GM->DebugSetSkyBrightness(B);
			}
		};

		Add(3.0f, [this]() { ApplyView(0); });
		Add(2.0f, [this]() { StartTest(ETestKind::ZeroTo100); });
		Add(1.5f, [this, Sky]() { Sky(0.02f); Shot(TEXT("SK_002")); });
		Add(1.5f, [this, Sky]() { Sky(0.2f); Shot(TEXT("SK_02")); });
		Add(1.5f, [this, Sky]() { Sky(2.0f); Shot(TEXT("SK_2")); });
		Add(1.5f, [this, Sky]() { Sky(20.0f); Shot(TEXT("SK_20")); });
		Add(1.0f, [this]()
		{
			if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); }
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("moirestest")))
	{
		Add(6.0f, [this]() { SetNightMode(false); StartTest(ETestKind::Braking); });
		Add(1.2f, [this]() { if (Car) { Car->SetHeadlights(true); } });
		Add(0.6f, [this]() { DebugForceResult(151.0f, 64.6f); });
		Add(0.5f, [this]() { if (ShowcasePawn) { ShowcasePawn->SnapCineEnd(); } });
		Add(0.5f, [this]() { Shot(TEXT("34_cine_end_day")); });
		Add(2.0f, [this]() { SetNightMode(true); });
		Add(1.5f, [this]() { Shot(TEXT("35_cine_end_night")); });
		Add(25.0f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("steertest")))
	{
		Add(3.0f, [this]() { SetNightMode(false); StartTest(ETestKind::Braking); });
		Add(0.6f, [this]() { DebugHoldThrottle(true); });
		Add(4.0f, [this]() { DebugSteer(1.0f); });
		Add(2.5f, [this]() { DebugSteer(-1.0f); });
		Add(99.0f, [this]() { DebugSteer(0.0f); });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("envtest")))
	{
		// 四种环境光实测：赛道上白天 → 黄昏 → 雨天，再回展台看黄昏/雨天
		Add(5.0f, [this]() { SetEnvMode(EShowcaseEnv::Day); StartTest(ETestKind::Braking); });
		Add(1.0f, [this]() { Shot(TEXT("E1_track_day")); });
		Add(0.4f, [this]() { SetEnvMode(EShowcaseEnv::Dusk); });
		Add(1.4f, [this]() { Shot(TEXT("E2_track_dusk")); });
		Add(1.2f, [this]() { Shot(TEXT("E2b_track_dusk")); });
		Add(0.4f, [this]() { SetEnvMode(EShowcaseEnv::Rain); });
		Add(1.4f, [this]() { Shot(TEXT("E3_track_rain")); });
		Add(1.0f, [this]() { Shot(TEXT("E3b_track_rain")); });
		Add(1.0f, [this]() { SetEnvMode(EShowcaseEnv::Dusk); });
		Add(1.2f, [this]() { Shot(TEXT("E2c_track_dusk")); });
		Add(0.4f, [this]() { ExitTest(); ApplyView(0); SetEnvMode(EShowcaseEnv::Dusk); });
		Add(2.6f, [this]() { Shot(TEXT("E4_showcase_dusk")); });
		Add(0.4f, [this]() { SetEnvMode(EShowcaseEnv::Rain); });
		Add(2.2f, [this]() { Shot(TEXT("E5_showcase_rain")); });
		Add(0.4f, [this]() { SetEnvMode(EShowcaseEnv::Night); });
		Add(2.2f, [this]() { Shot(TEXT("E6_showcase_night")); });
		Add(1.0f, [this]() { if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); } });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("resultfx")))
	{
		Add(4.5f, [this]() { SetNightMode(true); StartTest(ETestKind::Braking); });
		Add(0.6f, [this]() { if (Car) { Car->SetHeadlights(true); } });
		Add(0.6f, [this]() { DebugForceResult(151.0f, 64.6f); });
		Add(0.30f, [this]() { Shot(TEXT("FX1_enter")); });
		Add(0.7f, [this]() { Shot(TEXT("FX2_sweep")); });
		Add(0.8f, [this]() { Shot(TEXT("FX3_steady")); });
		Add(0.8f, [this]() { Shot(TEXT("FX4_steady2")); });
		Add(1.0f, [this]() { if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); } });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("verify2")))
	{
		Add(5.0f, [this]() { ApplyView(0); });
		Add(1.2f, [this]() { Shot(TEXT("V1_showcase_no_track")); });
		Add(0.5f, [this]() { SetNightMode(false); StartTest(ETestKind::ZeroTo100); });
		Add(0.5f, [this]() { DebugHoldThrottle(true); });
		Add(3.6f, [this]() { Shot(TEXT("V2_spoiler_up")); });
		Add(1.6f, [this]() { Shot(TEXT("V2b_spoiler_up100")); });
		Add(0.4f, [this]() { DebugHoldThrottle(false); DebugForceResult(100.0f, 0.0f); });
		Add(4.6f, [this]() { Shot(TEXT("V3_spoiler_down")); });
		Add(1.0f, [this]() { if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); } });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("views")))
	{
		Add(4.0f, [this]() { SetNightMode(false); ApplyView(0); });
		for (int32 i = 0; i < 6; ++i)
		{
			Add(0.9f, [this, i]() { ApplyView(i); });
			Add(1.4f, [this, i]() { Shot(FString::Printf(TEXT("P%d_view"), i)); });
		}
		Add(1.0f, [this]() { if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); } });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("hidettrack")))
	{
		Add(5.0f, [this]() { ApplyView(0); });
		Add(1.0f, [this]() { Shot(TEXT("H1_track_on")); });
		Add(0.5f, [this]()
		{
			for (TActorIterator<ATestTrackActor> It(GetWorld()); It; ++It)
			{
				It->Destroy();
			}
		});
		Add(1.5f, [this]() { Shot(TEXT("H2_track_off")); });
		Add(1.0f, [this]() { if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); } });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("chasetest")))
	{
		Add(3.0f, [this]() { SetNightMode(false); StartTest(ETestKind::ZeroTo100); });
		Add(1.0f, [this]() { DebugHoldThrottle(true); });
		Add(99.0f, [this]() { DebugHoldThrottle(false); });
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("resultcoast")))
	{
		Add(3.0f, [this]() { SetNightMode(false); StartTest(ETestKind::Braking); });
		Add(0.5f, [this]() { DebugHoldThrottle(true); });
		Add(4.0f, [this]() { DebugHoldThrottle(false); DebugForceResult(88.0f, 40.0f); });
		Add(14.0f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("abstest2")))
	{
		// 早松刹车：应当立刻取消双闪
		Add(3.0f, [this]() { SetNightMode(true); StartTest(ETestKind::Braking); });
		Add(0.5f, [this]() { DebugHoldThrottle(true); });
		Add(5.0f, [this]() { DebugHoldThrottle(false); DebugHoldBrake(true); });
		Add(3.2f, [this]() { DebugHoldBrake(false); });
		Add(6.0f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("abstest3")))
	{
		// 停稳后锁存双闪，再加速到 >10 才关闭
		Add(3.0f, [this]() { SetNightMode(true); StartTest(ETestKind::Braking); });
		Add(0.5f, [this]() { DebugHoldThrottle(true); });
		Add(5.0f, [this]() { DebugHoldThrottle(false); DebugHoldBrake(true); });
		Add(5.0f, [this]() { DebugHoldBrake(false); });
		Add(3.0f, [this]() { DebugHoldThrottle(true); });
		Add(6.0f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("abstest")))
	{
		Add(6.0f, [this]() { SetNightMode(true); StartTest(ETestKind::Braking); });
		Add(0.5f, [this]() { DebugHoldThrottle(true); });
		Add(8.0f, [this]() { DebugHoldThrottle(false); DebugHoldBrake(true); });
		Add(14.0f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("daycheck")))
	{
		Add(3.0f, [this]() { SetEnvMode(EShowcaseEnv::Day); ApplyView(0); });
		Add(2.6f, [this]() { Shot(TEXT("DC1_showcase_front")); });
		Add(0.5f, [this]() { ApplyView(1); });
		Add(2.2f, [this]() { Shot(TEXT("DC2_showcase_side")); });
		Add(0.5f, [this]() { StartTest(ETestKind::Braking); });
		Add(2.4f, [this]() { Shot(TEXT("DC3_track_day")); });
		Add(0.6f, [this]()
		{
			if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); }
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("mooseplan")))
	{
		Add(2.0f, [this]() { SetNightMode(false); StartTest(ETestKind::Moose); });
		Add(0.8f, [this]()
		{
			if (ShowcasePawn && Track)
			{
				const TArray<FVector>& C = Track->GetConeLocations(ETestKind::Moose);
				if (C.Num() > 0)
				{
					const FVector Mid(C[0].X - 40.0f, C[0].Y + 3050.0f, 0.0f);
					ShowcasePawn->DebugLookAt(Mid, -140.0f, 34.0f, 5200.0f);
					Shot(TEXT("P1_aerial_iso"));
				}
			}
		});
		Add(1.0f, [this]()
		{
			if (ShowcasePawn && Track)
			{
				const TArray<FVector>& C = Track->GetConeLocations(ETestKind::Moose);
				if (C.Num() >= 8)
				{
					const FVector First = C.Last();
					// 经典段：以 8 个锥的中段为支点
					const FVector Mid(0.0f, First.Y - 5300.0f, 0.0f);
					ShowcasePawn->DebugLookAt(FVector(C[0].X, Mid.Y, 0.0f), -140.0f, 30.0f, 11000.0f);
					Shot(TEXT("P2_aerial_classic"));
				}
			}
		});
		Add(1.0f, [this]()
		{
			if (ShowcasePawn && Track)
			{
				const TArray<FVector>& C = Track->GetConeLocations(ETestKind::Moose);
				if (C.Num() > 0)
				{
					const FVector Mid(C[0].X - 40.0f, C[0].Y + 9350.0f, 0.0f);
					ShowcasePawn->DebugLookAt(Mid, 0.0f, 89.0f, 16200.0f);
					Shot(TEXT("P3_plan_all"));
				}
			}
		});
		Add(0.6f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("moosecheck")))
	{
		Add(2.0f, [this]() { SetNightMode(false); StartTest(ETestKind::Moose); });
		Add(0.6f, [this]()
		{
			if (ShowcasePawn && Track)
			{
				const TArray<FVector>& C = Track->GetConeLocations(ETestKind::Moose);
				if (C.Num() > 0)
				{
					ShowcasePawn->DebugLookAt(FVector(C[0].X, C[0].Y + 3050.0f, 0.0f), 0.0f, 89.0f, 6000.0f);
				}
			}
			Shot(TEXT("M0_overview"));
		});
		Add(0.8f, [this]()
		{
			if (ShowcasePawn && Track)
			{
				const TArray<FVector>& C = Track->GetConeLocations(ETestKind::Moose);
				if (C.Num() > 0)
				{
					ShowcasePawn->DebugLookAt(FVector(C[0].X, C[0].Y + 3050.0f, 0.0f), 0.0f, 89.0f, 3500.0f);
				}
			}
			Shot(TEXT("M1_plan_mid"));
		});
		Add(0.6f, [this]()
		{
			if (ShowcasePawn && Track)
			{
				const TArray<FVector>& C = Track->GetConeLocations(ETestKind::Moose);
				if (C.Num() > 0)
				{
					// 站在入口外侧回看整条 S 形走廊
					ShowcasePawn->DebugLookAt(FVector(C[0].X, C[0].Y + 1200.0f, 90.0f), -90.0f, 7.0f, 2600.0f);
				}
			}
			Shot(TEXT("M2_entry_view"));
		});
		Add(0.6f, [this]()
		{
			if (ShowcasePawn && Track)
			{
				const TArray<FVector>& C = Track->GetConeLocations(ETestKind::Moose);
				if (C.Num() > 0)
				{
					// 锥桶特写：看橙白双色与底面贴合
					ShowcasePawn->DebugLookAt(FVector(C[0].X + 60.0f, C[0].Y + 250.0f, 35.0f), -35.0f, 12.0f, 420.0f);
				}
			}
			Shot(TEXT("M3_cone_detail"));
		});
		Add(0.5f, [this]() { DebugHoldThrottle(true); });
		for (int32 i = 0; i < 15; ++i)
		{
			Add(0.8f, [this, i]()
			{
				if (ShowcasePawn && Car)
				{
					const FVector L = Car->GetActorLocation();
					ShowcasePawn->DebugLookAt(FVector(L.X, L.Y, 0.0f), 0.0f, 89.0f, 2000.0f);
				}
				Shot(FString::Printf(TEXT("C%02d"), i));
			});
		}
		Add(0.5f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("moosetest")))
	{
		Add(6.0f, [this]() { SetNightMode(false); StartTest(ETestKind::Moose); });
		Add(2.5f, [this]() { Shot(TEXT("25_moose_day")); });
		Add(1.0f, [this]() { DebugHoldThrottle(true); });
		Add(4.0f, [this]() { Shot(TEXT("25b_moose_run")); });
		Add(0.5f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("acctest")))
	{
		Add(6.0f, [this]() { SetNightMode(false); StartTest(ETestKind::ZeroTo100); });
		Add(0.5f, [this]() { DebugHoldThrottle(true); });
		Add(1.0f, [this]() { Shot(TEXT("40_acc_1s")); });
		Add(2.0f, [this]() { Shot(TEXT("41_acc_3s")); });
		Add(2.0f, [this]() { Shot(TEXT("42_acc_5s")); });
		Add(1.2f, [this]() { Shot(TEXT("43_acc_6s")); });
		Add(0.5f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("resulttest")))
	{
		Add(6.0f, [this]() { SetNightMode(true); StartTest(ETestKind::Braking); });
		Add(2.0f, [this]() { if (Car) { Car->SetBrake(true); } Shot(TEXT("30_brake_light_night")); });
		Add(1.0f, [this]() { DebugForceResult(151.0f, 64.6f); });
		Add(1.6f, [this]() { Shot(TEXT("31_result_cine_start")); });
		Add(2.4f, [this]() { Shot(TEXT("32_result_cine_mid")); });
		Add(2.4f, [this]() { Shot(TEXT("33_result_cine_end")); });
		Add(0.6f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("painttest")))
	{
		// 依次切换五色车漆各拍一张（设色与拍照放在同一步，避免步骤错位）
		auto Paint = [this](ECarPaint C, const TCHAR* Name)
		{
			if (Car) { Car->SetPaintColor(C); }
			Shot(Name);
		};
		Add(6.0f, [this]() { ApplyView(1); });
		Add(5.0f, [this, Paint]() { Paint(ECarPaint::White, TEXT("PT1_white")); });
		Add(2.0f, [this, Paint]() { Paint(ECarPaint::Silver, TEXT("PT2_silver")); });
		Add(2.0f, [this, Paint]() { Paint(ECarPaint::Blue, TEXT("PT3_blue")); });
		Add(2.0f, [this, Paint]() { Paint(ECarPaint::Black, TEXT("PT4_black")); });
		Add(2.0f, [this, Paint]() { Paint(ECarPaint::Red, TEXT("PT5_red")); });
		Add(1.0f, [this]()
		{
			if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); }
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("raincheck")))
	{
		// 干地 / 雨天 各跑一次 0–100 与 满刹车制动，打印量化对比
		auto LogAcc = [this](const TCHAR* Tag)
		{
			UE_LOG(LogTemp, Log, TEXT("[RainCheck] %s 0-100 ready=%d t=%.2f v=%.1f"),
				Tag, bResultReady ? 1 : 0, FinishTime, Car ? Car->GetSpeedKph() : -1.0f);
		};
		auto LogBrake = [this](const TCHAR* Tag)
		{
			UE_LOG(LogTemp, Log, TEXT("[RainCheck] %s 制动 ready=%d entry=%.1f dist=%.1f m"),
				Tag, bResultReady ? 1 : 0, EntrySpeed, BrakeDistance);
		};

		Add(5.0f, [this]() { SetEnvMode(EShowcaseEnv::Day); StartTest(ETestKind::ZeroTo100); DebugHoldThrottle(true); });
		Add(9.5f, [this, LogAcc]() { LogAcc(TEXT("干地")); DebugHoldThrottle(false); });
		Add(0.6f, [this]() { StartTest(ETestKind::Braking); DebugHoldThrottle(true); DebugAutoBrakeAt(150.0f); });
		Add(16.5f, [this, LogBrake]() { LogBrake(TEXT("干地")); DebugHoldThrottle(false); DebugHoldBrake(false); });

		Add(0.6f, [this]() { SetEnvMode(EShowcaseEnv::Rain); StartTest(ETestKind::ZeroTo100); DebugHoldThrottle(true); });
		Add(9.5f, [this, LogAcc]() { LogAcc(TEXT("雨天")); DebugHoldThrottle(false); });
		Add(0.6f, [this]() { StartTest(ETestKind::Braking); DebugHoldThrottle(true); DebugAutoBrakeAt(150.0f); });
		Add(16.5f, [this, LogBrake]() { LogBrake(TEXT("雨天")); DebugHoldThrottle(false); DebugHoldBrake(false); });
		Add(1.0f, [this]()
		{
			if (GEngine) { GEngine->DeferredCommands.Add(TEXT("quit")); }
		});
		return;
	}

	if (FParse::Param(FCommandLine::Get(), TEXT("racetest")))
	{
		Add(6.0f, [this]() { ApplyView(0); Shot(TEXT("20_showcase_day")); });

		Add(1.0f, [this]() { ApplyView(1); });
		Add(2.0f, [this]() { Shot(TEXT("21_showcase_side_day")); });

		Add(1.0f, [this]() { StartTest(ETestKind::ZeroTo100); });
		Add(3.0f, [this]() { Shot(TEXT("22_zero_start_day")); });

		Add(0.6f, [this]() { DebugHoldThrottle(true); });
		Add(2.2f, [this]() { Shot(TEXT("23_zero_run_day")); });

		Add(0.8f, [this]() { DebugHoldThrottle(false); SetNightMode(true); StartTest(ETestKind::Braking); });
		Add(3.0f, [this]() { Shot(TEXT("24_brake_night")); });

		Add(0.8f, [this]() { SetNightMode(false); StartTest(ETestKind::Moose); });
		Add(3.2f, [this]() { Shot(TEXT("25_moose_day")); });

		Add(0.8f, [this]() { ExitTest(); SetNightMode(true); ApplyView(0); });
		Add(3.0f, [this]() { Shot(TEXT("26_showcase_night")); });

		Add(1.0f, [this]()
		{
			if (GEngine)
			{
				GEngine->DeferredCommands.Add(TEXT("quit"));
			}
		});
		return;
	}

	Add(5.0f, [this]() { ApplyView(0); Shot(TEXT("01_hero")); });

	Add(1.0f, [this]() { for (int32 i = 0; i < 4; ++i) if (Car) Car->SetDoorOpen(i, true); ApplyView(1); });
	Add(2.8f, [this]() { Shot(TEXT("02_doors")); });

	Add(0.6f, [this]() { for (int32 i = 0; i < 4; ++i) if (Car) Car->SetDoorOpen(i, false); ApplyView(2); });
	Add(2.6f, [this]() { Shot(TEXT("03_rear")); });

	Add(0.6f, [this]() { ApplyView(3); });
	Add(2.2f, [this]() { if (Car) Car->SetSpoilerUp(true); });
	Add(2.4f, [this]() { Shot(TEXT("04_spoiler_up")); });

	Add(0.6f, [this]() { if (Car) Car->SetHatchOpen(true); });
	Add(3.0f, [this]() { Shot(TEXT("05_hatch_open")); });

	Add(0.6f, [this]() { if (Car) { Car->SetHatchOpen(false); Car->SetSpoilerUp(false); } ApplyView(2); });
	Add(2.8f, [this]() { if (Car) Car->SetHeadlights(true); });
	Add(2.2f, [this]() { Shot(TEXT("06_lights_on_rear")); });

	Add(0.6f, [this]() { if (Car) Car->SetBrake(true); });
	Add(2.0f, [this]() { Shot(TEXT("07_brake_rear")); });

	Add(0.6f, [this]() { if (Car) Car->SetBrake(false); ApplyView(0); });
	Add(2.2f, [this]() { Shot(TEXT("08_lights_on_front")); });

	Add(0.6f, [this]() { if (Car) { Car->SetHeadlights(false); Car->SetTurnMode(ETurnMode::Left); } });
	Add(0.35f, [this]() { Shot(TEXT("09_turn_left_only")); });

	Add(0.8f, [this]() { if (Car) Car->SetTurnMode(ETurnMode::Hazard); });
	Add(0.35f, [this]() { Shot(TEXT("10_hazard")); });

	Add(2.0f, [this]()
	{
		if (GEngine)
		{
			GEngine->DeferredCommands.Add(TEXT("quit"));
		}
	});
}

void AShowcasePlayerController::TickAutoShot(float DeltaSeconds)
{
	if (!ShotSteps.IsValidIndex(ShotIndex))
	{
		return;
	}

	ShotTimer += DeltaSeconds;
	if (ShotTimer >= ShotSteps[ShotIndex].Wait)
	{
		ShotTimer = 0.0f;
		FShotStep Step = ShotSteps[ShotIndex];
		++ShotIndex;
		if (Step.Action)
		{
			Step.Action();
		}
	}
}
