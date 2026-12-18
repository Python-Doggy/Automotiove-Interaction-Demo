#include "ShowcaseGameMode.h"

#include "BackdropScenery.h"
#include "CarShowcaseActor.h"
#include "RainFX.h"
#include "ShowcasePawn.h"
#include "ShowcasePlayerController.h"
#include "TestTrackActor.h"

#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PointLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/RectLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

AShowcaseGameMode::AShowcaseGameMode()
{
	DefaultPawnClass = AShowcasePawn::StaticClass();
	PlayerControllerClass = AShowcasePlayerController::StaticClass();
}

void AShowcaseGameMode::BeginPlay()
{
	Super::BeginPlay();

	StudioMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Showcase/M_Studio.M_Studio"));

	// 关卡里为了编辑器视口好看摆的预览灯（打 tag=EditorPreview），运行时清掉，避免和正式灯光打架
	{
		TArray<AActor*> PreviewActors;
		UGameplayStatics::GetAllActorsWithTag(this, FName(TEXT("EditorPreview")), PreviewActors);
		for (AActor* A : PreviewActors)
		{
			if (A)
			{
				A->Destroy();
			}
		}
	}

	// 车
	if (!UGameplayStatics::GetActorOfClass(GetWorld(), ACarShowcaseActor::StaticClass()))
	{
		GetWorld()->SpawnActor<ACarShowcaseActor>(ACarShowcaseActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}

	// 三条测试赛道
	if (!UGameplayStatics::GetActorOfClass(GetWorld(), ATestTrackActor::StaticClass()))
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Track = GetWorld()->SpawnActor<ATestTrackActor>(ATestTrackActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P);
	}

	// 麋鹿场地的三处车道宽度都按车宽算，把车的实际尺寸交给赛道（传 scale=1 时的尺寸）
	if (Track)
	{
		if (ACarShowcaseActor* CarActor = Cast<ACarShowcaseActor>(UGameplayStatics::GetActorOfClass(GetWorld(), ACarShowcaseActor::StaticClass())))
		{
			FVector BoundsOrigin, BoundsExtent;
			CarActor->GetActorBounds(true, BoundsOrigin, BoundsExtent);
			Track->SetVehicleSize(BoundsExtent.X * 2.0f, BoundsExtent.Y * 2.0f);
		}
	}

	BuildStudio();
	BuildSky();
	BuildAtmosphere();
	BuildRain();
	SetDayNight(false);
	EnsurePlayerPawn();
}

void AShowcaseGameMode::EnsurePlayerPawn()
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC && !PC->GetPawn())
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			AShowcasePawn* NewPawn = GetWorld()->SpawnActor<AShowcasePawn>(AShowcasePawn::StaticClass(), FVector(700.0f, 700.0f, 300.0f), FRotator::ZeroRotator, P);
			if (NewPawn)
			{
				PC->Possess(NewPawn);
			}
		}
	}
}

UMaterialInstanceDynamic* AShowcaseGameMode::MakeStudioMat(const FLinearColor& Base, float Roughness, float Metallic, const FLinearColor& Emissive)
{
	if (!StudioMat)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(StudioMat, this);
	if (MID)
	{
		MID->SetVectorParameterValue(TEXT("BaseColor"), Base);
		MID->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		MID->SetScalarParameterValue(TEXT("Metallic"), Metallic);
		MID->SetVectorParameterValue(TEXT("Emissive"), Emissive);
	}
	return MID;
}

AStaticMeshActor* AShowcaseGameMode::SpawnShape(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, UMaterialInterface* Mat)
{
	if (!Mesh)
	{
		return nullptr;
	}

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Loc, Rot, P);
	if (!Actor)
	{
		return nullptr;
	}

	UStaticMeshComponent* Comp = Actor->GetStaticMeshComponent();
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetStaticMesh(Mesh);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetCastShadow(true);
	if (Mat)
	{
		Comp->SetMaterial(0, Mat);
	}
	Actor->SetActorScale3D(Scale);
	return Actor;
}

void AShowcaseGameMode::SpawnSoftbox(const FVector& Loc, const FRotator& Rot, float W, float H, const FLinearColor& Color, float Intensity, bool bCastShadow)
{
	// 面板本身只是一块自发光片，能骗过反射，但不会真的照亮车漆。
	// 每块面板背后补一盏同尺寸的 RectLight，才有真实的面光源高光、平方反比衰减和影子。
	const FTransform T(Rot, Loc);
	ARectLight* R = GetWorld()->SpawnActorDeferred<ARectLight>(ARectLight::StaticClass(), T, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!R)
	{
		return;
	}
	if (URectLightComponent* C = Cast<URectLightComponent>(R->GetLightComponent()))
	{
		C->SetMobility(EComponentMobility::Movable);
		C->SetSourceWidth(W);
		C->SetSourceHeight(H);
		C->SetIntensity(Intensity);
		C->SetLightColor(Color);
		C->SetCastShadows(bCastShadow);
		C->SetAttenuationRadius(3000.0f);
		C->SetVolumetricScatteringIntensity(0.0f);
	}
	R->FinishSpawning(T);

	AreaLights.Add(R);
	AreaBaseIntensity.Add(Intensity);
}

void AShowcaseGameMode::BuildStudio()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube1.Cube1"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UE_LOG(LogTemp, Log, TEXT("[Showcase] 展厅网格 Cube=%s Cylinder=%s"), Cube ? TEXT("ok") : TEXT("缺失"), Cylinder ? TEXT("ok") : TEXT("缺失"));

	// 地面交给 BackdropScenery 的水面（7 km 见方、镜面反射），这里不再铺实体地板

	// 展台（顶面正好在 Z=0，比水面高 2 cm，像浮在水上的圆盘）
	SpawnShape(Cylinder, FVector(0, 0, -7.0f), FRotator::ZeroRotator, FVector(8.0f, 8.0f, 0.14f),
		MakeStudioMat(FLinearColor(0.05f, 0.05f, 0.056f), 0.93f, 0.0f, FLinearColor::Black));

	// 展台边缘一圈灯带（地脚光）
	SpawnShape(Cylinder, FVector(0, 0, -14.0f), FRotator::ZeroRotator, FVector(8.35f, 8.35f, 0.03f),
		MakeStudioMat(FLinearColor(0.05f, 0.05f, 0.05f), 1.0f, 0.0f, FLinearColor(1.0f, 0.92f, 0.78f) * 0.45f));

	// 展台周围一圈低角度灯：专门把车身下半部（门槛、轮拱、轮胎）托起来
	for (int32 i = 0; i < 8; ++i)
	{
		const float Rad = FMath::DegreesToRadians(i * 45.0f);
		const FVector Loc(455.0f * FMath::Cos(Rad), 455.0f * FMath::Sin(Rad), 64.0f);
		if (APointLight* L = GetWorld()->SpawnActor<APointLight>(Loc, FRotator::ZeroRotator))
		{
			StudioPointLights.Add(L);
			if (UPointLightComponent* C = Cast<UPointLightComponent>(L->GetLightComponent()))
			{
				C->SetMobility(EComponentMobility::Movable);
				C->SetIntensity(1200.0f);
				C->SetAttenuationRadius(850.0f);
				C->SetLightColor(FLinearColor(1.0f, 0.95f, 0.86f));
				C->SetCastShadows(false);
			}
		}
	}

	// 原来的三面暗房墙已经撤掉：现在靠远景层（城市 / 山脊）撑住背景，
	// 否则墙会把外景整片挡住，展示模式永远是三堵黑墙。

	// ---- 远景层：车头方向的城市天际线、车尾方向的山脊、演示模式的水面与波光 ----
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Scenery = GetWorld()->SpawnActor<ABackdropScenery>(ABackdropScenery::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, SP);
		if (Scenery)
		{
			Scenery->Setup(StudioMat);
			Scenery->SetWaterVisible(!bInTest);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[Scenery] 远景层生成失败"));
		}
	}

	// ---- 柔光箱：沿用 demo 的发光方块（Lumen 靠它们出光/出车漆反射），顶灯抬到镜头外 ----
	const FLinearColor Soft(1.0f, 0.98f, 0.95f);
	const FLinearColor Cool(0.80f, 0.88f, 1.0f);

	// 灯架材质：哑光炭黑金属，跟发光面拉开对比
	UMaterialInstanceDynamic* StandMat = MakeStudioMat(FLinearColor(0.026f, 0.028f, 0.032f), 0.45f, 0.70f, FLinearColor::Black);
	// 灯体背板：没有壳的发光片怎么看都像贴图，补一层深灰外壳才像灯
	UMaterialInstanceDynamic* HousingMat = MakeStudioMat(FLinearColor(0.020f, 0.021f, 0.024f), 0.55f, 0.30f, FLinearColor::Black);

	// 灯架：底盘（半沉进水里）+ 立柱 + 顶部卡箍。FootXY 是落点，PanelBottom 是面板底面高度
	auto AddStand = [&](const FVector2D& FootXY, float PanelBottom, float PostW, float BaseR)
	{
		if (!StandMat)
		{
			return;
		}

		// 底盘：中心压在 Z=-2（水面），上半截露出来，看上去是压在水上的
		SpawnShape(Cylinder, FVector(FootXY.X, FootXY.Y, -2.0f), FRotator::ZeroRotator,
			FVector(BaseR, BaseR, 0.09f), StandMat);

		const float Bottom = 2.0f;
		const float Top = FMath::Max(Bottom + 10.0f, PanelBottom);
		const float H = Top - Bottom;

		// 立柱
		SpawnShape(Cube, FVector(FootXY.X, FootXY.Y, Bottom + H * 0.5f), FRotator::ZeroRotator,
			FVector(PostW, PostW, H * 0.01f), StandMat);

		// 顶部卡箍：比柱子粗一圈，把灯体和立柱接住
		SpawnShape(Cube, FVector(FootXY.X, FootXY.Y, Top - 5.0f), FRotator::ZeroRotator,
			FVector(PostW * 2.8f, PostW * 2.8f, 0.10f), StandMat);
	};

	// 顶部主柔光箱（13 m 高，所有机位都在画外，不需要支架）
	SpawnShape(Cube, FVector(0.0f, 40.0f, 1300.0f), FRotator::ZeroRotator, FVector(5.0f, 2.0f, 0.08f),
		MakeStudioMat(Soft * 0.9f, 1.0f, 0.0f, Soft * 13.0f));

	// 面光源总强度系数：调试用 -areascale=0.6 可以一次编译跑多档对比
	float AreaScale = 1.0f;
	FParse::Value(FCommandLine::Get(), TEXT("areascale="), AreaScale);
	AreaScale = FMath::Clamp(AreaScale, 0.0f, 10.0f);

	// 顶灯：朝下，负责车顶/机盖的大面高光和整车的接地软影（唯一开投影的面光源）
	SpawnSoftbox(FVector(0.0f, 40.0f, 1290.0f), FRotator(-90.0f, 0.0f, 0.0f), 200.0f, 500.0f,
		Soft, 24000.0f * AreaScale, true);

	// ---- 左右侧光：面板 8×200×160 cm，底面在 Z=300，用单根立柱撑住 ----
	for (int32 s = 0; s < 2; ++s)
	{
		const float Sx = (s == 0) ? 1.0f : -1.0f;
		const FLinearColor C = (s == 0) ? Soft : Cool;
		const float G = (s == 0) ? 1.6f : 1.5f;

		SpawnShape(Cube, FVector(Sx * 950.0f, -60.0f, 380.0f), FRotator::ZeroRotator,
			FVector(0.08f, 2.0f, 1.6f), MakeStudioMat(C * 0.9f, 1.0f, 0.0f, C * G));

		// 背板：往背离车的一侧挪 7 cm，略大一圈，把灯的厚边包住
		SpawnShape(Cube, FVector(Sx * 957.0f, -60.0f, 380.0f), FRotator::ZeroRotator,
			FVector(0.10f, 2.06f, 1.66f), HousingMat);

		// 侧光面光源：必须转到朝车（+X 侧的面板朝 -X，另一侧朝 +X），否则光会朝外打到水上
		SpawnSoftbox(FVector(Sx * 944.0f, -60.0f, 380.0f), FRotator(0.0f, (Sx > 0.0f) ? 180.0f : 0.0f, 0.0f),
			200.0f, 160.0f, C, ((Sx > 0.0f) ? 14400.0f : 9600.0f) * AreaScale, (Sx > 0.0f));

		AddStand(FVector2D(Sx * 950.0f, -60.0f), 300.0f, 0.06f, 0.62f);
	}

	// ---- 车尾轮廓光：320×8×100 cm 横条，底面 Z=350，用两根立柱 ----
	SpawnShape(Cube, FVector(0.0f, -1050.0f, 400.0f), FRotator::ZeroRotator, FVector(3.2f, 0.08f, 1.0f),
		MakeStudioMat(Cool * 0.9f, 1.0f, 0.0f, Cool * 2.0f));
	SpawnShape(Cube, FVector(0.0f, -1057.0f, 400.0f), FRotator::ZeroRotator, FVector(3.26f, 0.10f, 1.06f),
		HousingMat);
	// 车尾轮廓光面光源：朝 +Y（车头方向），给尾部切一条冷色边缘
	SpawnSoftbox(FVector(0.0f, -1044.0f, 400.0f), FRotator(0.0f, 90.0f, 0.0f), 320.0f, 100.0f,
		Cool, 7200.0f * AreaScale, false);
	AddStand(FVector2D(-128.0f, -1050.0f), 350.0f, 0.055f, 0.52f);
	AddStand(FVector2D(128.0f, -1050.0f), 350.0f, 0.055f, 0.52f);



	// 主光：唯一投影的光源，负责把车压在展台上（有阴影才不飘）
	if (ADirectionalLight* Dir = GetWorld()->SpawnActor<ADirectionalLight>(FVector(0, 0, 800.0f), FRotator(-46.0f, -32.0f, 0.0f)))
	{
		Sun = Dir;
		if (UDirectionalLightComponent* C = Cast<UDirectionalLightComponent>(Dir->GetLightComponent()))
		{
			C->SetMobility(EComponentMobility::Movable);
			C->SetIntensity(3.5f);
			C->SetLightColor(FLinearColor(1.0f, 0.97f, 0.93f));
			C->SetCastShadows(true);
			C->SetLightSourceAngle(0.6f);
			C->SetVolumetricScatteringIntensity(0.0f);
			// 阴影范围从 900 m 收到 300 m：VDM 只有前几级落在车上，范围越大每级越粗，接地的影子就越飘
			C->DynamicShadowDistanceMovableLight = 30000.0f;
			C->DynamicShadowCascades = 4;
		}
	}

	// 天光：实时抓取天空球，给暗部一点环境色
	if (ASkyLight* Sky = GetWorld()->SpawnActor<ASkyLight>(FVector(0.0f, 0.0f, 300.0f), FRotator::ZeroRotator))
	{
		SkyLight = Sky;
		if (USkyLightComponent* C = Sky->GetLightComponent())
		{
			C->SetMobility(EComponentMobility::Movable);
			C->SourceType = ESkyLightSourceType::SLS_CapturedScene;
			C->bRealTimeCapture = false;
			C->bLowerHemisphereIsBlack = false;
			C->SetIntensity(0.6f);
			C->SetLightColor(FLinearColor(0.72f, 0.80f, 1.0f));
			C->SetCastShadows(false);
		}
	}

	// 雾
	if (AExponentialHeightFog* NewFog = GetWorld()->SpawnActor<AExponentialHeightFog>(FVector(0, 0, -100.0f), FRotator::ZeroRotator))
	{
		Fog = NewFog;
		if (UExponentialHeightFogComponent* C = Fog->GetComponent())
		{
			C->SetFogDensity(0.008f);
			C->SetFogHeightFalloff(0.15f);
			C->SetFogInscatteringColor(FLinearColor(0.03f, 0.035f, 0.05f));
			C->SetStartDistance(600.0f);

			// 体积雾：让空气里有一点介质，太阳斜射时车顶、路面上才有光柱和体积感；
			// 距离只给 75 m，再远交给解析雾，省得把 2 km 外的城市糊成一堵墙
			C->SetVolumetricFog(true);
			C->SetVolumetricFogAlbedo(FColor(206, 218, 236));
			C->SetVolumetricFogExtinctionScale(2.2f);
			C->SetVolumetricFogScatteringDistribution(0.42f);
			C->SetVolumetricFogDistance(7500.0f);
			C->SetVolumetricFogStartDistance(250.0f);
		}
	}

	// 后处理
	if (APostProcessVolume* PPV = GetWorld()->SpawnActor<APostProcessVolume>(FVector(0, 0, 300.0f), FRotator::ZeroRotator))
	{
		PostVolume = PPV;
		PPV->bUnbound = true;
		FPostProcessSettings& S = PPV->Settings;

		S.bOverride_AutoExposureMethod = true;
		S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = 10.45f;

		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = 0.18f;
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.45f;
		S.bOverride_WhiteTemp = true;
		S.WhiteTemp = 6200.0f;
		S.bOverride_AmbientOcclusionIntensity = true;
		S.AmbientOcclusionIntensity = 1.0f;

		// ---- GI / 反射明确走 Lumen，并抬高采样质量：车漆是镜面级粗糙度，质量不够就是一片糊 ----
		S.bOverride_DynamicGlobalIlluminationMethod = true;
		S.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::Lumen;
		S.bOverride_ReflectionMethod = true;
		S.ReflectionMethod = EReflectionMethod::Lumen;

		S.bOverride_LumenSceneLightingQuality = true;
		S.LumenSceneLightingQuality = 2.0f;
		S.bOverride_LumenFinalGatherQuality = true;
		S.LumenFinalGatherQuality = 3.0f;
		S.bOverride_LumenReflectionQuality = true;
		S.LumenReflectionQuality = 2.0f;
		S.bOverride_LumenSceneDetail = true;
		S.LumenSceneDetail = 1.2f;
		S.bOverride_LumenMaxTraceDistance = true;
		S.LumenMaxTraceDistance = 8000.0f;

		// ---- 环境光遮蔽：车底、轮拱、门缝这些位置要靠 AO 压出接触阴影，否则整车像贴图 ----
		S.bOverride_AmbientOcclusionRadius = true;
		S.AmbientOcclusionRadius = 60.0f;
		S.bOverride_AmbientOcclusionPower = true;
		S.AmbientOcclusionPower = 1.4f;

		// ---- 调色：轻微提对比、一点点暖，别把黄昏的金色压掉 ----
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(0.97f, 0.98f, 1.00f, 1.0f);
		S.bOverride_ColorContrast = true;
		S.ColorContrast = FVector4(1.03f, 1.03f, 1.04f, 1.0f);
		S.bOverride_ColorGain = true;
		S.ColorGain = FVector4(1.015f, 1.000f, 0.985f, 1.0f);

		// 极轻微的镜头色散，只在画面边缘可见，制造"实拍镜头"的错觉
		S.bOverride_SceneFringeIntensity = true;
		S.SceneFringeIntensity = 0.28f;
	}
}

void AShowcaseGameMode::BuildSky()
{
	// 白天是 HDR 立方体贴图、黑夜是 2D EXR，两种采样方式不同，各做一套材质
	UMaterialInterface* DayBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Showcase/M_SkyDome_Day.M_SkyDome_Day"));
	UMaterialInterface* NightBase = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Showcase/M_SkyDome_Night.M_SkyDome_Night"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!DayBase || !NightBase || !Sphere)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Sky] 缺少天空材质或 Sphere，天空球跳过 Day=%s Night=%s"),
			DayBase ? TEXT("ok") : TEXT("缺失"), NightBase ? TEXT("ok") : TEXT("缺失"));
		return;
	}

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SkyDome = GetWorld()->SpawnActor<AStaticMeshActor>(FVector(0.0f, 30000.0f, 0.0f), FRotator::ZeroRotator, P);
	if (!SkyDome)
	{
		return;
	}

	SkyMatDay = UMaterialInstanceDynamic::Create(DayBase, this);
	SkyMatNight = UMaterialInstanceDynamic::Create(NightBase, this);
	SkyMat = SkyMatDay;
	UStaticMeshComponent* Comp = SkyDome->GetStaticMeshComponent();
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetStaticMesh(Sphere);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetCastShadow(false);
	Comp->bCastDynamicShadow = false;
	Comp->SetMaterial(0, SkyMat);
	SkyDome->SetActorScale3D(FVector(60000.0f, 60000.0f, 60000.0f));
	UE_LOG(LogTemp, Log, TEXT("[Sky] 天空球已生成 半径=30km"));
}

void AShowcaseGameMode::BuildAtmosphere()
{
	// 黄昏 / 雨天不用 HDR：实时大气 + 体积云 + 定向光
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (ASkyAtmosphere* A = GetWorld()->SpawnActor<ASkyAtmosphere>(ASkyAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P))
	{
		SkyAtmos = A;
		if (USkyAtmosphereComponent* C = A->GetComponent())
		{
			C->SetMobility(EComponentMobility::Movable);
			C->SetMultiScatteringFactor(2.0f);
			C->SetVisibility(false);
		}
	}

	if (AVolumetricCloud* V = GetWorld()->SpawnActor<AVolumetricCloud>(AVolumetricCloud::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, P))
	{
		CloudLayer = V;
		if (UVolumetricCloudComponent* C = V->FindComponentByClass<UVolumetricCloudComponent>())
		{
			C->SetMobility(EComponentMobility::Movable);
			C->SetLayerBottomAltitude(4.0f);
			C->SetLayerHeight(9.0f);
			C->SetTracingMaxDistance(45.0f);
			C->SetbUsePerSampleAtmosphericLightTransmittance(true);
			C->SetVisibility(false);
		}
	}
}

void AShowcaseGameMode::BuildRain()
{
	// 雨滴后期材质（材质域=后期处理，内部取 后期处理输入3）
	RainPPMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/材质/雨滴/雨滴.雨滴"));
	if (!RainPPMat)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Rain] 缺少 /Game/材质/雨滴/雨滴"));
	}

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	RainFX = GetWorld()->SpawnActor<ARainFX>(ARainFX::StaticClass(), FVector(0.0f, 0.0f, -100000.0f), FRotator::ZeroRotator, P);
	if (RainFX)
	{
		RainFX->Setup(StudioMat);
		RainFX->SetRainAmount(0.62f);   // 轻度下雨
		RainFX->SetRainActive(false);
	}
}

void AShowcaseGameMode::SetDayNight(bool bWantNight)
{
	SetEnvironment(bWantNight ? EShowcaseEnv::Night : EShowcaseEnv::Day);
}

void AShowcaseGameMode::SetEnvironment(EShowcaseEnv NewEnv)
{
	Env = NewEnv;
	ApplyEnvironment();
}

void AShowcaseGameMode::SetTestMode(bool bWantTest)
{
	bInTest = bWantTest;
	// 水盘有 7 km 见方，上了赛道会从护栏外面铺出来，必须藏掉
	if (Scenery)
	{
		Scenery->SetWaterVisible(!bWantTest);
	}
	ApplyEnvironment();
}

void AShowcaseGameMode::DebugSetSkyBrightness(float Brightness)
{
	bSkyOverride = true;
	SkyOverrideValue = Brightness;
	if (SkyMat)
	{
		SkyMat->SetScalarParameterValue(TEXT("SkyBrightness"), Brightness);
	}
}

void AShowcaseGameMode::ApplyEnvironment()
{
	const bool bNight = (Env == EShowcaseEnv::Night);
	const bool bDusk = (Env == EShowcaseEnv::Dusk);
	const bool bRain = (Env == EShowcaseEnv::Rain);
	const bool bAtmos = bDusk || bRain;

	// ---- 定向光（太阳）----
	if (UDirectionalLightComponent* C = Sun ? Cast<UDirectionalLightComponent>(Sun->GetLightComponent()) : nullptr)
	{
		C->SetAtmosphereSunLight(bAtmos);

		if (bDusk)
		{
			// 落日：几乎贴着地平线，橙红，光柱穿过云层
			C->SetIntensity(9.5f);
			C->SetLightColor(FLinearColor(1.0f, 0.64f, 0.38f));
			C->SetVolumetricScatteringIntensity(2.2f);
			Sun->SetActorRotation(FRotator(-13.0f, -104.0f, 0.0f));
		}
		else if (bRain)
		{
			// 阴雨：冷灰、压得很低
			C->SetIntensity(2.0f);
			C->SetLightColor(FLinearColor(0.62f, 0.68f, 0.78f));
			C->SetVolumetricScatteringIntensity(0.6f);
			Sun->SetActorRotation(FRotator(-52.0f, -76.0f, 0.0f));
		}
		else if (bNight)
		{
			C->SetIntensity(0.9f);
			C->SetLightColor(FLinearColor(0.52f, 0.66f, 1.0f));
			C->SetVolumetricScatteringIntensity(0.0f);
			Sun->SetActorRotation(FRotator(-24.0f, -138.0f, 0.0f));
		}
		else
		{
			// 白天：略微收一档太阳和色温，别把路面和车身烤白
			C->SetIntensity(bInTest ? 3.30f : 3.20f);
			C->SetLightColor(FLinearColor(1.0f, 0.95f, 0.89f));
			C->SetVolumetricScatteringIntensity(1.25f);
			Sun->SetActorRotation(FRotator(-46.0f, -32.0f, 0.0f));
		}
	}

	// ---- 天空球（HDR/EXR）只给白天和黑夜，黄昏雨天用大气 ----
	if (SkyDome)
	{
		SkyDome->SetActorHiddenInGame(bAtmos);
	}

	if (SkyMat && SkyDome && !bAtmos)
	{
		UMaterialInstanceDynamic* Active = bNight ? SkyMatNight : SkyMatDay;
		if (Active)
		{
			SkyMat = Active;
			SkyDome->GetStaticMeshComponent()->SetMaterial(0, Active);
			// 展厅已经改成户外水台，天空球亮度跟赛道统一，不再压黑；
			// 赛道白天把天光球提亮一点，让"天比地亮"，画面才不会整体发闷
			const float SkyBrightness = bSkyOverride ? SkyOverrideValue
				: (bNight ? 0.50f : (bInTest ? 1.12f : 0.92f));
			Active->SetScalarParameterValue(TEXT("SkyBrightness"), SkyBrightness);
		}
	}

	// ---- 大气 / 体积云 ----
	if (USkyAtmosphereComponent* C = SkyAtmos ? SkyAtmos->GetComponent() : nullptr)
	{
		C->SetVisibility(bAtmos);
		if (bDusk)
		{
			// 大气按物理量算出来的亮度很高，这里把整体亮度压回现有曝光体系能接受的区间
			C->SetSkyAndAerialPerspectiveLuminanceFactor(FLinearColor(0.42f, 0.37f, 0.36f));
			C->SetSkyLuminanceFactor(FLinearColor(1.00f, 0.95f, 0.92f));
		}
		else if (bRain)
		{
			C->SetSkyAndAerialPerspectiveLuminanceFactor(FLinearColor(0.52f, 0.55f, 0.60f));
			C->SetSkyLuminanceFactor(FLinearColor(0.76f, 0.78f, 0.83f));
		}
	}

	if (UVolumetricCloudComponent* C = CloudLayer ? CloudLayer->FindComponentByClass<UVolumetricCloudComponent>() : nullptr)
	{
		C->SetVisibility(bAtmos);
		if (bDusk)
		{
			C->SetLayerBottomAltitude(12.0f);
			C->SetLayerHeight(6.0f);
			C->SetTracingMaxDistance(40.0f);
		}
		else if (bRain)
		{
			// 雨天的云压得更低、更厚，几乎是一整片
			C->SetLayerBottomAltitude(2.2f);
			C->SetLayerHeight(6.0f);
			C->SetTracingMaxDistance(60.0f);
		}
	}

	// ---- 天光 ----
	if (USkyLightComponent* C = SkyLight ? SkyLight->GetLightComponent() : nullptr)
	{
		if (bAtmos)
		{
			// 大气天空要靠实时捕获才能进天光
			C->SetRealTimeCaptureEnabled(true);
			C->SetIntensity(bRain ? (bInTest ? 1.15f : 4.50f) : (bInTest ? 1.15f : 6.00f));
			C->SetLightColor(bRain ? FLinearColor(0.62f, 0.68f, 0.78f) : FLinearColor(1.0f, 0.72f, 0.48f));
		}
		else
		{
			C->SetRealTimeCaptureEnabled(false);
			// 展厅里必须压住天光，否则 Lumen 一反弹整个影棚会发白，金属车漆也没有层次；
			// 只有上了赛道（露天）才让天光真正参与照明。
			const float SkyIntensity = bInTest ? (bNight ? 0.20f : 0.30f) : (bNight ? 0.04f : 0.11f);
			C->SetIntensity(SkyIntensity);
			C->SetLightColor(bNight ? FLinearColor(0.42f, 0.55f, 1.0f) : FLinearColor(0.72f, 0.80f, 1.0f));
			C->RecaptureSky();
		}
	}

	// ---- 雾 ----
	// 撤掉暗房后全场都是户外，雾按"空气"来配：太浓会把 2~4 km 外的城市山脊整片糊成黑墙
	if (UExponentialHeightFogComponent* C = Fog ? Fog->GetComponent() : nullptr)
	{
		C->SetStartDistance(0.0f);

		if (bRain)
		{
			C->SetFogDensity(0.0028f);
			C->SetFogInscatteringColor(FLinearColor(0.085f, 0.095f, 0.110f));
		}
		else if (bDusk)
		{
			C->SetFogDensity(0.00009f);
			C->SetFogInscatteringColor(FLinearColor(0.22f, 0.11f, 0.06f));
		}
		else if (bNight)
		{
			C->SetFogDensity(0.000030f);
			C->SetFogInscatteringColor(FLinearColor(0.030f, 0.038f, 0.062f));
		}
		else
		{
			C->SetFogDensity(0.000050f);
			C->SetFogHeightFalloff(0.22f);
			C->SetFogInscatteringColor(FLinearColor(0.30f, 0.38f, 0.50f));
		}

		// 体积雾只在赛道上开：展台那圈天空球只有几十米远，一开体积雾整片天就被糊成灰墙
		C->SetVolumetricFog(bInTest);
		C->SetVolumetricFogDistance(4500.0f);
		const float VolExt = bRain ? 0.35f : (bDusk ? 1.6f : (bNight ? 0.30f : 1.35f));
		C->SetVolumetricFogExtinctionScale(VolExt);
		C->SetVolumetricFogAlbedo(bDusk ? FColor(236, 210, 186)
			: (bRain ? FColor(198, 206, 216) : (bNight ? FColor(118, 138, 178) : FColor(206, 218, 236))));
	}

	// ---- 后期：雨滴材质 + 曝光 ----
	if (PostVolume)
	{
		FPostProcessSettings& S = PostVolume->Settings;

		S.WeightedBlendables.Array.Reset();
		if (bRain && RainPPMat)
		{
			S.WeightedBlendables.Array.Add(FWeightedBlendable(0.30f, RainPPMat));
		}

		S.bOverride_AutoExposureBias = true;
		S.AutoExposureBias = bDusk ? 9.05f : (bRain ? 10.15f : (bNight ? 10.70f : 10.45f));

		S.bOverride_WhiteTemp = true;
		S.WhiteTemp = bDusk ? 5200.0f : (bRain ? 7400.0f : 6200.0f);

		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = bDusk ? 0.55f : (bRain ? 0.30f : 0.18f);

		// 白天压过环境光后补一点对比，画面才不会发灰；黄昏/雨天保持原来的柔和调
		const bool bDay = !bNight && !bDusk && !bRain;
		S.bOverride_ColorContrast = true;
		S.ColorContrast = FVector4(bDay ? 1.06f : 1.03f, bDay ? 1.06f : 1.03f, bDay ? 1.06f : 1.04f, 1.0f);
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(bDay ? 0.96f : 0.97f, bDay ? 0.97f : 0.98f, 1.00f, 1.0f);
	}

	for (APointLight* L : StudioPointLights)
	{
		if (L)
		{
			if (UPointLightComponent* C = Cast<UPointLightComponent>(L->GetLightComponent()))
			{
				C->SetIntensity(bDusk ? 1100.0f : (bRain ? 950.0f : (bNight ? 900.0f : 1500.0f)));
			}
		}
	}

	// ---- 柔光箱面光源：按环境整体缩放 ----
	// 白天太阳说了算，棚灯只负责勾形（0.5）；黄昏太阳很斜，靠棚灯补亮侧面（1.0）；
	// 雨天云层压掉太阳，棚灯撑主光（0.95）；夜里棚灯就是唯一主光（1.0）
	const float AreaEnv = bRain ? 0.95f : (bDusk ? 1.0f : (bNight ? 1.0f : 0.50f));
	for (int32 i = 0; i < AreaLights.Num(); ++i)
	{
		if (ARectLight* L = AreaLights[i])
		{
			if (URectLightComponent* C = Cast<URectLightComponent>(L->GetLightComponent()))
			{
				const float Base = AreaBaseIntensity.IsValidIndex(i) ? AreaBaseIntensity[i] : 0.0f;
				C->SetIntensity(Base * AreaEnv);
			}
		}
	}

	// ---- 雨丝：演示模式和测试模式共用同一套，雨天就一直下 ----
	if (RainFX)
	{
		RainFX->SetRainActive(bRain);
	}

	// ---- 远景层跟着环境换色 ----
	if (Scenery)
	{
		Scenery->ApplyEnv(static_cast<int32>(Env));
		Scenery->SetWaterVisible(!bInTest);
	}

	{
		const TCHAR* EnvName = bDusk ? TEXT("Dusk") : (bRain ? TEXT("Rain") : (bNight ? TEXT("Night") : TEXT("Day")));
		UE_LOG(LogTemp, Log, TEXT("[Env] 应用 %s 太阳=%s 强度=%.2f 天光=%s 雾=%s"),
			EnvName,
			(Sun && Sun->GetLightComponent() && Sun->GetLightComponent()->IsVisible()) ? TEXT("可见") : TEXT("不可见"),
			Sun && Sun->GetLightComponent() ? Sun->GetLightComponent()->Intensity : 0.0f,
			SkyLight ? TEXT("有") : TEXT("无"),
			Fog ? TEXT("有") : TEXT("无"));
	}
}

