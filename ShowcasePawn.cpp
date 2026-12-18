#include "ShowcasePawn.h"

#include "Camera/CameraComponent.h"
#include "CarShowcaseActor.h"

AShowcasePawn::AShowcasePawn()
{
	PrimaryActorTick.bCanEverTick = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;
	Camera->bUsePawnControlRotation = false;
	Camera->SetFieldOfView(38.0f);
}

void AShowcasePawn::Orbit(float DeltaYaw, float DeltaPitch)
{
	TargetYaw = FMath::UnwindDegrees(TargetYaw + DeltaYaw);
	TargetPitch = FMath::Clamp(TargetPitch + DeltaPitch, -8.0f, 62.0f);
}

void AShowcasePawn::Zoom(float Delta)
{
	TargetDistance = FMath::Clamp(TargetDistance + Delta, 320.0f, 1800.0f);
}

void AShowcasePawn::ApplyPreset(int32 Index)
{
	switch (Index)
	{
	case 0: // 前 3/4 主视（俯角压到 9.5°，地平线与远景才能进画）
		TargetYaw = 40.0f;  TargetPitch = 6.0f; TargetDistance = 1150.0f;
		TargetPivot = FVector(0.0f, 10.0f, 100.0f);
		break;
	case 1: // 正侧面（看四门）
		TargetYaw = 0.0f;   TargetPitch = 8.0f;  TargetDistance = 1150.0f;
		TargetPivot = FVector(0.0f, 0.0f, 88.0f);
		break;
	case 2: // 后 3/4（看尾灯、尾门）
		TargetYaw = -135.0f; TargetPitch = 13.0f; TargetDistance = 1100.0f;
		TargetPivot = FVector(0.0f, -20.0f, 96.0f);
		break;
	case 3: // 尾部特写（看尾翼）
		TargetYaw = -128.0f; TargetPitch = 22.0f; TargetDistance = 700.0f;
		TargetPivot = FVector(0.0f, -175.0f, 118.0f);
		break;
	case 4: // 低角（看姿态与轮毂）
		TargetYaw = 42.0f;   TargetPitch = 3.0f;  TargetDistance = 1120.0f;
		TargetPivot = FVector(0.0f, 20.0f, 52.0f);
		break;
	default: // 俯视
		TargetYaw = -45.0f;  TargetPitch = 40.0f; TargetDistance = 1150.0f;
		TargetPivot = FVector(0.0f, 0.0f, 80.0f);
		break;
	}
}

void AShowcasePawn::DebugLookAt(const FVector& InPivot, float InYaw, float InPitch, float InDistance)
{
	ChaseTarget = nullptr;
	bCine = false;
	Pivot = InPivot;   TargetPivot = InPivot;
	Yaw = InYaw;       TargetYaw = InYaw;
	Pitch = InPitch;   TargetPitch = InPitch;
	Distance = InDistance; TargetDistance = InDistance;
	if (Camera)
	{
		Camera->SetFieldOfView(60.0f);
	}
}

void AShowcasePawn::StartChase(AActor* InTarget)
{
	ChaseTarget = InTarget;
	bChaseInit = false;
	if (Camera)
	{
		Camera->SetFieldOfView(46.0f);
	}
}

void AShowcasePawn::StopChase()
{
	ChaseTarget = nullptr;
	bChaseInit = false;
	if (Camera)
	{
		Camera->SetFieldOfView(38.0f);
	}
}

void AShowcasePawn::StartResultCine(AActor* InTarget, float Duration)
{
	CineTarget = InTarget;
	CineDuration = FMath::Max(0.5f, Duration);
	CineTime = 0.0f;
	bCine = InTarget != nullptr;

	if (!InTarget)
	{
		return;
	}

	// 起步 = 追车默认机位（车正后上方一点点），5 秒缓慢移到左后近景
	const float S = FMath::Max(0.1f, InTarget->GetActorScale3D().GetAbsMax());
	const FVector CarLoc = InTarget->GetActorLocation();
	const FVector Forward = InTarget->GetActorQuat().RotateVector(FVector(0.0f, 1.0f, 0.0f));
	const FVector Right = InTarget->GetActorQuat().RotateVector(FVector(-1.0f, 0.0f, 0.0f));
	CineStartLoc = CarLoc - Forward * (740.0f * S) + FVector(0.0f, 0.0f, 200.0f * S);
	CineEndLoc = CarLoc - Forward * (500.0f * S) + Right * (-165.0f * S) + FVector(0.0f, 0.0f, 70.0f * S);
	CineLookAt = CarLoc + Forward * (150.0f * S) + FVector(0.0f, 0.0f, 84.0f * S);
	CineLookAtEnd = CarLoc - Forward * (225.0f * S) + Right * (-15.0f * S) + FVector(0.0f, 0.0f, 60.0f * S);
	CineAnchor = CarLoc;

	ChaseTarget = nullptr;
	if (Camera)
	{
		Camera->SetFieldOfView(46.0f);
	}

	SetActorLocation(CineStartLoc);
	SetActorRotation((CineLookAt - CineStartLoc).Rotation());
}

void AShowcasePawn::StopResultCine()
{
	bCine = false;
	CineTarget = nullptr;
	CineTime = 0.0f;
	if (Camera)
	{
		Camera->SetFieldOfView(38.0f);
	}
}

void AShowcasePawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (bCine && CineTarget.IsValid())
	{
		CineTime += DeltaSeconds;
		const float T = FMath::Clamp(CineTime / CineDuration, 0.0f, 1.0f);
		const float S = T * T * (3.0f - 2.0f * T);

		const FVector Loc = FMath::Lerp(CineStartLoc, CineEndLoc, S) + (CineTarget->GetActorLocation() - CineAnchor);
		const FVector Look = FMath::Lerp(CineLookAt, CineLookAtEnd, S) + (CineTarget->GetActorLocation() - CineAnchor);
		SetActorLocation(Loc);
		SetActorRotation((Look - Loc).Rotation());
		if (Camera)
		{
			Camera->SetWorldLocation(Loc);
			Camera->SetWorldRotation((Look - Loc).Rotation());
			Camera->SetFieldOfView(FMath::Lerp(46.0f, 40.0f, S));
		}
		return;
	}

	if (AActor* Target = ChaseTarget.Get())
	{
		const FVector CarLoc = Target->GetActorLocation();
		// 车缩到 0.75 时，机位距离/高度同比缩放，构图不变
		const float S = FMath::Max(0.1f, Target->GetActorScale3D().GetAbsMax());

		// 机位朝向带轻微滞后：转向时镜头跟着甩，但不会硬跟死
		// 注意：车身前向取自组件空间 +Y（actor 自身 yaw 不一定等于行进方向）
		const FVector CarFwd = Target->GetActorQuat().RotateVector(FVector(0.0f, 1.0f, 0.0f));
		const float CarYaw = CarFwd.Rotation().Yaw;
		if (!bChaseInit)
		{
			ChaseYaw = CarYaw;
		}
		else
		{
			ChaseYaw = FMath::FInterpTo(ChaseYaw, CarYaw, DeltaSeconds, 2.4f);
		}
		const FVector ChaseFwd = FRotator(0.0f, ChaseYaw, 0.0f).Vector();

		// 结算视频第一帧：车正后上方一点点，正对车尾（位置、注视点都零滞后，避免加速时画面下坠）
		const FVector Desired = CarLoc - ChaseFwd * (740.0f * S) + FVector(0.0f, 0.0f, 200.0f * S);
		const FVector LookAt = CarLoc + ChaseFwd * (150.0f * S) + FVector(0.0f, 0.0f, 84.0f * S);

		ChaseLocation = Desired;
		ChaseLookAt = LookAt;
		bChaseInit = true;

		// 加速时只做极小缩放，机位不做上下位移
		float TargetFov = 46.0f;
		if (const ACarShowcaseActor* CarActor = Cast<ACarShowcaseActor>(Target))
		{
			const float SpeedRatio = FMath::Clamp(CarActor->GetSpeedKph() / 220.0f, 0.0f, 1.0f);
			TargetFov = 46.0f - 2.0f * SpeedRatio;
		}

		SetActorLocation(ChaseLocation);
		SetActorRotation((ChaseLookAt - ChaseLocation).Rotation());
		if (Camera)
		{
			Camera->SetWorldLocation(ChaseLocation);
			Camera->SetWorldRotation((ChaseLookAt - ChaseLocation).Rotation());
			Camera->SetFieldOfView(FMath::FInterpTo(Camera->FieldOfView, TargetFov, DeltaSeconds, 3.0f));
		}
		return;
	}

	Yaw = FMath::FInterpTo(Yaw, TargetYaw, DeltaSeconds, 6.0f);
	Pitch = FMath::FInterpTo(Pitch, TargetPitch, DeltaSeconds, 6.0f);
	Distance = FMath::FInterpTo(Distance, TargetDistance, DeltaSeconds, 6.0f);
	Pivot = FMath::VInterpTo(Pivot, TargetPivot, DeltaSeconds, 6.0f);

	const FRotator OrbitRot(Pitch, Yaw, 0.0f);
	const FVector Offset = OrbitRot.Vector() * Distance;
	const FVector CamLoc = Pivot + Offset;

	SetActorLocation(CamLoc);
	SetActorRotation((Pivot - CamLoc).Rotation());

	if (Camera)
	{
		Camera->SetWorldLocation(CamLoc);
	}
}

