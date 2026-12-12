#include "BackdropScenery.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// 相机跑出这个半径就整体吸附过去。
	// 必须小于「演示区(0,0) → 测试赛道(500000,60000)」的约 5.6 km，
	// 又要大于单条赛道的长度(1 km)，否则跑着跑着远景会跳一下。
	constexpr float ScenerySnapRadius = 250000.0f;   // 2.5 km

	// 城市三层：车头前方，越远越高越淡
	constexpr float CityRingNear = 2400.0f;
	constexpr float CityRingMid = 3400.0f;
	constexpr float CityRingFar = 4600.0f;
}

ABackdropScenery::ABackdropScenery()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

UInstancedStaticMeshComponent* ABackdropScenery::MakeISM(const TCHAR* Name, UStaticMesh* Mesh, UMaterialInterface* Mat)
{
	if (!Mesh)
	{
		return nullptr;
	}

	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, Name);
	if (!C)
	{
		return nullptr;
	}

	C->SetFlags(RF_Transient);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(false);
	C->bCastDynamicShadow = false;
	// 远景只负责"看着有东西"，不参与 GI/DFAO，否则大体积建筑会把整个场景的亮度带跑
	C->bAffectDynamicIndirectLighting = false;
	C->bAffectDistanceFieldLighting = false;
	C->bUseAsOccluder = false;
	C->SetCanEverAffectNavigation(false);
	C->SetCullDistances(0, 0);

	if (Mat)
	{
		C->SetMaterial(0, Mat);
	}

	AddInstanceComponent(C);
	C->RegisterComponent();
	C->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	return C;
}

UMaterialInstanceDynamic* ABackdropScenery::MakeMat(UMaterialInterface* Base, const FLinearColor& BaseColor, float Rough, float Metal, const FLinearColor& Emissive)
{
	if (!Base)
	{
		return nullptr;
	}

	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
	if (M)
	{
		M->SetVectorParameterValue(TEXT("BaseColor"), BaseColor);
		M->SetScalarParameterValue(TEXT("Roughness"), Rough);
		M->SetScalarParameterValue(TEXT("Metallic"), Metal);
		M->SetVectorParameterValue(TEXT("Emissive"), Emissive);
		M->SetVectorParameterValue(TEXT("EmissiveColor"), Emissive);
	}
	return M;
}

void ABackdropScenery::LogMaterialParams()
{
	if (!StudioMatBase)
	{
		return;
	}

	TArray<FMaterialParameterInfo> Infos;
	TArray<FGuid> Ids;
	FString S;

	if (UMaterial* Base = Cast<UMaterial>(StudioMatBase))
	{
		Base->GetAllVectorParameterInfo(Infos, Ids);
		for (const FMaterialParameterInfo& I : Infos)
		{
			S += I.Name.ToString() + TEXT(" ");
		}
		UE_LOG(LogTemp, Log, TEXT("[Scenery] M_Studio 矢量参数: %s"), *S);

		S.Reset();
		Base->GetAllScalarParameterInfo(Infos, Ids);
		for (const FMaterialParameterInfo& I : Infos)
		{
			S += I.Name.ToString() + TEXT(" ");
		}
		UE_LOG(LogTemp, Log, TEXT("[Scenery] M_Studio 标量参数: %s"), *S);

		S.Reset();
		Base->GetAllTextureParameterInfo(Infos, Ids);
		for (const FMaterialParameterInfo& I : Infos)
		{
			S += I.Name.ToString() + TEXT(" ");
		}
		UE_LOG(LogTemp, Log, TEXT("[Scenery] M_Studio 贴图参数: %s"), *S);
	}
}

void ABackdropScenery::Setup(UMaterialInterface* StudioBase)
{
	if (bBuilt || !StudioBase)
	{
		return;
	}

	StudioMatBase = StudioBase;
	LogMaterialParams();

	BuildCity();
	BuildHills();
	BuildWater();
	BuildGlints();

	RefreshBounds();
	bBuilt = true;

	UE_LOG(LogTemp, Log, TEXT("[Scenery] 城市远=%d 中=%d 近=%d 侧=%d 灯=%d | 山远=%d 近=%d | 波光=%d"),
		CityFar ? CityFar->GetInstanceCount() : 0,
		CityMid ? CityMid->GetInstanceCount() : 0,
		CityNear ? CityNear->GetInstanceCount() : 0,
		CitySide ? CitySide->GetInstanceCount() : 0,
		CityLights ? CityLights->GetInstanceCount() : 0,
		HillFar ? HillFar->GetInstanceCount() : 0,
		HillNear ? HillNear->GetInstanceCount() : 0,
		GlintGroups.Num());

	ApplyEnv(CurEnv);
}

void ABackdropScenery::RefreshBounds()
{
	TArray<UInstancedStaticMeshComponent*> All;
	All.Add(CityFar);
	All.Add(CityMid);
	All.Add(CityNear);
	All.Add(CitySide);
	All.Add(CityLights);
	All.Add(HillFar);
	All.Add(HillNear);
	All.Add(WaterSurface);
	for (UInstancedStaticMeshComponent* G : GlintGroups)
	{
		All.Add(G);
	}

	// 实例是在注册之后才加进去的，包围盒必须手动刷，否则会被视锥剔除（打包版尤其明显）
	for (UInstancedStaticMeshComponent* C : All)
	{
		if (C)
		{
			C->UpdateBounds();
			C->MarkRenderStateDirty();
		}
	}
}

void ABackdropScenery::BuildCity()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube1.Cube1"));
	if (!Cube)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Scenery] 找不到 Cube，城市跳过"));
		return;
	}

	MatCityFar = MakeMat(StudioMatBase, FLinearColor(0.26f, 0.31f, 0.40f), 1.0f, 0.0f, FLinearColor::Black);
	MatCityMid = MakeMat(StudioMatBase, FLinearColor(0.20f, 0.24f, 0.32f), 1.0f, 0.0f, FLinearColor::Black);
	MatCityNear = MakeMat(StudioMatBase, FLinearColor(0.15f, 0.18f, 0.25f), 0.95f, 0.0f, FLinearColor::Black);
	MatCitySide = MakeMat(StudioMatBase, FLinearColor(0.17f, 0.21f, 0.28f), 1.0f, 0.0f, FLinearColor::Black);
	MatCityLights = MakeMat(StudioMatBase, FLinearColor(0.02f, 0.02f, 0.025f), 0.9f, 0.0f, FLinearColor(1.0f, 0.74f, 0.42f) * 12.0f);

	CityFar = MakeISM(TEXT("CityFar"), Cube, MatCityFar);
	CityMid = MakeISM(TEXT("CityMid"), Cube, MatCityMid);
	CityNear = MakeISM(TEXT("CityNear"), Cube, MatCityNear);
	CitySide = MakeISM(TEXT("CitySide"), Cube, MatCitySide);
	CityLights = MakeISM(TEXT("CityLights"), Cube, MatCityLights);

	FRandomStream Rnd(20261207);

	// 楼：X/Y/W/D/H 全用米，AddInstance 里转 cm
	auto AddTower = [](UInstancedStaticMeshComponent* ISM, float X, float Y, float W, float D, float H)
	{
		if (!ISM)
		{
			return;
		}
		ISM->AddInstance(FTransform(FRotator::ZeroRotator,
			FVector(X * 100.0f, Y * 100.0f, H * 50.0f),
			FVector(W, D, H)));
	};

	// 楼面窗点：贴在朝向原点的那一面，远处看是一片细碎的灯
	auto AddWindows = [&Rnd](UInstancedStaticMeshComponent* ISM, float X, float Y, float W, float D, float H)
	{
		if (!ISM)
		{
			return;
		}

		const bool bXFace = (FMath::Abs(X) * D) > (FMath::Abs(Y) * W);
		const int32 N = Rnd.RandRange(6, 12);
		for (int32 k = 0; k < N; ++k)
		{
			const float Z = H * Rnd.FRandRange(0.12f, 0.94f);
			const float Wd = Rnd.FRandRange(1.5f, 3.5f);
			const float Ht = Rnd.FRandRange(1.2f, 2.8f);
			FVector P;
			FVector S;
			if (bXFace)
			{
				const float Sx = (X > 0.0f) ? -1.0f : 1.0f;
				P = FVector(X + Sx * (W * 0.5f + 0.15f), Y + Rnd.FRandRange(-D * 0.32f, D * 0.32f), Z);
				S = FVector(0.5f, Wd, Ht);
			}
			else
			{
				const float Sy = (Y > 0.0f) ? -1.0f : 1.0f;
				P = FVector(X + Rnd.FRandRange(-W * 0.32f, W * 0.32f), Y + Sy * (D * 0.5f + 0.15f), Z);
				S = FVector(Wd, 0.5f, Ht);
			}
			ISM->AddInstance(FTransform(FRotator::ZeroRotator, P * 100.0f, S));
		}
	};

	// ---- 远排：只当剪影，最疏最高 ----
	for (int32 i = 0; i < 40; ++i)
	{
		const float T = (float)i / 39.0f;
		const float X = FMath::Lerp(-2600.0f, 2600.0f, T) + Rnd.FRandRange(-80.0f, 80.0f);
		const float Y = CityRingFar + Rnd.FRandRange(-330.0f, 330.0f);
		AddTower(CityFar, X, Y,
			Rnd.FRandRange(30.0f, 80.0f),
			Rnd.FRandRange(30.0f, 80.0f),
			Rnd.FRandRange(60.0f, 200.0f));
	}

	// ---- 中排：主天际线，带窗点 ----
	for (int32 i = 0; i < 44; ++i)
	{
		const float T = (float)i / 43.0f;
		const float X = FMath::Lerp(-2000.0f, 2000.0f, T) + Rnd.FRandRange(-50.0f, 50.0f);
		const float Y = CityRingMid + Rnd.FRandRange(-260.0f, 260.0f);
		const float W = Rnd.FRandRange(25.0f, 65.0f);
		const float D = Rnd.FRandRange(25.0f, 65.0f);
		const float H = Rnd.FRandRange(45.0f, 150.0f);
		AddTower(CityMid, X, Y, W, D, H);
		AddWindows(CityLights, X, Y, W, D, H);
	}

	// ---- 近排：挡住地平线的低矮近景，越近细节越实 ----
	for (int32 i = 0; i < 42; ++i)
	{
		const float T = (float)i / 41.0f;
		const float X = FMath::Lerp(-1400.0f, 1400.0f, T) + Rnd.FRandRange(-40.0f, 40.0f);
		const float Y = CityRingNear + Rnd.FRandRange(-180.0f, 180.0f);
		const float W = Rnd.FRandRange(20.0f, 52.0f);
		const float D = Rnd.FRandRange(20.0f, 52.0f);
		const float H = Rnd.FRandRange(30.0f, 95.0f);
		AddTower(CityNear, X, Y, W, D, H);
		AddWindows(CityLights, X, Y, W, D, H);
	}

	// ---- 侧翼：左右两侧各铺一列，转头也不空 ----
	for (int32 i = 0; i < 72; ++i)
	{
		const float Side = (i % 2 == 0) ? 1.0f : -1.0f;
		const float Ang = FMath::DegreesToRadians(Side * Rnd.FRandRange(32.0f, 112.0f));
		const float Rad = Rnd.FRandRange(2400.0f, 3700.0f);
		const float X = FMath::Sin(Ang) * Rad;
		const float Y = FMath::Cos(Ang) * Rad;
		AddTower(CitySide, X, Y,
			Rnd.FRandRange(22.0f, 60.0f),
			Rnd.FRandRange(22.0f, 60.0f),
			Rnd.FRandRange(35.0f, 120.0f));
	}
}

void ABackdropScenery::BuildHills()
{
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Sphere)
	{
		UE_LOG(LogTemp, Warning, TEXT("[Scenery] 找不到 Sphere，山体跳过"));
		return;
	}

	MatHillFar = MakeMat(StudioMatBase, FLinearColor(0.20f, 0.24f, 0.30f), 1.0f, 0.0f, FLinearColor::Black);
	MatHillNear = MakeMat(StudioMatBase, FLinearColor(0.12f, 0.15f, 0.19f), 1.0f, 0.0f, FLinearColor::Black);

	HillFar = MakeISM(TEXT("HillFar"), Sphere, MatHillFar);
	HillNear = MakeISM(TEXT("HillNear"), Sphere, MatHillNear);

	FRandomStream Rnd(20261208);

	// 半球埋进地表当山头：球心压在 Z=0 略下，露出上半就是山脊
	auto AddHill = [](UInstancedStaticMeshComponent* ISM, float Ang, float Rad, float W, float D, float H)
	{
		if (!ISM)
		{
			return;
		}
		const float X = FMath::Sin(Ang) * Rad;
		const float Y = FMath::Cos(Ang) * Rad;
		ISM->AddInstance(FTransform(FRotator(0.0f, FMath::RadiansToDegrees(Ang), 0.0f),
			FVector(X * 100.0f, Y * 100.0f, -H * 6.0f),
			FVector(W, D, H * 2.0f)));
	};

	// 远山：车尾方向，压在天际线上
	for (int32 i = 0; i < 30; ++i)
	{
		const float Ang = FMath::DegreesToRadians(Rnd.FRandRange(118.0f, 242.0f));
		const float Rad = Rnd.FRandRange(4700.0f, 6400.0f);
		AddHill(HillFar, Ang, Rad,
			Rnd.FRandRange(1600.0f, 3600.0f),
			Rnd.FRandRange(1400.0f, 3000.0f),
			Rnd.FRandRange(140.0f, 320.0f));
	}

	// 近丘：更矮更近，给远山垫一层
	for (int32 i = 0; i < 26; ++i)
	{
		const float Ang = FMath::DegreesToRadians(Rnd.FRandRange(125.0f, 235.0f));
		const float Rad = Rnd.FRandRange(3050.0f, 4250.0f);
		AddHill(HillNear, Ang, Rad,
			Rnd.FRandRange(900.0f, 2100.0f),
			Rnd.FRandRange(800.0f, 1800.0f),
			Rnd.FRandRange(80.0f, 190.0f));
	}
}

void ABackdropScenery::BuildWater()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube1.Cube1"));
	if (!Cube)
	{
		return;
	}

	// 水不能用 Metallic=1：金属的反射率就是 BaseColor，深色水会变成"几乎不反射"的黑板。
	// Metallic=0 + 低粗糙度，走默认 4% 的 F0 + 菲涅尔，掠射角才会把天空和车映出来。
	MatWater = MakeMat(StudioMatBase, FLinearColor(0.010f, 0.014f, 0.020f), 0.10f, 0.0f, FLinearColor::Black);
	WaterSurface = MakeISM(TEXT("Water"), Cube, MatWater);
	if (!WaterSurface)
	{
		return;
	}

	// 3 km 见方的大水盘，顶面压在 Z=-2（和原来地面同高，车与展台不会浮）
	WaterSurface->AddInstance(FTransform(FRotator::ZeroRotator,
		FVector(0.0f, 0.0f, -9.0f),
		FVector(3000.0f, 3000.0f, 0.14f)));
}

void ABackdropScenery::BuildGlints()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube1.Cube1"));
	if (!Cube)
	{
		return;
	}

	FRandomStream Rnd(20261209);

	// 分六组，每组一个 MID、一个呼吸相位，叠起来就是波光在动
	for (int32 g = 0; g < 6; ++g)
	{
		UMaterialInstanceDynamic* M = MakeMat(StudioMatBase, FLinearColor::Black, 0.35f, 0.0f,
			FLinearColor(0.86f, 0.90f, 1.0f) * 0.13f);
		// 用压扁的 Cube 而不是 Plane：Plane 是单面片，俯视平铺时会露出生硬的矩形边，
		// 看起来像水面上的碎纸；薄 Cube 从任何角度看都是一个亮点。
		UInstancedStaticMeshComponent* ISM = MakeISM(*FString::Printf(TEXT("Glint%d"), g), Cube, M);
		if (!ISM)
		{
			continue;
		}

		for (int32 i = 0; i < 1150; ++i)
		{
			const float Ang = Rnd.FRandRange(0.0f, 6.2831853f);
			const float Rad = FMath::Sqrt(Rnd.FRand()) * 78.0f + 2.5f;   // 2.5~80 m，向中心密一点
			const float X = FMath::Cos(Ang) * Rad;
			const float Y = FMath::Sin(Ang) * Rad;

			ISM->AddInstance(FTransform(FRotator(0.0f, Rnd.FRandRange(0.0f, 360.0f), 0.0f),
				FVector(X * 100.0f, Y * 100.0f, 1.2f),
				FVector(Rnd.FRandRange(0.030f, 0.095f), Rnd.FRandRange(0.016f, 0.050f), 0.006f)));
		}

		GlintGroups.Add(ISM);
		MatGlints.Add(M);
	}
}

void ABackdropScenery::SetWaterVisible(bool bVisible)
{
	bWaterOn = bVisible;

	if (WaterSurface)
	{
		WaterSurface->SetVisibility(bVisible, true);
	}
	for (UInstancedStaticMeshComponent* G : GlintGroups)
	{
		if (G)
		{
			G->SetVisibility(bVisible, true);
		}
	}
}

void ABackdropScenery::ApplyEnv(int32 EnvIndex)
{
	CurEnv = EnvIndex;

	FLinearColor CFar(0.26f, 0.31f, 0.40f);
	FLinearColor CMid(0.20f, 0.24f, 0.32f);
	FLinearColor CNear(0.15f, 0.18f, 0.25f);
	FLinearColor CSide(0.17f, 0.21f, 0.28f);
	FLinearColor HFar(0.20f, 0.24f, 0.30f);
	FLinearColor HNear(0.12f, 0.15f, 0.19f);
	FLinearColor LightGlow = FLinearColor(1.0f, 0.74f, 0.42f) * 12.0f;
	FLinearColor GlintCol(0.80f, 0.88f, 1.0f);	
	FLinearColor WaterBase(0.006f, 0.010f, 0.016f);
	float WaterRough = 0.22f;

	switch (EnvIndex)
	{
	case 1: // 黑夜：楼体几乎只有剪影，窗灯撑起整片城市
		CFar = FLinearColor(0.012f, 0.016f, 0.026f);
		CMid = FLinearColor(0.010f, 0.013f, 0.021f);
		CNear = FLinearColor(0.008f, 0.010f, 0.017f);
		CSide = FLinearColor(0.009f, 0.012f, 0.019f);
		HFar = FLinearColor(0.010f, 0.013f, 0.020f);
		HNear = FLinearColor(0.005f, 0.007f, 0.011f);
		LightGlow = FLinearColor(1.0f, 0.76f, 0.44f) * 26.0f;
		GlintCol = FLinearColor(0.72f, 0.84f, 1.0f);
		GlintPower = 0.62f;
		WaterBase = FLinearColor(0.003f, 0.005f, 0.009f);
		WaterRough = 0.24f;
		break;

	case 2: // 黄昏：暖褐 + 逆光，远层更烫
		CFar = FLinearColor(0.34f, 0.21f, 0.13f);
		CMid = FLinearColor(0.24f, 0.14f, 0.09f);
		CNear = FLinearColor(0.16f, 0.10f, 0.07f);
		CSide = FLinearColor(0.19f, 0.12f, 0.08f);
		HFar = FLinearColor(0.16f, 0.098f, 0.062f);
		HNear = FLinearColor(0.060f, 0.040f, 0.030f);
		LightGlow = FLinearColor(1.0f, 0.66f, 0.34f) * 14.0f;
		GlintCol = FLinearColor(1.0f, 0.80f, 0.55f);
		GlintPower = 0.52f;
		WaterBase = FLinearColor(0.012f, 0.008f, 0.006f);
		WaterRough = 0.26f;
		break;

	case 3: // 雨天：灰蓝压暗，水面更毛
		CFar = FLinearColor(0.16f, 0.19f, 0.24f);
		CMid = FLinearColor(0.12f, 0.14f, 0.18f);
		CNear = FLinearColor(0.09f, 0.11f, 0.14f);
		CSide = FLinearColor(0.10f, 0.12f, 0.16f);
		HFar = FLinearColor(0.075f, 0.088f, 0.110f);
		HNear = FLinearColor(0.045f, 0.055f, 0.070f);
		LightGlow = FLinearColor(1.0f, 0.82f, 0.60f) * 7.0f;
		GlintCol = FLinearColor(0.70f, 0.80f, 0.95f);
		GlintPower = 0.26f;
		WaterBase = FLinearColor(0.008f, 0.011f, 0.016f);
		WaterRough = 0.28f;
		break;

	default: // 白天
		GlintPower = 0.34f;
		WaterRough = 0.22f;
		break;
	}

	// 远景没有真实的受光条件（朝相机的那面基本全在背光里），所以主体亮度走自发光，
	// BaseColor 只留一点点让形体有微弱起伏——本质就是一张"贴"在世界里的背景图。
	auto Push = [](UMaterialInstanceDynamic* M, const FLinearColor& C, float R, float Metal, const FLinearColor& E)
	{
		if (!M)
		{
			return;
		}
		M->SetVectorParameterValue(TEXT("BaseColor"), C * 0.16f);
		M->SetScalarParameterValue(TEXT("Roughness"), R);
		M->SetScalarParameterValue(TEXT("Metallic"), Metal);
		M->SetVectorParameterValue(TEXT("Emissive"), E);
	};

	Push(MatCityFar, CFar, 1.0f, 0.0f, CFar);
	Push(MatCityMid, CMid, 1.0f, 0.0f, CMid);
	Push(MatCityNear, CNear, 1.0f, 0.0f, CNear);
	Push(MatCitySide, CSide, 1.0f, 0.0f, CSide);
	Push(MatHillFar, HFar, 1.0f, 0.0f, HFar);
	Push(MatHillNear, HNear, 1.0f, 0.0f, HNear);

	// 水面要真反射：Metallic=0 靠菲涅尔，粗糙度控制映出来的清晰度
	if (MatWater)
	{
		MatWater->SetVectorParameterValue(TEXT("BaseColor"), WaterBase);
		MatWater->SetScalarParameterValue(TEXT("Roughness"), WaterRough);
		MatWater->SetScalarParameterValue(TEXT("Metallic"), 0.0f);
		MatWater->SetVectorParameterValue(TEXT("Emissive"), FLinearColor::Black);
	}

	// 窗灯：白天压到几乎没有，夜里才亮
	if (MatCityLights)
	{
		const FLinearColor Glow = (EnvIndex == 0) ? (LightGlow * 0.03f) : LightGlow;
		MatCityLights->SetVectorParameterValue(TEXT("Emissive"), Glow);
	}

	// 波光的基础色跟着环境走，亮度由 Tick 里按组呼吸
	if (MatGlints.Num() > 0)
	{
		const FLinearColor Base = GlintCol * GlintPower;
		for (UMaterialInstanceDynamic* M : MatGlints)
		{
			if (M)
			{
				M->SetVectorParameterValue(TEXT("Emissive"), Base);
			}
		}
	}
}

void ABackdropScenery::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 演示 → 测试会瞬移几百公里，整体搬过去，否则整个远景层留在原地
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		const FVector C = Cam->GetCameraLocation();
		if (FVector::Dist2D(C, GetActorLocation()) > ScenerySnapRadius)
		{
			SetActorLocation(FVector(C.X, C.Y, 0.0f));
			UE_LOG(LogTemp, Log, TEXT("[Scenery] 远景层吸附到 %s"), *GetActorLocation().ToCompactString());
		}
	}

	if (!bBuilt)
	{
		return;
	}

	Time += FMath::Min(DeltaSeconds, 0.08f);

	// 六组波光各自呼吸：叠在一起就是水面在缓缓流动
	for (int32 i = 0; i < MatGlints.Num(); ++i)
	{
		UMaterialInstanceDynamic* M = MatGlints[i];
		if (!M)
		{
			continue;
		}

		const float Phase = Time * (0.42f + 0.115f * i) + i * 1.73f;
		const float S = 0.5f + 0.5f * FMath::Sin(Phase);
		const float A = 0.22f + 0.78f * S * S;

		FLinearColor Base(0.80f, 0.88f, 1.0f);
		if (CurEnv == 1)
		{
			Base = FLinearColor(0.72f, 0.84f, 1.0f);
		}
		else if (CurEnv == 2)
		{
			Base = FLinearColor(1.0f, 0.80f, 0.55f);
		}

		M->SetVectorParameterValue(TEXT("Emissive"), Base * (GlintPower * A * 1.25f));
	}
}
