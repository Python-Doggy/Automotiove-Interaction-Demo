#include "TestTrackActor.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextRenderActor.h"
#include "Engine/Font.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor White(0.92f, 0.94f, 0.97f, 1.0f);
}

ATestTrackActor::ATestTrackActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// 注意：网格一律在 BeginPlay 里 LoadObject。/Engine/BasicShapes/Cube 在本机是被改坏的
	// 重定向器（1.2KB，指向 Cube1），在 CDO 构造期用 ConstructorHelpers 会直接拿不到，所以改用 Cube1。

	// 三条赛道平行摆在远处（展厅在原点，Y=600m 之外，X 再整体推到 +400m 以外，保证展台视角看不到）
	// 路面宽度按需求做成原来的 2 倍；护栏尺寸不变，位置跟着路面向外挪同样倍数
	const float LaneShiftX = 500000.0f;

	Lanes[0].Origin = FVector(0.0f + LaneShiftX, 60000.0f, 0.0f);
	Lanes[0].Length = 50000.0f;
	Lanes[0].RoadHalf = 400.0f;
	Lanes[0].GuardHalf = 380.0f;

	Lanes[1].Origin = FVector(60000.0f + LaneShiftX, 60000.0f, 0.0f);
	Lanes[1].Length = 100000.0f;
	Lanes[1].RoadHalf = 400.0f;
	Lanes[1].GuardHalf = 380.0f;

	Lanes[2].Origin = FVector(120000.0f + LaneShiftX, 60000.0f, 0.0f);
	Lanes[2].Length = 100000.0f;
	Lanes[2].RoadHalf = 480.0f;
	Lanes[2].GuardHalf = 510.0f;
}

void ATestTrackActor::EnsureAssets()
{
	if (!PlaneMesh)
	{
		PlaneMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	}
	if (!CubeMesh)
	{
		CubeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube1.Cube1"));
	}
	if (!ConeMesh)
	{
		// Fab 的交通锥（橙/白两套材质）：比引擎自带圆锥更像真雪糕筒
		ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Fab/Cone_for_traffic_restriction/traffic_restriction_cone.traffic_restriction_cone"));
		bFabCone = (ConeMesh != nullptr);
		if (!ConeMesh)
		{
			ConeMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
			bFabCone = false;
		}
	}
	if (!SignFont)
	{
		SignFont = LoadObject<UFont>(nullptr, TEXT("/Engine/EngineFonts/RobotoDistanceField.RobotoDistanceField"));
	}
	if (!RoadMat)
	{
		RoadMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/材质/Road/NewMaterial.NewMaterial"));
	}
	if (!IronMat)
	{
		IronMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/材质/铁/铁.铁"));
	}
	if (!WallMat)
	{
		WallMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/材质/墙/墙.墙"));
	}
	if (!WhiteMat || !ConeMat)
	{
		UMaterialInterface* Studio = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Showcase/M_Studio.M_Studio"));
		if (Studio)
		{
			if (!WhiteMat)
			{
				WhiteMat = UMaterialInstanceDynamic::Create(Studio, this);
				if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(WhiteMat))
				{
					MID->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.55f, 0.58f, 0.62f, 1.0f));
					MID->SetScalarParameterValue(TEXT("Roughness"), 0.55f);
					MID->SetScalarParameterValue(TEXT("Metallic"), 0.0f);
				}
			}
			if (!ConeMat)
			{
				ConeMat = UMaterialInstanceDynamic::Create(Studio, this);
				if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(ConeMat))
				{
					MID->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.95f, 0.32f, 0.03f, 1.0f));
					MID->SetScalarParameterValue(TEXT("Roughness"), 0.62f);
					MID->SetScalarParameterValue(TEXT("Metallic"), 0.0f);
				}
			}
		}
	}
}

void ATestTrackActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// 只在编辑器里（非游戏世界）用构造脚本搭，方便在视口摆资产；
	// 游戏运行时统一交给 BeginPlay 重建，避免 spawn 后被清理留下的空组件数组
	if (GetWorld() && GetWorld()->IsGameWorld())
	{
		return;
	}

	EnsureAssets();
	ClearBuilt();
	BuildAll();
}

void ATestTrackActor::BeginPlay()
{
	Super::BeginPlay();

	EnsureAssets();

	UE_LOG(LogTemp, Log, TEXT("[Track] 材质 Road=%s 铁=%s 墙=%s | 网格 Plane=%s Cube=%s Cone=%s"),
		RoadMat ? TEXT("ok") : TEXT("缺失"), IronMat ? TEXT("ok") : TEXT("缺失"), WallMat ? TEXT("ok") : TEXT("缺失"),
		PlaneMesh ? TEXT("ok") : TEXT("缺失"), CubeMesh ? TEXT("ok") : TEXT("缺失"), ConeMesh ? TEXT("ok") : TEXT("缺失"));

	// 无条件重建：打包版里构造脚本产出的组件会在 spawn 后被清掉，数组里只剩空指针
	ClearBuilt();
	BuildAll();

	UE_LOG(LogTemp, Log, TEXT("[Track] BeginPlay 结束 ISM=%d 文本=%d 车道根=%d 位置=%s 隐藏=%d"),
		AllMeshes.Num(), AllTexts.Num(), LaneRoots.Num(),
		*GetActorLocation().ToCompactString(), IsHidden() ? 1 : 0);
	for (int32 i = 0; i < AllMeshes.Num(); ++i)
	{
		UInstancedStaticMeshComponent* M0 = AllMeshes[i];
		if (!M0)
		{
			UE_LOG(LogTemp, Log, TEXT("[Track] ISM#%d = 空"), i);
			continue;
		}
		UE_LOG(LogTemp, Log, TEXT("[Track] ISM#%d 实例=%d 注册=%d 可见=%d 网格=%s 材质=%s bounds=%s"),
			i, M0->GetInstanceCount(), M0->IsRegistered() ? 1 : 0, M0->IsVisible() ? 1 : 0,
			M0->GetStaticMesh() ? *M0->GetStaticMesh()->GetName() : TEXT("无"),
			M0->GetMaterial(0) ? *M0->GetMaterial(0)->GetName() : TEXT("无"),
			*M0->Bounds.ToString());
	}
}

void ATestTrackActor::ClearBuilt()
{
	for (UTextRenderComponent* T : AllTexts)
	{
		if (T)
		{
			T->DestroyComponent();
		}
	}
	for (UInstancedStaticMeshComponent* M : AllMeshes)
	{
		if (M)
		{
			M->DestroyComponent();
		}
	}
	for (USceneComponent* L : LaneRoots)
	{
		if (L)
		{
			L->DestroyComponent();
		}
	}
	AllTexts.Reset();
	AllMeshes.Reset();
	LaneRoots.Reset();
	for (int32 i = 0; i < 3; ++i)
	{
		Lanes[i].Cones.Reset();
	}
}

void ATestTrackActor::BuildAll()
{
	for (int32 i = 0; i < 3; ++i)
	{
		BuildLane(Lanes[i], static_cast<ETestKind>(i));
	}

	// 实例是在 RegisterComponent 之后才加进去的，包围盒不会自动重算；
	// 不刷的话打包版里 BoxExtent 会是 0，整条赛道被视锥剔除掉（编辑器里被别的机制顺手刷了，所以看不到问题）
	for (UInstancedStaticMeshComponent* M : AllMeshes)
	{
		if (M)
		{
			M->UpdateBounds();
			M->MarkRenderStateDirty();
		}
	}
}

UInstancedStaticMeshComponent* ATestTrackActor::MakeISM(USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Mat, bool bCastShadow, bool bCollide)
{
	if (!Mesh)
	{
		return nullptr;
	}

	UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
	// 构建期生成，不写进关卡；关卡里只保存 Track Actor 本体，几何每次重建
	C->SetFlags(RF_Transient);
	C->SetMobility(EComponentMobility::Movable);
	C->SetStaticMesh(Mesh);
	if (bCollide)
	{
		// 路面 / 护栏 / 地坪都要有碰撞箱，车才踩得住、后面也好接物理
		C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		C->SetCollisionObjectType(ECC_WorldStatic);
	}
	else
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	C->SetGenerateOverlapEvents(false);
	C->SetCastShadow(bCastShadow);
	C->bCastDynamicShadow = bCastShadow;
	if (Mat)
	{
		C->SetMaterial(0, Mat);
	}
	AddInstanceComponent(C);
	C->RegisterComponent();
	C->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform);
	AllMeshes.Add(C);
	return C;
}

void ATestTrackActor::AddBox(UInstancedStaticMeshComponent* ISM, const FVector& Loc, const FVector& SizeMeters, const FRotator& Rot)
{
	if (!ISM)
	{
		return;
	}
	// Cube 静态网格是 1m×1m×1m，所以 scale 直接就是米
	ISM->AddInstance(FTransform(Rot, Loc, SizeMeters), false);
}

void ATestTrackActor::AddMarker(USceneComponent* Parent, UInstancedStaticMeshComponent* Posts, const FVector& Loc, const FString& Label, float TextSize)
{
	AddBox(Posts, Loc + FVector(0.0f, 0.0f, 110.0f), FVector(0.16f, 0.16f, 220.0f));

	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
	T->SetMobility(EComponentMobility::Movable);
	if (SignFont)
	{
		T->Font = SignFont;
	}
	T->SetText(FText::FromString(Label));
	T->SetWorldSize(TextSize);
	T->SetTextRenderColor(FColor(235, 242, 255, 255));
	T->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
	T->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
	AddInstanceComponent(T);
	T->RegisterComponent();
	T->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform);
	T->SetRelativeLocation(Loc + FVector(0.0f, 0.0f, 250.0f));
	T->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	AllTexts.Add(T);
}

void ATestTrackActor::AddGantry(USceneComponent* Parent, UInstancedStaticMeshComponent* Iron, UInstancedStaticMeshComponent* Boards,
	float Y, float HalfRoad, const FString& Label)
{
	const float PostX = HalfRoad + 120.0f;
	AddBox(Iron, FVector(-PostX, Y, 320.0f), FVector(0.22f, 0.22f, 640.0f));
	AddBox(Iron, FVector(PostX, Y, 320.0f), FVector(0.22f, 0.22f, 640.0f));
	AddBox(Iron, FVector(0.0f, Y, 630.0f), FVector((PostX * 2.0f) / 100.0f, 0.22f, 0.22f));
	AddBox(Iron, FVector(0.0f, Y, 520.0f), FVector((PostX * 2.0f) / 100.0f, 0.10f, 0.10f));

	// 牌面（朝向驶来方向 -Y）
	AddBox(Boards, FVector(0.0f, Y - 8.0f, 540.0f), FVector((PostX * 1.7f) / 100.0f, 0.08f, 1.05f));

	UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
	T->SetMobility(EComponentMobility::Movable);
	if (SignFont)
	{
		T->Font = SignFont;
	}
	T->SetText(FText::FromString(Label));
	T->SetWorldSize(78.0f);
	T->SetTextRenderColor(FColor(10, 16, 24, 255));
	T->SetHorizontalAlignment(EHorizTextAligment::EHTA_Center);
	T->SetVerticalAlignment(EVerticalTextAligment::EVRTA_TextCenter);
	AddInstanceComponent(T);
	T->RegisterComponent();
	T->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform);
	T->SetRelativeLocation(FVector(0.0f, Y - 22.0f, 540.0f));
	T->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	AllTexts.Add(T);
}

void ATestTrackActor::BuildLane(FLane& Lane, ETestKind Kind)
{
	USceneComponent* LaneRoot = NewObject<USceneComponent>(this);
	LaneRoot->SetMobility(EComponentMobility::Movable);
	AddInstanceComponent(LaneRoot);
	LaneRoot->RegisterComponent();
	LaneRoot->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
	LaneRoot->SetRelativeLocation(Lane.Origin);
	LaneRoots.Add(LaneRoot);

	UInstancedStaticMeshComponent* Road = MakeISM(LaneRoot, PlaneMesh, RoadMat, true, true);
	UInstancedStaticMeshComponent* Guard = MakeISM(LaneRoot, CubeMesh, IronMat, true, true);
	UInstancedStaticMeshComponent* Ground = MakeISM(LaneRoot, PlaneMesh, WallMat, false, true);
	UInstancedStaticMeshComponent* Props = MakeISM(LaneRoot, CubeMesh, IronMat);
	UInstancedStaticMeshComponent* Boards = MakeISM(LaneRoot, CubeMesh, WhiteMat);

	if (Ground)
	{
		// 8m 一块铺大地，避免整块拉伸（200m 宽 × 赛道长度）
		const float GroundTile = 800.0f;
		const int32 Cols = FMath::CeilToInt(20000.0f / GroundTile);
		const int32 Rows = FMath::CeilToInt((Lane.Length + 4000.0f) / GroundTile);
		for (int32 C = 0; C < Cols; ++C)
		{
			for (int32 R = 0; R < Rows; ++R)
			{
				const float X = -10000.0f + GroundTile * (C + 0.5f);
				const float Y = -2000.0f + GroundTile * (R + 0.5f);
				Ground->AddInstance(FTransform(FRotator::ZeroRotator, FVector(X, Y, -1.0f), FVector(8.0f, 8.0f, 1.0f)), false);
			}
		}
	}

	if (Road)
	{
		const float WidthM = Lane.RoadHalf * 2.0f / 100.0f;
		for (float Y = 0.0f; Y < Lane.Length; Y += 400.0f)
		{
			Road->AddInstance(FTransform(FRotator::ZeroRotator, FVector(0.0f, Y + 200.0f, 0.0f), FVector(WidthM, 4.0f, 1.0f)), false);
		}
	}

	if (Guard)
	{
		for (float Y = 0.0f; Y < Lane.Length; Y += 400.0f)
		{
			AddBox(Guard, FVector(-Lane.GuardHalf, Y + 200.0f, 50.0f), FVector(0.30f, 4.0f, 1.0f));
			AddBox(Guard, FVector(Lane.GuardHalf, Y + 200.0f, 50.0f), FVector(0.30f, 4.0f, 1.0f));
		}
	}

	// 起跑白线 + 两侧边线
	if (Boards)
	{
		AddBox(Boards, FVector(0.0f, 600.0f, 2.0f), FVector(Lane.RoadHalf * 2.0f / 100.0f, 0.5f, 0.02f));
		AddBox(Boards, FVector(-Lane.RoadHalf + 12.0f, Lane.Length * 0.5f, 1.0f), FVector(0.10f, Lane.Length / 100.0f - 1.0f, 0.012f));
		AddBox(Boards, FVector(Lane.RoadHalf - 12.0f, Lane.Length * 0.5f, 1.0f), FVector(0.10f, Lane.Length / 100.0f - 1.0f, 0.012f));
	}

	// 起点 / 终点门架
	const TCHAR* StartLabel = TEXT("START");
	const TCHAR* FinishLabel = (Kind == ETestKind::ZeroTo100) ? TEXT("FINISH  500 M") : TEXT("FINISH  1000 M");
	AddGantry(LaneRoot, Props, Boards, 700.0f, Lane.RoadHalf, StartLabel);
	AddGantry(LaneRoot, Props, Boards, Lane.Length - 700.0f, Lane.RoadHalf, FinishLabel);

	// 每 100m 一个里程牌（只做右侧）
	for (float M = 100.0f; M <= Lane.Length / 100.0f - 50.0f; M += 100.0f)
	{
		const float Y = M * 100.0f;
		AddMarker(LaneRoot, Props, FVector(Lane.GuardHalf + 130.0f, Y, 0.0f), FString::Printf(TEXT("%dm"), FMath::RoundToInt(M)), 42.0f);
	}

	// 麋鹿测试：按 ISO 3888-2 摆五段式场地（A 区 / 过渡 / B 区 / 过渡 / C 区）
	if (Kind == ETestKind::Moose)
	{
		MooseRoot = LaneRoot;
		// Fab 的锥桶自带橙/白两套材质，传 nullptr 才不会被统一材质盖掉
		MooseCones = MakeISM(LaneRoot, ConeMesh, bFabCone ? nullptr : ConeMat);
		BuildMooseCones(Lane);
	}
}

void ATestTrackActor::SetVehicleSize(float WidthCm, float LengthCm)
{
	// 传进来的是模型 scale=1 时的尺寸；测试里车缩到 0.75，场地按测试态尺寸算
	const float W = WidthCm * TestCarScale;
	const float L = LengthCm * TestCarScale;

	// 尺寸异常（包围盒还没算出来）就保持默认的 0.75 倍帕拉梅拉，别把场地铺成一条线
	VehicleWidth = (W > 100.0f && W < 400.0f) ? W : 193.7f * TestCarScale;
	VehicleLength = (L > 200.0f && L < 800.0f) ? L : 504.9f * TestCarScale;

	// ISO 门宽按真车 1:1 尺寸算（帕拉梅拉 1937 mm），场地才不会比真车标准窄一圈；
	// 判定箱仍然用屏幕里的实测车身，两者各管一件事
	CourseCarWidth = (WidthCm > 150.0f && WidthCm < 400.0f) ? WidthCm : 193.7f;

	UE_LOG(LogTemp, Log, TEXT("[Moose] 车辆尺寸 原始=%.1fx%.1f cm 测试态=%.1fx%.1f cm 门宽基准=%.1f cm"),
		WidthCm, LengthCm, VehicleWidth, VehicleLength, CourseCarWidth);

	if (MooseCones)
	{
		BuildMooseCones(Lanes[static_cast<int32>(ETestKind::Moose)]);
	}
}

void ATestTrackActor::BuildMooseCones(FLane& Lane)
{
	if (!MooseCones)
	{
		return;
	}

	MooseCones->ClearInstances();
	Lane.Cones.Reset();

	// ---- ISO 3888-2 尺寸（cm）----
	// 五段长度是标准绝对值；三处门宽按真车（1:1）车宽套公式，
	// 锥距按屏幕里这台车的 1.2 个车身长，否则 6 m 一根会稀得像虚线
	const float B = CourseCarWidth;
	const float L = VehicleLength;

	const float Sec1 = 1200.0f;   // 入口 A 区
	const float Sec2 = 1350.0f;   // 第一次变线引导
	const float Sec3 = 1100.0f;   // 避障区 B 区（难点）
	const float Sec4 = 1250.0f;   // 回线引导
	const float Sec5 = 1200.0f;   // 出口 C 区

	const float W1 = 1.10f * B + 25.0f;                        // 入口宽 = 1.1 车宽 + 0.25 m
	const float W3 = B + 100.0f;                               // 避障区宽 = 车宽 + 1 m
	const float W5 = FMath::Max(1.30f * B + 25.0f, 300.0f);    // 出口宽 = 1.3 车宽 + 0.25 m，且不小于 3 m
	const float LaneOffset = 100.0f;                           // B 区相对 A 区向左横移 1 m

	// 锥桶间距：尽量保持 1.2 个车身长度
	const float Spacing = FMath::Max(1.20f * L, 120.0f);

	const float Y0 = 20000.0f;          // 距起点 200 m 开始，留出加速距离
	const float Y1 = Y0 + Sec1;
	const float Y2 = Y1 + Sec2;
	const float Y3 = Y2 + Sec3;
	const float Y4 = Y3 + Sec4;
	const float Y5 = Y4 + Sec5;

	const float CenterA = 0.0f;              // A / C 区中心线
	const float CenterB = -LaneOffset;       // B 区中心线（左偏）

	TArray<FVector2D> Placed;
	auto AddCone = [&](float X, float Y)
	{
		// 相邻两段共用端点，重复位置只放一个锥
		for (const FVector2D& P : Placed)
		{
			if (FMath::Abs(P.X - X) < 1.0f && FMath::Abs(P.Y - Y) < 1.0f)
			{
				return;
			}
		}
		Placed.Add(FVector2D(X, Y));

		const FVector Local(X, Y, 1.0f);
		MooseCones->AddInstance(FTransform(FRotator::ZeroRotator, Local, FVector(1.0f, 1.0f, 1.0f)), false);
		Lane.Cones.Add(Lane.Origin + Local);
	};

	// 一条边：两个端点必放，中间按 1.2 车长均分
	auto AddEdge = [&](const FVector2D& P0, const FVector2D& P1)
	{
		const float Len = FVector2D::Distance(P0, P1);
		const int32 Steps = FMath::Max(1, FMath::RoundToInt(Len / Spacing));
		for (int32 i = 0; i <= Steps; ++i)
		{
			const FVector2D P = FMath::Lerp(P0, P1, static_cast<float>(i) / static_cast<float>(Steps));
			AddCone(P.X, P.Y);
		}
	};

	// 1 入口
	AddEdge(FVector2D(CenterA - W1 * 0.5f, Y0), FVector2D(CenterA - W1 * 0.5f, Y1));
	AddEdge(FVector2D(CenterA + W1 * 0.5f, Y0), FVector2D(CenterA + W1 * 0.5f, Y1));
	// 2 第一次变线：从左车道斜切到 B 区
	AddEdge(FVector2D(CenterA - W1 * 0.5f, Y1), FVector2D(CenterB - W3 * 0.5f, Y2));
	AddEdge(FVector2D(CenterA + W1 * 0.5f, Y1), FVector2D(CenterB + W3 * 0.5f, Y2));
	// 3 避障区
	AddEdge(FVector2D(CenterB - W3 * 0.5f, Y2), FVector2D(CenterB - W3 * 0.5f, Y3));
	AddEdge(FVector2D(CenterB + W3 * 0.5f, Y2), FVector2D(CenterB + W3 * 0.5f, Y3));
	// 4 回线：从 B 区斜切回 C 区
	AddEdge(FVector2D(CenterB - W3 * 0.5f, Y3), FVector2D(CenterA - W5 * 0.5f, Y4));
	AddEdge(FVector2D(CenterB + W3 * 0.5f, Y3), FVector2D(CenterA + W5 * 0.5f, Y4));
	// 5 出口
	AddEdge(FVector2D(CenterA - W5 * 0.5f, Y4), FVector2D(CenterA - W5 * 0.5f, Y5));
	AddEdge(FVector2D(CenterA + W5 * 0.5f, Y4), FVector2D(CenterA + W5 * 0.5f, Y5));

	// 6 经典麋鹿段：出口后再空 20 m，单列 8 个锥、4 个车身长一根（2 车身再翻倍），车在其间左右穿桩
	const float ClassicGap = 2000.0f;
	const float ClassicSpacing = FMath::Max(4.00f * L, 300.0f);
	const float Y6 = Y5 + ClassicGap;
	const int32 ClassicCount = 8;
	for (int32 i = 0; i < ClassicCount; ++i)
	{
		AddCone(0.0f, Y6 + ClassicSpacing * static_cast<float>(i));
	}
	const float Y7 = Y6 + ClassicSpacing * static_cast<float>(ClassicCount - 1);

	// 判定要用第一个/最后一个锥的位置，按行进方向排序
	Lane.Cones.Sort([](const FVector& P, const FVector& Q) { return P.Y < Q.Y; });


	UE_LOG(LogTemp, Log, TEXT("[Moose] ISO 3888-2 场地 车宽=%.1f 车长=%.1f 锥距=%.1f | 入口宽=%.1f 避障宽=%.1f 出口宽=%.1f 横移=%.1f 五段总长=%.1f"),
		B, L, Spacing, W1, W3, W5, LaneOffset, (Sec1 + Sec2 + Sec3 + Sec4 + Sec5));
	UE_LOG(LogTemp, Log, TEXT("[Moose] 经典麋鹿段 起点=%.1f 终点=%.1f 间距=%.1f 锥数=%d | 全场地=%.1f cm 锥总数=%d"),
		Y6, Y7, ClassicSpacing, ClassicCount, (Y7 - Y0), Lane.Cones.Num());
}

FTransform ATestTrackActor::GetStartTransform(ETestKind Kind) const
{
	const FLane& L = Lanes[static_cast<int32>(Kind)];
	return FTransform(FRotator::ZeroRotator, L.Origin + FVector(0.0f, 320.0f, 0.0f));
}

float ATestTrackActor::GetRoadHalfWidth(ETestKind Kind) const
{
	return Lanes[static_cast<int32>(Kind)].RoadHalf;
}

float ATestTrackActor::GetGuardHalfWidth(ETestKind Kind) const
{
	return Lanes[static_cast<int32>(Kind)].GuardHalf;
}

float ATestTrackActor::GetTrackLength(ETestKind Kind) const
{
	return Lanes[static_cast<int32>(Kind)].Length;
}

const TArray<FVector>& ATestTrackActor::GetConeLocations(ETestKind Kind) const
{
	return Lanes[static_cast<int32>(Kind)].Cones;
}
