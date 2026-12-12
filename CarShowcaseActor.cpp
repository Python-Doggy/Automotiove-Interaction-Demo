#include "CarShowcaseActor.h"

#include "Components/PoseableMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Scene.h"
#include "Engine/World.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

namespace
{
	const TCHAR* GlassPath = TEXT("/Game/Showcase/M_CarGlass.M_CarGlass");
	const TCHAR* PaintPath = TEXT("/Game/Showcase/M_CarPaint.M_CarPaint");

	const FLinearColor Off(0.0f, 0.0f, 0.0f, 1.0f);
	const FLinearColor HeadColor(1.25f, 1.2f, 1.05f, 1.0f);
	const FLinearColor TailColor(0.85f, 0.012f, 0.012f, 1.0f);
	const FLinearColor AmberColor(1.5f, 0.48f, 0.03f, 1.0f);
}

ACarShowcaseActor::ACarShowcaseActor()
{
	PrimaryActorTick.bCanEverTick = true;

	CarMesh = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("CarMesh"));
	RootComponent = CarMesh;
	CarMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CarMesh->SetGenerateOverlapEvents(false);
	CarMesh->SetCastShadow(true);
	CarMesh->bCastDynamicShadow = true;

	HeadlightL = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadlightL"));
	HeadlightL->SetupAttachment(CarMesh);
	HeadlightL->SetIntensity(0.0f);

	HeadlightR = CreateDefaultSubobject<USpotLightComponent>(TEXT("HeadlightR"));
	HeadlightR->SetupAttachment(CarMesh);
	HeadlightR->SetIntensity(0.0f);

	TaillightL = CreateDefaultSubobject<UPointLightComponent>(TEXT("TaillightL"));
	TaillightL->SetupAttachment(CarMesh);
	TaillightL->SetIntensity(0.0f);

	TaillightR = CreateDefaultSubobject<UPointLightComponent>(TEXT("TaillightR"));
	TaillightR->SetupAttachment(CarMesh);
	TaillightR->SetIntensity(0.0f);

	TurnFL = CreateDefaultSubobject<UPointLightComponent>(TEXT("TurnFL"));
	TurnFL->SetupAttachment(CarMesh);
	TurnFL->SetIntensity(0.0f);

	TurnFR = CreateDefaultSubobject<UPointLightComponent>(TEXT("TurnFR"));
	TurnFR->SetupAttachment(CarMesh);
	TurnFR->SetIntensity(0.0f);

	TurnRL = CreateDefaultSubobject<UPointLightComponent>(TEXT("TurnRL"));
	TurnRL->SetupAttachment(CarMesh);
	TurnRL->SetIntensity(0.0f);

	TurnRR = CreateDefaultSubobject<UPointLightComponent>(TEXT("TurnRR"));
	TurnRR->SetupAttachment(CarMesh);
	TurnRR->SetIntensity(0.0f);

	BrakeFill = CreateDefaultSubobject<UPointLightComponent>(TEXT("BrakeFill"));
	BrakeFill->SetupAttachment(CarMesh);
	BrakeFill->SetIntensity(0.0f);

	// 灯腔内部的灯泡：从里面把灯罩点亮
	HeadGlowL = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeadGlowL"));
	HeadGlowL->SetupAttachment(CarMesh);
	HeadGlowL->SetIntensity(0.0f);

	HeadGlowR = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeadGlowR"));
	HeadGlowR->SetupAttachment(CarMesh);
	HeadGlowR->SetIntensity(0.0f);

	// 车头前方地面两团光：模拟大灯照亮展台
	HeadPoolL = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeadPoolL"));
	HeadPoolL->SetupAttachment(CarMesh);
	HeadPoolL->SetIntensity(0.0f);

	HeadPoolR = CreateDefaultSubobject<UPointLightComponent>(TEXT("HeadPoolR"));
	HeadPoolR->SetupAttachment(CarMesh);
	HeadPoolR->SetIntensity(0.0f);

	// 灯的默认 Mobility 是 Static，运行时改强度/开关不会发光，必须在构造时就改成 Movable
	{
		USceneComponent* AllLights[] = { HeadlightL, HeadlightR, TaillightL, TaillightR,
			TurnFL, TurnFR, TurnRL, TurnRR, BrakeFill, HeadGlowL, HeadGlowR, HeadPoolL, HeadPoolR };
		for (USceneComponent* C : AllLights)
		{
			if (C)
			{
				C->SetMobility(EComponentMobility::Movable);
			}
		}
	}
}

void ACarShowcaseActor::BeginPlay()
{
	Super::BeginPlay();

	// 工程里的整车网格：先按固定路径直取（打包后 Content 目录不在磁盘上，扫盘会失败），
	// 直取不到再退回扫 Content 目录找 Panamera2.uasset
	if (!CarMesh->GetSkinnedAsset())
	{
		USkeletalMesh* Loaded = LoadObject<USkeletalMesh>(nullptr,
			TEXT("/Game/帕拉梅拉2_UE_SkeletalMesh/Panamera2.Panamera2"));
		if (Loaded)
		{
			CarMesh->SetSkinnedAssetAndUpdate(Loaded, false);
			UE_LOG(LogTemp, Log, TEXT("[Showcase] 载入网格（直取）/Game/帕拉梅拉2_UE_SkeletalMesh/Panamera2"));
		}
	}

	if (!CarMesh->GetSkinnedAsset())
	{
		TArray<FString> Found;
		const FString ContentDir = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir());
		IFileManager::Get().FindFilesRecursive(Found, *ContentDir, TEXT("Panamera2.uasset"), true, false);
		if (Found.Num() > 0)
		{
			FString Pkg = Found[0];
			FPaths::MakePathRelativeTo(Pkg, *ContentDir);
			Pkg = FPaths::ChangeExtension(Pkg, TEXT(""));
			Pkg.RemoveFromEnd(TEXT("."));
			const FString ObjPath = FString::Printf(TEXT("/Game/%s.%s"), *Pkg, *FPaths::GetBaseFilename(Pkg));
			if (USkeletalMesh* Loaded = LoadObject<USkeletalMesh>(nullptr, *ObjPath))
			{
				CarMesh->SetSkinnedAssetAndUpdate(Loaded, false);
			}
			UE_LOG(LogTemp, Log, TEXT("[Showcase] 载入网格 %s"), *ObjPath);
		}
	}

	if (!CarMesh || !CarMesh->GetSkinnedAsset())
	{
		UE_LOG(LogTemp, Error, TEXT("[Showcase] 车辆网格没加载上"));
		return;
	}

	CarMesh->SetSkinnedAssetAndUpdate(CarMesh->GetSkinnedAsset(), true);
	CarMesh->AllocateTransformData();
	CarMesh->RefreshBoneTransforms();

	SetupBones();
	SetupMaterials();
	LayoutLights();

	ApplyBones(0.0f);
	UpdateLights();
}

void ACarShowcaseActor::SetupBones()
{
	const FBoxSphereBounds B = CarMesh->Bounds;
	BoundsCenter = B.Origin - GetActorLocation();
	BoundsExtent = B.BoxExtent;

	// 车轴：用左右前门骨骼连线的中点与后门连线判定车头方向，避免依赖模型自身朝向
	USkeletalMesh* SkinnedMesh = Cast<USkeletalMesh>(CarMesh->GetSkinnedAsset());
	const FReferenceSkeleton* RefSkel = SkinnedMesh ? &SkinnedMesh->GetRefSkeleton() : nullptr;
	auto HasBone = [RefSkel](FName Name)
	{
		return RefSkel && RefSkel->FindBoneIndex(Name) != INDEX_NONE;
	};

	const FName FtL(TEXT("Door_Ft_L"));
	const FName FtR(TEXT("Door_Ft_R"));
	const FName BkL(TEXT("Door_Bk_L"));
	const FName BkR(TEXT("Door_Bk_R"));

	if (HasBone(FtL) && HasBone(BkL))
	{
		const FVector Front = CarMesh->GetBoneTransformByName(FtL, EBoneSpaces::ComponentSpace).GetLocation();
		const FVector Back = CarMesh->GetBoneTransformByName(BkL, EBoneSpaces::ComponentSpace).GetLocation();
		CarForward = (Front - Back).GetSafeNormal();
		CarUp = FVector::UpVector;
		CarRight = FVector::CrossProduct(CarUp, CarForward).GetSafeNormal();
	}

	// 四门
	auto AddDoor = [this, HasBone](FName Bone, float Sign, float Angle)
	{
		if (!HasBone(Bone))
		{
			return;
		}
		FDoorState D;
		D.Bone = Bone;
		D.Sign = Sign;
		D.MaxAngle = Angle;
		D.Base = CarMesh->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace);
		Doors.Add(D);
	};

	AddDoor(FtL, 1.0f, 42.0f);
	AddDoor(FtR, -1.0f, 42.0f);
	AddDoor(BkL, 1.0f, 34.0f);
	AddDoor(BkR, -1.0f, 34.0f);

	// 尾门
	bHasHatch = HasBone(HatchBone);
	if (bHasHatch)
	{
		HatchBase = CarMesh->GetBoneTransformByName(HatchBone, EBoneSpaces::ComponentSpace);
	}

	// 尾翼（挂在尾门下面，所以尾门一动它必须跟着动）
	bHasSpoiler = HasBone(SpoilerBone);
	if (bHasSpoiler)
	{
		SpoilerBase = CarMesh->GetBoneTransformByName(SpoilerBone, EBoneSpaces::ComponentSpace);
	}

	// 四个车轮：驾驶时用来做转向 + 滚动
	auto AddWheel = [this, HasBone](const TCHAR* BoneName, bool bFront)
	{
		const FName Bone(BoneName);
		if (!HasBone(Bone))
		{
			return;
		}
		FWheelState W;
		W.Bone = Bone;
		W.bFront = bFront;
		W.Base = CarMesh->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace);
		Wheels.Add(W);
	};
	AddWheel(TEXT("Wheel_Ft_L"), true);
	AddWheel(TEXT("Wheel_Ft_R"), true);
	AddWheel(TEXT("Wheel_Bk_L"), false);
	AddWheel(TEXT("Wheel_Bk_R"), false);

	UE_LOG(LogTemp, Log, TEXT("[Showcase] 车门 %d 个 / 尾门 %d / 尾翼 %d / 车轮 %d | 前 %s 右 %s"),
		Doors.Num(), bHasHatch ? 1 : 0, bHasSpoiler ? 1 : 0, Wheels.Num(),
		*CarForward.ToString(), *CarRight.ToString());
}

void ACarShowcaseActor::SetupMaterials()
{
	UMaterialInterface* GlassParent = LoadObject<UMaterialInterface>(nullptr, GlassPath);
	UMaterialInterface* PaintParent = LoadObject<UMaterialInterface>(nullptr, PaintPath);

	const int32 NumMats = CarMesh->GetNumMaterials();
	for (int32 i = 0; i < NumMats; ++i)
	{
		UMaterialInterface* Src = CarMesh->GetMaterial(i);
		const FString Name = Src ? Src->GetName() : FString();

		// 大灯的 light 材质换成能接受 Emissive 参数的自己材质（原材质没有这个参数，改不动）
		UMaterialInterface* HeadParent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Showcase/M_Studio.M_Studio"));

		UMaterialInterface* Parent = Src;
		bool bIsGlass = false;
		bool bIsPaint = false;
		bool bIsHead = false;
		bool bIsRedGlass = false;
		if (Name.Equals(TEXT("light"), ESearchCase::IgnoreCase) || Name.Contains(TEXT("大灯")))
		{
			bIsHead = HeadParent != nullptr;
			if (bIsHead)
			{
				Parent = HeadParent;
			}
		}

		// 尾灯灯罩：先于普通 glass 判断（名字里同样含 glass）
		if (Name.Contains(TEXT("Red_Glass"), ESearchCase::IgnoreCase))
		{
			bIsRedGlass = true;
			Parent = GlassParent ? GlassParent : Src;
		}
		else if (Name.Contains(TEXT("glass"), ESearchCase::IgnoreCase))
		{
			bIsGlass = true;
			Parent = GlassParent ? GlassParent : Src;
		}
		else if (Name.Contains(TEXT("车漆")))
		{
			bIsPaint = true;
			Parent = PaintParent ? PaintParent : Src;
		}

		UE_LOG(LogTemp, Log, TEXT("[Showcase] 槽 %d = %s"), i, *Name);
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Parent, this);
		if (!MID)
		{
			continue;
		}

		CarMesh->SetMaterial(i, MID);

		if (bIsRedGlass)
		{
			// 尾灯罩：透明度 0.05（用户指定）
			MID->SetScalarParameterValue(TEXT("Opacity"), 0.05f);
			MID->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.35f, 0.02f, 0.015f, 1.0f));
			MID->SetScalarParameterValue(TEXT("Roughness"), 0.04f);
			continue;
		}
		if (bIsGlass)
		{
			MID->SetScalarParameterValue(TEXT("Opacity"), Name.Contains(TEXT("Basic"), ESearchCase::IgnoreCase) ? 0.35f : 0.9f);
			continue;
		}
		if (bIsHead)
		{
			MID->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.02f, 0.02f, 0.025f, 1.0f));
			MID->SetScalarParameterValue(TEXT("Roughness"), 0.15f);
			MID->SetScalarParameterValue(TEXT("Metallic"), 0.0f);
			MID->SetVectorParameterValue(TEXT("Emissive"), FLinearColor::Black);
			HeadMats.Add(MID);
			continue;
		}

		if (bIsPaint)
		{
			// 车漆：金属度 0.85 / 粗糙度 0.15（用户指定）
			MID->SetScalarParameterValue(TEXT("Metallic"), 0.85f);
			MID->SetScalarParameterValue(TEXT("Roughness"), 0.15f);
			MID->SetScalarParameterValue(TEXT("ClearCoat"), 1.0f);
			MID->SetScalarParameterValue(TEXT("ClearCoatRoughness"), 0.05f);
			// 记下材质自带的默认基础色，作为「白色」预设，保证初始外观不变
			FLinearColor DefaultBase;
			if (MID->GetVectorParameterValue(FMaterialParameterInfo(TEXT("BaseColor")), DefaultBase))
			{
				PaintWhite = FLinearColor(DefaultBase.R, DefaultBase.G, DefaultBase.B, 1.0f);
			}
			PaintMats.Add(MID);
			continue;
		}

		if (Name.Contains(TEXT("高位灯")))
		{
			HighMountMats.Add(MID);
		}
		else if (Name.Contains(TEXT("转向灯_左")))
		{
			TurnLMats.Add(MID);
		}
		else if (Name.Contains(TEXT("转向灯_右")))
		{
			TurnRMats.Add(MID);
		}
		else if (Name.Contains(TEXT("red_light"), ESearchCase::IgnoreCase))
		{
			TailMats.Add(MID);
		}
		else if (Name.Equals(TEXT("light"), ESearchCase::IgnoreCase) || Name.Contains(TEXT("大灯")))
		{
			HeadMats.Add(MID);
		}
	}

	SetEmissive(HeadMats, Off);
	SetEmissive(TailMats, Off);
	SetEmissive(TurnLMats, Off);
	SetEmissive(TurnRMats, Off);
	SetEmissive(HighMountMats, Off);

	// 应用当前车漆（默认白，保持原外观）
	SetPaintColor(PaintColor);

	UE_LOG(LogTemp, Log, TEXT("[Showcase] 材质槽 %d | 大灯 %d 尾灯 %d 左转 %d 右转 %d 高位 %d | 车漆件 %d 白色基准 %s"),
		NumMats, HeadMats.Num(), TailMats.Num(), TurnLMats.Num(), TurnRMats.Num(), HighMountMats.Num(),
		PaintMats.Num(), *PaintWhite.ToString());
}

void ACarShowcaseActor::SetPaintColor(ECarPaint InColor)
{
	PaintColor = InColor;

	FLinearColor C;
	switch (InColor)
	{
	case ECarPaint::Silver:
		// 银：白漆压到 4 成左右，略偏冷，保证和白色一眼能分开
		C = FLinearColor(PaintWhite.R * 0.42f, PaintWhite.G * 0.43f, PaintWhite.B * 0.45f, 1.0f);
		break;
	case ECarPaint::Blue:
		// 蓝：龙胆蓝 / Gentian Blue
		C = FLinearColor(0.018f, 0.070f, 0.240f, 1.0f);
		break;
	case ECarPaint::Black:
		// 黑：金属黑留一点点基色，纯 0 会丢形体
		C = FLinearColor(0.030f, 0.032f, 0.037f, 1.0f);
		break;
	case ECarPaint::Red:
		// 红：胭脂红 / Carmine Red
		C = FLinearColor(0.400f, 0.014f, 0.020f, 1.0f);
		break;
	default:
		C = PaintWhite;
		break;
	}

	for (const TObjectPtr<UMaterialInstanceDynamic>& M : PaintMats)
	{
		if (M)
		{
			M->SetVectorParameterValue(TEXT("BaseColor"), C);
		}
	}

	UE_LOG(LogTemp, Log, TEXT("[Showcase] 车漆 = %d  基础色 = (%0.3f, %0.3f, %0.3f)  件数 %d"),
		static_cast<int32>(InColor), C.R, C.G, C.B, PaintMats.Num());
}

void ACarShowcaseActor::LayoutLights()
{
	const float FrontY = BoundsCenter.Y + BoundsExtent.Y;
	const float BackY = BoundsCenter.Y - BoundsExtent.Y;
	const float HalfW = BoundsExtent.X;
	const float HeadZ = 72.0f;
	const float TailZ = 96.0f;

	auto Place = [this](USceneComponent* C, const FVector& Loc)
	{
		if (C)
		{
			C->SetRelativeLocation(Loc);
		}
	};

	// 关键：构造函数里建的灯默认是 Static，运行时不发光，必须改成 Movable
	{
		USceneComponent* AllLights[] = { HeadlightL, HeadlightR, TaillightL, TaillightR,
			TurnFL, TurnFR, TurnRL, TurnRR, BrakeFill, HeadGlowL, HeadGlowR, HeadPoolL, HeadPoolR };
		for (USceneComponent* C : AllLights)
		{
			if (C)
			{
				C->SetMobility(EComponentMobility::Movable);
			}
		}
	}

	// 大灯就装在灯罩口上（再往外 1cm，避免从内部照亮灯罩），光从灯罩射出去
	Place(HeadlightL, FVector(HalfW * 0.60f, FrontY + 35.0f, HeadZ + 2.0f));
	Place(HeadlightR, FVector(-HalfW * 0.60f, FrontY + 35.0f, HeadZ + 2.0f));

	if (HeadlightL)
	{
		HeadlightL->SetRelativeRotation(FRotator(-18.0f, 90.0f, 0.0f));
		HeadlightL->SetIntensityUnits(ELightUnits::Candelas);
		HeadlightL->SetIntensity(0.0f);
		HeadlightL->SetAttenuationRadius(1500.0f);
		HeadlightL->SetInnerConeAngle(12.0f);
		HeadlightL->SetOuterConeAngle(40.0f);
		HeadlightL->SetLightColor(FLinearColor(1.0f, 0.93f, 0.80f));
		HeadlightL->SetCastShadows(false);
		HeadlightL->SetVolumetricScatteringIntensity(0.0f);
	}
	if (HeadlightR)
	{
		HeadlightR->SetRelativeRotation(FRotator(-18.0f, 90.0f, 0.0f));
		HeadlightR->SetIntensityUnits(ELightUnits::Candelas);
		HeadlightR->SetIntensity(0.0f);
		HeadlightR->SetAttenuationRadius(1500.0f);
		HeadlightR->SetInnerConeAngle(12.0f);
		HeadlightR->SetOuterConeAngle(40.0f);
		HeadlightR->SetLightColor(FLinearColor(1.0f, 0.93f, 0.80f));
		HeadlightR->SetCastShadows(false);
		HeadlightR->SetVolumetricScatteringIntensity(0.0f);
	}

	// 灯腔内的灯泡放在实测灯面（Y 186~199、Z 68~78、X ±55~83）里侧
	Place(HeadGlowL, FVector(69.0f, 193.0f, 73.0f));
	Place(HeadGlowR, FVector(-69.0f, 193.0f, 73.0f));

	// 车头前方地面两团光
	Place(HeadPoolL, FVector(58.0f, FrontY + 38.0f, 16.0f));
	Place(HeadPoolR, FVector(-58.0f, FrontY + 38.0f, 16.0f));
	if (HeadPoolL)
	{
		HeadPoolL->SetAttenuationRadius(160.0f);
		HeadPoolL->SetLightColor(FLinearColor(1.0f, 0.94f, 0.82f));
		HeadPoolL->SetCastShadows(false);
	}
	if (HeadPoolR)
	{
		HeadPoolR->SetAttenuationRadius(160.0f);
		HeadPoolR->SetLightColor(FLinearColor(1.0f, 0.94f, 0.82f));
		HeadPoolR->SetCastShadows(false);
	}
	if (HeadGlowL)
	{
		HeadGlowL->SetAttenuationRadius(70.0f);
		HeadGlowL->SetLightColor(FLinearColor(1.0f, 0.96f, 0.86f));
		HeadGlowL->SetCastShadows(false);
	}
	if (HeadGlowR)
	{
		HeadGlowR->SetAttenuationRadius(70.0f);
		HeadGlowR->SetLightColor(FLinearColor(1.0f, 0.96f, 0.86f));
		HeadGlowR->SetCastShadows(false);
	}

	Place(TaillightL, FVector(HalfW * 0.55f, BackY + 16.0f, TailZ));
	Place(TaillightR, FVector(-HalfW * 0.55f, BackY + 16.0f, TailZ));
	if (TaillightL)
	{
		TaillightL->SetAttenuationRadius(55.0f);
		TaillightL->SetLightColor(FLinearColor(1.0f, 0.05f, 0.02f));
		TaillightL->SetSpecularScale(0.0f);
	}
	if (TaillightR)
	{
		TaillightR->SetAttenuationRadius(55.0f);
		TaillightR->SetLightColor(FLinearColor(1.0f, 0.05f, 0.02f));
		TaillightR->SetSpecularScale(0.0f);
	}

	// 转向灯补光：范围压得很小，只照亮灯腔本身，不能把整个大灯组点亮
	Place(TurnFL, FVector(HalfW * 0.80f, FrontY - 4.0f, HeadZ - 4.0f));
	Place(TurnFR, FVector(-HalfW * 0.80f, FrontY - 4.0f, HeadZ - 4.0f));
	Place(TurnRL, FVector(HalfW * 0.66f, BackY + 10.0f, TailZ + 2.0f));
	Place(TurnRR, FVector(-HalfW * 0.66f, BackY + 10.0f, TailZ + 2.0f));

	UPointLightComponent* Turns[4] = { TurnFL, TurnFR, TurnRL, TurnRR };
	for (UPointLightComponent* P : Turns)
	{
		if (P)
		{
			P->SetAttenuationRadius(55.0f);
			P->SetLightColor(FLinearColor(1.0f, 0.45f, 0.05f));
		}
	}

	// 高位刹车灯补光：放到车外更远、更高，并且关掉高光，避免把整片车漆染红
	Place(BrakeFill, FVector(0.0f, BackY - 520.0f, TailZ + 260.0f));
	if (BrakeFill)
	{
		BrakeFill->SetAttenuationRadius(1400.0f);
		BrakeFill->SetLightColor(FLinearColor(1.0f, 0.97f, 0.94f));
		BrakeFill->SetSpecularScale(0.0f);
	}
}

void ACarShowcaseActor::RotateBoneAround(FName Bone, const FTransform& Base, const FQuat& WorldRot, const FVector& PivotComp)
{
	if (!CarMesh)
	{
		return;
	}

	// 把世界旋转换算到组件空间（车体本身没有旋转时两者相同）
	const FQuat ActorQ = GetActorQuat();
	const FQuat LocalRot = ActorQ.Inverse() * WorldRot * ActorQ;

	FTransform Out;
	Out.SetLocation(PivotComp + LocalRot.RotateVector(Base.GetLocation() - PivotComp));
	Out.SetRotation((LocalRot * Base.GetRotation()).GetNormalized());
	Out.SetScale3D(Base.GetScale3D());

	CarMesh->SetBoneTransformByName(Bone, Out, EBoneSpaces::ComponentSpace);
}

void ACarShowcaseActor::ApplyBones(float DeltaSeconds)
{
	if (!CarMesh)
	{
		return;
	}

	// ---- 车门：绕骨骼头（门轴）向外摆 ----
	for (FDoorState& D : Doors)
	{
		D.Current = FMath::FInterpTo(D.Current, D.bOpen ? 1.0f : 0.0f, DeltaSeconds, 6.0f);
		if (D.Current <= KINDA_SMALL_NUMBER)
		{
			CarMesh->SetBoneTransformByName(D.Bone, D.Base, EBoneSpaces::ComponentSpace);
			continue;
		}
		const FQuat Rot(CarUp, FMath::DegreesToRadians(D.Sign * D.MaxAngle * FMath::InterpEaseInOut(0.0f, 1.0f, D.Current, 1.6f)));
		RotateBoneAround(D.Bone, D.Base, Rot, D.Base.GetLocation());
	}

	// ---- 尾门：绕骨骼头（车顶后沿）向上掀 ----
	if (bHasHatch)
	{
		HatchCurrent = FMath::FInterpTo(HatchCurrent, bHatchOpen ? 1.0f : 0.0f, DeltaSeconds, 4.5f);
	}
	const FQuat HatchRot(CarRight, FMath::DegreesToRadians(58.0f * FMath::InterpEaseInOut(0.0f, 1.0f, HatchCurrent, 1.5f)));
	if (bHasHatch)
	{
		RotateBoneAround(HatchBone, HatchBase, HatchRot, HatchBase.GetLocation());
	}

	// ---- 尾翼：先继承尾门姿态，再绕自己的骨骼头（翼片前缘）抬起 ----
	if (bHasSpoiler)
	{
		SpoilerCurrent = FMath::FInterpTo(SpoilerCurrent, bSpoilerUp ? 1.0f : 0.0f, DeltaSeconds, 3.2f);

		FTransform Base = SpoilerBase;
		FVector Pivot = SpoilerBase.GetLocation();

		if (bHasHatch && HatchCurrent > KINDA_SMALL_NUMBER)
		{
			const FVector HatchPivot = HatchBase.GetLocation();
			Base.SetLocation(HatchPivot + HatchRot.RotateVector(SpoilerBase.GetLocation() - HatchPivot));
			Base.SetRotation((HatchRot * SpoilerBase.GetRotation()).GetNormalized());
			Pivot = HatchPivot + HatchRot.RotateVector(Pivot - HatchPivot);
		}

		const FQuat SpoilerRot(CarRight, FMath::DegreesToRadians(15.0f * FMath::InterpEaseInOut(0.0f, 1.0f, SpoilerCurrent, 1.4f)));
		RotateBoneAround(SpoilerBone, Base, SpoilerRot, Pivot);
	}

	// ---- 车轮：前轮转向 + 四轮滚动 ----
	if (Wheels.Num() > 0)
	{
		const FQuat SteerRot(FVector::UpVector, FMath::DegreesToRadians(SteerAngle));
		const FQuat SpinRot(FVector(1.0f, 0.0f, 0.0f), WheelSpin);
		for (const FWheelState& W : Wheels)
		{
			FQuat Rot = SpinRot;
			if (W.bFront)
			{
				Rot = SteerRot * SpinRot;
			}
			FTransform Out = W.Base;
			Out.SetRotation((Rot * W.Base.GetRotation()).GetNormalized());
			CarMesh->SetBoneTransformByName(W.Bone, Out, EBoneSpaces::ComponentSpace);
		}
	}

	CarMesh->RefreshBoneTransforms();
}

void ACarShowcaseActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 转向灯闪烁（ABS 介入时用 0.1s 快闪）
	if (TurnMode != ETurnMode::Off)
	{
		const float Interval = bFastBlink ? 0.1f : 0.55f;
		BlinkTimer += DeltaSeconds;
		if (BlinkTimer >= Interval)
		{
			BlinkTimer = 0.0f;
			bBlinkOn = !bBlinkOn;
		}
	}
	else
	{
		BlinkTimer = 0.0f;
		bBlinkOn = false;
	}

	ApplyBones(DeltaSeconds);
	UpdateLights();
}

void ACarShowcaseActor::UpdateLights()
{
	// ---------------- 大灯 ----------------
	// 灯腔里的发光元件（light 材质）点亮，聚光灯只做地面溢光
	const FLinearColor HeadLampColor(1.0f, 0.94f, 0.82f, 1.0f);
	SetEmissive(HeadMats, bHeadlights ? HeadLampColor * 4.2f : Off);
	// 展厅里外置聚光灯会打到保险杠，保持关闭；上赛道后才真正打开照路
	const float SpotIntensity = (bDriveMode && bHeadlights) ? 20000.0f : 0.0f;
	if (HeadlightL)
	{
		HeadlightL->SetIntensity(SpotIntensity);
	}
	if (HeadlightR)
	{
		HeadlightR->SetIntensity(SpotIntensity);
	}
	if (HeadGlowL) { HeadGlowL->SetIntensity(bHeadlights ? 3600.0f : 0.0f); }
	if (HeadPoolL) { HeadPoolL->SetIntensity(bHeadlights ? (bDriveMode ? 420.0f : 620.0f) : 0.0f); }
	if (HeadPoolR) { HeadPoolR->SetIntensity(bHeadlights ? (bDriveMode ? 420.0f : 620.0f) : 0.0f); }
	if (HeadGlowR) { HeadGlowR->SetIntensity(bHeadlights ? 3600.0f : 0.0f); }

	// ---------------- 尾灯 / 刹车 ----------------
	// 尾灯只保留灯罩自发光，不再挂点光/面光，避免把车漆染红
	const float TailStrength = bBrake ? 3.0f : (bHeadlights ? 0.9f : 0.0f);
	SetEmissive(TailMats, TailStrength > 0.0f ? TailColor * TailStrength : Off);
	if (TaillightL) { TaillightL->SetIntensity(0.0f); }
	if (TaillightR) { TaillightR->SetIntensity(0.0f); }

	// ---------------- 高位刹车灯：只有刹车才亮，不随大灯 ----------------
	SetEmissive(HighMountMats, bBrake ? TailColor * 2.6f : Off);
	if (BrakeFill)
	{
		BrakeFill->SetIntensity(0.0f);
	}

	// ---------------- 转向灯 ----------------
	const bool bLeftOn = bBlinkOn && (TurnMode == ETurnMode::Left || TurnMode == ETurnMode::Hazard);
	const bool bRightOn = bBlinkOn && (TurnMode == ETurnMode::Right || TurnMode == ETurnMode::Hazard);

	SetEmissive(TurnLMats, bLeftOn ? AmberColor : Off);
	SetEmissive(TurnRMats, bRightOn ? AmberColor : Off);
	if (TurnFL) { TurnFL->SetIntensity(bLeftOn ? 110.0f : 0.0f); }
	if (TurnRL) { TurnRL->SetIntensity(bLeftOn ? 110.0f : 0.0f); }
	if (TurnFR) { TurnFR->SetIntensity(bRightOn ? 110.0f : 0.0f); }
	if (TurnRR) { TurnRR->SetIntensity(bRightOn ? 110.0f : 0.0f); }
}

void ACarShowcaseActor::SetEmissive(const TArray<TObjectPtr<UMaterialInstanceDynamic>>& Mats, const FLinearColor& Color)
{
	for (const TObjectPtr<UMaterialInstanceDynamic>& M : Mats)
	{
		if (M)
		{
			M->SetVectorParameterValue(TEXT("EmissiveColor"), Color);
			M->SetVectorParameterValue(TEXT("Emissive"), Color);
		}
	}
}

// ======================= 交互 =======================

void ACarShowcaseActor::ToggleDoor(int32 Index)
{
	if (!Doors.IsValidIndex(Index))
	{
		return;
	}
	Doors[Index].bOpen = !Doors[Index].bOpen;
}

void ACarShowcaseActor::SetDoorOpen(int32 Index, bool bOpen)
{
	if (Doors.IsValidIndex(Index))
	{
		Doors[Index].bOpen = bOpen;
	}
}

bool ACarShowcaseActor::IsDoorOpen(int32 Index) const
{
	return Doors.IsValidIndex(Index) ? Doors[Index].bOpen : false;
}

void ACarShowcaseActor::ToggleHatch()
{
	bHatchOpen = !bHatchOpen;
	if (bHatchOpen && !bSpoilerUp)
	{
		// 开尾门时尾翼跟着升起，避免翼片扎进尾门里
		bSpoilerUp = true;
	}
}

void ACarShowcaseActor::SetHatchOpen(bool bOn)
{
	bHatchOpen = bOn;
}

void ACarShowcaseActor::ToggleSpoiler()
{
	bSpoilerUp = !bSpoilerUp;
}

void ACarShowcaseActor::SetSpoilerUp(bool bOn)
{
	bSpoilerUp = bOn;
}

void ACarShowcaseActor::ToggleHeadlights()
{
	bHeadlights = !bHeadlights;
}

void ACarShowcaseActor::SetHeadlights(bool bOn)
{
	bHeadlights = bOn;
}

void ACarShowcaseActor::ToggleTurnLeft()
{
	ApplyTurnMode((TurnMode == ETurnMode::Left) ? ETurnMode::Off : ETurnMode::Left);
}

void ACarShowcaseActor::ToggleTurnRight()
{
	ApplyTurnMode((TurnMode == ETurnMode::Right) ? ETurnMode::Off : ETurnMode::Right);
}

void ACarShowcaseActor::ToggleHazard()
{
	ApplyTurnMode((TurnMode == ETurnMode::Hazard) ? ETurnMode::Off : ETurnMode::Hazard);
}

void ACarShowcaseActor::ApplyTurnMode(ETurnMode Mode)
{
	TurnMode = Mode;
	if (Mode != ETurnMode::Off)
	{
		// 一按就亮，不等半个周期
		bBlinkOn = true;
		BlinkTimer = 0.0f;
	}
}

void ACarShowcaseActor::SetTurnMode(ETurnMode Mode)
{
	ApplyTurnMode(Mode);
}

void ACarShowcaseActor::ToggleBrake()
{
	bBrake = !bBrake;
}

void ACarShowcaseActor::SetBrake(bool bOn)
{
	bBrake = bOn;
}

// ======================= 驾驶 =======================

void ACarShowcaseActor::SetDriveMode(bool bOn)
{
	bDriveMode = bOn;
	if (!bOn)
	{
		SpeedCmS = 0.0f;
		SteerAngle = 0.0f;
		WheelSpin = 0.0f;
	}
}

void ACarShowcaseActor::ResetDrivePose(const FTransform& Pose)
{
	SetActorTransform(Pose, false, nullptr, ETeleportType::TeleportPhysics);
	SpeedCmS = 0.0f;
	SteerAngle = 0.0f;
	WheelSpin = 0.0f;
	TripCm = 0.0f;
}

void ACarShowcaseActor::DriveStep(float DeltaSeconds, float Throttle, float Steer, float BrakeInput)
{
	if (!bDriveMode || !CarMesh)
	{
		return;
	}

	const float MaxSpeed = 8300.0f; // cm/s ≈ 299 km/h
	float V = SpeedCmS;

	if (Throttle > 0.01f)
	{
		// 标定过：0–100 km/h 约 5.2 s（原来是 980，2.9 s 就破百，太快）
		const float A = 555.0f * AccelScale * (1.0f - FMath::Square(FMath::Clamp(V / MaxSpeed, 0.0f, 1.0f)));
		V += A * Throttle * DeltaSeconds;
	}

	if (BrakeInput > 0.01f)
	{
		if (V > 5.0f)
		{
			V -= 700.0f * BrakeScale * BrakeInput * DeltaSeconds;
		}
		else
		{
			V -= 620.0f * BrakeScale * BrakeInput * DeltaSeconds;
		}
	}

	if (Throttle < 0.01f && BrakeInput < 0.01f)
	{
		V -= FMath::Sign(V) * 55.0f * DeltaSeconds;
	}

	V = FMath::Clamp(V, -1300.0f, MaxSpeed);
	if (FMath::Abs(V) < 3.0f && Throttle < 0.01f)
	{
		V = 0.0f;
	}

	SteerAngle = FMath::FInterpTo(SteerAngle, Steer * 30.0f, DeltaSeconds, 7.0f);

	const float SpeedAbs = FMath::Abs(V);
	const float Grip = FMath::Clamp(SpeedAbs / 1100.0f, 0.0f, 1.0f);
	const float YawRate = Steer * 36.0f * Grip * (1.0f - 0.35f * FMath::Clamp(SpeedAbs / MaxSpeed, 0.0f, 1.0f));
	if (SpeedAbs > 8.0f)
	{
		AddActorWorldRotation(FRotator(0.0f, YawRate * DeltaSeconds * FMath::Sign(V), 0.0f));
	}

	const FVector Forward = GetActorQuat().RotateVector(CarForward);
	AddActorWorldOffset(Forward * V * DeltaSeconds, false);

	TripCm += SpeedAbs * DeltaSeconds;
	WheelSpin -= (V * DeltaSeconds) / 36.0f;
	SpeedCmS = V;
}


































