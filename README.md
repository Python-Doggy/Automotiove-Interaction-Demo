[源码说明.md](https://github.com/user-attachments/files/36287099/default.md)
# Panamera Showcase — C++ 源码清单

UE 5.7 工程 `PanameraTest` 的全部 C++ 源码。整个 Demo 除了车辆骨骼网格、几个材质和关卡本身，**其余内容（展台、三条赛道、UI、灯光、雨、大气）全部由这些代码在运行时程序化生成**，关卡里几乎没有手动摆放的 Actor。

---

## 文件结构与职责

### 构建配置

| 文件 | 行数 | 说明 |
|---|---|---|
| `PanameraTest.uproject` | 13 | 工程描述，模块 `PanameraTest`（Runtime），引擎关联 5.7 |
| `PanameraTest.Target.cs` | 12 | 游戏 Target，`BuildSettingsVersion.V6` / `IncludeOrderVersion.Unreal5_7` |
| `PanameraTestEditor.Target.cs` | 12 | 编辑器 Target |
| `PanameraTest/PanameraTest.Build.cs` | 18 | 模块依赖：Core / CoreUObject / Engine / InputCore / Slate / SlateCore |
| `PanameraTest/PanameraTest.cpp` | 3 | 模块实现宏 `IMPLEMENT_PRIMARY_GAME_MODULE` |

### 核心玩法与表现

| 文件 | 行数 | 说明 |
|---|---|---|
| `CarShowcaseActor.h/.cpp` | 183 / 785 | **整车 Actor**。加载骨骼网格 → 自动识别车门/尾门/尾翼/车轮骨骼 → 逐槽位替换材质并生成 MID → 布局灯光（大灯聚光、尾灯、地面光斑）→ 骨骼动画（开门、尾翼升降、车轮转动）。同时负责**驾驶物理** `DriveStep()`（加速曲线、制动、转向、抓地衰减）、车漆换色 `SetPaintColor()`、ABS 灯语所需的灯光开关接口。 |
| `TestTrackActor.h/.cpp` | 98 / 486 | **三条赛道程序化搭建**。在 `OnConstruction` 里生成零百（500 m）/ 制动（1000 m）/ 麋鹿（1000 m）三条平行 lane：路面、护栏、门架、标牌、锥桶，全部用 `/Engine/BasicShapes` 拼出并按材质上色。麋鹿场地按 ISO 3888-2 五段式铺在 Fab 锥桶上（见下文），出口后再接 8 锥经典段。整体沿 +X 平移 500000 cm 与展台分开。 |
| `ShowcasePawn.h/.cpp` | 53 / 194 | **相机 Pawn**。展台机位（整车/侧面/尾部/尾翼/低角/俯视）、追车机位（零滞后刚性跟随）、结算运镜（正后上方 → 左后低机位，5 s smoothstep，FOV 46→40）。`DebugLookAt()` 是验收用的直接吸附机位。 |
| `ShowcasePlayerController.h/.cpp` | 137 / 1375 | **总控**。输入映射（W/S/A/D、L、N、O、R、1-6）、测试流程与计时、ABS 状态机、结算流程、环境切换、以及全部自动验收脚本（`-autoshot -envtest / -painttest / -raincheck / -resulttest / -racetest / -moosecheck / -mooseplan / -daycheck …`）。 |
| `ShowcaseGameMode.h/.cpp` | 104 / 700 | **场景搭建与环境**。生成展台地台、背景墙、天光、天空球、展台点光；`BuildAtmosphere()` 建 SkyAtmosphere + VolumetricCloud；`BuildRain()` 建雨滴后期材质与雨丝；`ApplyEnvironment()` 按 白天 / 黑夜 / 黄昏 / 雨天 四套参数统一设置太阳、雾（含体积雾）、后期、曝光、白平衡。 |
| `RainFX.h/.cpp` | 49 / 158 | **雨丝粒子**。`UHierarchicalInstancedStaticMeshComponent` 批量实例化 ~3200 根细长雨丝，盒子跟随摄像机、出盒循环，每帧一次 `BatchUpdateInstancesTransforms`。 |
| `ShowcaseUI.h/.cpp` | 165 / 1186 | **全部 Slate UI**。自绘控件：`SShowcaseButton`（小按钮）、`SNavRow`（测试入口行）、`SPaintChip`（车漆色块）、`SGlowPanel`（发光面板）、`SResultFx`（结算面板特效层：呼吸描边、涟漪、扫光、频谱柱、56 颗闪烁粒子）。 |

---

## 关键实现要点（改代码前先看）

1. **坐标系**：车的前向必须用 `Target->GetActorQuat().RotateVector(FVector(0,1,0))` 取，不要用 `GetForwardVector()`（网格朝向与 Actor 朝向不一致）。
2. **材质不由美术给参数**：`M_CarPaint` 只认 `BaseColor / Metallic / Roughness / ClearCoat / ClearCoatRoughness`；`M_Studio` 额外有 `Emissive`。所有材质都在 `SetupMaterials()` 里按槽位名字（`车漆`、`glass`、`red_light`、`转向灯_左` …）匹配后替换成 MID。
3. **资产全部按字符串路径 `LoadObject`**，烘焙器扫不到引用关系，所以 `Config/DefaultGame.ini` 里用 `+DirectoriesToAlwaysCook` 把 `/Game` 与 `/Engine/BasicShapes` 整体强制烘焙。新增资产如果只在代码里按路径加载，不用改打包配置（`/Game` 已整包烘焙）。
4. **整车网格加载**：先直取 `/Game/帕拉梅拉2_UE_SkeletalMesh/Panamera2.Panamera2`，失败才回退到扫 Content 目录（打包后 Content 不在磁盘上，扫盘必然失败，所以直取是主路径）。
5. **路面碰撞**：赛道用 `Plane` 拼的路面自带碰撞；测试中车辆 Z 锁死，不会下沉。
6. **雨天性能衰减**：`ACarShowcaseActor::SetWeatherScale(AccelScale, BrakeScale)`，雨天为 `(0.90, 0.85)`，即动力 −10%、满制动 −15%。

---

## 数值速查

| 项目 | 干燥 | 雨天 |
|---|---|---|
| 0–100 km/h | 5.20 s（≈0.535 G 平均） | 5.73 s（≈0.481 G 平均） |
| 满制动减速度 | 700 cm/s²（≈0.714 G） | 595 cm/s²（≈0.607 G） |
| 150 km/h 制动距离 | 123.8 m | 145.8 m |

灯语：刹车灯常亮 → ABS（>80 km/h 触发）后 0–1 s 常亮、1–3 s 0.1 s 频闪、3 s 后叠加双闪（双闪 0.55 s 独立节拍）；车速降到 10 km/h 以下锁存，回升到 11 km/h 才解除。

---

## 编译

```powershell
& "E:\Program Files\Epic Games\UE_5.7\Engine\Build\BatchFiles\Build.bat" `
  PanameraTestEditor Win64 Development `
  -Project="<工程路径>\PanameraTest.uproject" -WaitMutex
```

打包（Development，产物见同级 `Windows\`）：

```powershell
& "E:\Program Files\Epic Games\UE_5.7\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun `
  -project="<工程路径>\PanameraTest.uproject" -noP4 -platform=Win64 `
  -clientconfig=Development -build -cook -stage -pak -archive `
  -archivedirectory="<输出目录>" -nocompileeditor -unattended
```

---

## 打包版赛道消失的根因与修复（2026-12-07）

现象：编辑器里三条赛道正常，打包后只有车、天空、雨丝、HUD，路面/护栏/门架/锥桶全不见。

两处原因叠加：

1. `ATestTrackActor::OnConstruction` 在关卡装载时会先搭一遍，组件随 spawn 流程被清掉，`AllMeshes` 里只剩 16 个空指针；`BeginPlay` 里用 `if (AllMeshes.Num() == 0)` 判断"要不要重建"，于是永远不会重建。
2. 即使重建，实例是在 `RegisterComponent()` **之后**才 `AddInstance` 的，组件包围盒不会自动重算，打包版里 `BoxExtent = (0,0,0)`，整条赛道被视锥剔除（编辑器里被其它流程顺手刷了包围盒，所以看不到这个坑）。

修复：

- `OnConstruction` 在游戏世界直接 `return`，几何统一由 `BeginPlay` **无条件** `ClearBuilt() + BuildAll()` 重建，编辑器视口仍走构造脚本。
- `BuildAll()` 末尾对所有 ISM 调 `UpdateBounds()` + `MarkRenderStateDirty()`。

排查手法：在 `BeginPlay` 打印每个 ISM 的 `GetInstanceCount() / IsRegistered() / IsVisible() / Bounds`，打包版日志里直接能看到 `BoxExtent=(X=0.000 Y=0.000 Z=0.000)` 这一行。

---

## 场景丰富化：城市 / 山体 / 水面（2026-12-07）

原展台是封闭暗房（三面墙 + 实心地面），撤掉之后外面什么都没有，画面单调。新增 `ABackdropScenery` 用**程序化实例化几何**做远景，不依赖任何贴图资产（工程里没有城市/山体贴图，运行时也无法编译新材质）。

### 结构

`BackdropScenery.cpp` 的 `Setup()` 依次构建：

- `BuildCity()` —— 三层楼群 + 侧翼，全部是 Cube 拉高。远排在 `Y=+4600`，中排 `+3400`，近排 `+2400`，侧翼按 ±32°~112° 铺；窗灯是贴在朝原点那一面的小 Cube，单独一个 ISM。
- `BuildHills()` —— Sphere 拉扁成半球埋进地表当山脊，集中在车尾方向（角度 118°~242°），远山 `4700~6400 m`、近丘 `3050~4250 m`。
- `BuildWater()` —— 一块 3 km 见方的水盘，顶面压在 `Z=-2`（和原来地面同高，车与展台不下沉）。
- `BuildGlints()` —— 六组极薄的 Cube 片，散在水盘上做"波光"，`Tick` 里按不同相位呼吸。

视差靠**真实远近差**（城市 2.4~4.6 km、山 3.0~6.4 km），不是位移 hack。远景层用 `ScenerySnapRadius = 250000`（2.5 km）吸附到摄像机：赛道在 `X=500000`，展台在 `0`，两者相距 5.6 km，超过 2.5 km 就整层搬过去，所以两个场景都能看到同一套远景。

### 三个已经踩过的坑

**1. `M_Studio` 缺 `bUsedWithInstancedStaticMeshes`**

远景全部是 ISM，材质用 `/Game/Showcase/M_Studio`。该材质没勾"支持实例化静态网格"Usage，所有 ISM 会静默退回默认材质，参数（BaseColor / Emissive）全部无效，表现是城市一片纯黑。日志里的决定性证据：

```
LogMaterial: Warning: Material ...MID_M_Studio_0 missing bUsedWithInstancedStaticMeshes=True!
```

修法：跑 `UnrealEditor-Cmd.exe "P:\PanameraTest\PanameraTest.uproject" -run=pythonscript -script="P:\PanameraTest\fix_mat.py" -unattended -nosplash`，脚本里 `set_editor_property("used_with_instanced_static_meshes", True)` + `save_asset`。这个标志已经写进资产，若哪天被回滚，城市/标牌/锥桶会一起变默认材质。

**2. 水不能用 `Metallic = 1`**

金属的反射率就是 `BaseColor`，深色水设 `Metallic=1` 等于给了一块"几乎不反射的黑板"。正确做法是 `Metallic = 0`，走默认 4% 的 F0 + 菲涅尔：掠射角强反射（把天空和车映出来），垂直看只有一点反光，这才是水的样子。粗糙度控制映出来的清晰度，`0.22~0.28` 之间既能看出倒影，又不会把体积云原样印在地上形成"砖纹"。

**3. 天空球和云的显示范围**

- 白天/黑夜用 HDR/EXR 天空球，但 HDR 贴图的**地平线以上到低空**接近全黑，撤掉暗房墙后就是一块黑板。处理：`SkyBrightness` 提到 `0.92`（白天）/ `0.50`（黑夜），并且把雾密度提到 `0.000038`，让地平线附近的黑带被雾色填成蓝灰。
- 黄昏/雨天走实时大气。体积云**云底是背光面**，从下往上看永远是暗的，压低云层只会得到一片死黑的云顶。处理：黄昏云底抬到 `12 km`（`SetLayerBottomAltitude`），赛道平视视角仍能看到被夕阳照亮的金色云海，展台的低俯角视角里云已经出画，不会变成黑块。

### 演示机位为什么调平

"整车"原机位俯角 15°，垂直半视角只有 11°，地平面以上全部在画外——画面里永远只有地面，加什么远景都看不见。压到 **6°** 之后地平线进入画面上方约 1/5，山脊和天空才立得住。配套把城市压到 30~200 m、山压到 80~320 m，是按"2.4~4.7 km 距离上占 1°~5° 仰角"反推的，不是随便给的数。

### 新增/改动文件

- `BackdropScenery.h` / `.cpp` —— 新增，远景层 actor。
- `ShowcaseGameMode.cpp` —— `BuildStudio` 删掉三面墙与实体地面；spawn `ABackdropScenery`；`SetTestMode` / `ApplyEnvironment` 下发 `SetWaterVisible` 与 `ApplyEnv`；雾重写为户外参数；天空球亮度与体积云高度按上面调。
- `ShowcasePawn.cpp` —— "整车"机位 `TargetPitch` 15 → 6。
- `fix_mat.py` —— 修 `M_Studio` 的 ISM Usage 标志。

---

## 柔光箱加灯架（2026-12-07）

撤掉暗房墙之后，`BuildStudio()` 里那几块自发光 Cube 全部悬在空中，看着不真实。补齐三件事：

1. **灯架**：`AddStand(落点, 面板底面Z, 柱粗, 底盘半径)` 生成"底盘 → 立柱 → 顶部卡箍"三段。底盘落在 `Z=-2`（水面顶面），上半截露出水面；立柱从 `Z=2` 顶到面板底面；卡箍比立柱粗 2.8 倍，把灯体和柱子接住。
2. **灯体背板**：发光面背后 7 cm 加一块略大的深灰 Cube（`HousingMat`，Roughness 0.55 / Metallic 0.30），把 8 cm 的发光厚边包住。没有壳的发光片怎么看都像贴图。
3. **立柱材质** `StandMat`：`(0.026, 0.028, 0.032)`、Roughness 0.45、Metallic 0.70，和水面倒影拉开层次。

落点：左右侧光各一根柱子在 `(±950, -60)`，面板底面 `Z=300`；车尾轮廓光两根在 `(±128, -1050)`，面板底面 `Z=350`。顶部主柔光箱在 `Z=1300`（13 m），六个机位全部在画外，不配支架。

注意：这几个灯位在默认 46° 水平视角下、`TargetDistance` 上限 1800 时仍在画面左右边界之外（半宽只有 764 cm，灯在 950 cm），只有拉远或放宽 FOV 才会进画。改完用临时 4200 的缩放上限 + 拉远机位截图核对过立柱与水面倒影，核对完已还原。

---

## 展台面光（2026-12-08）

`SpawnSoftbox()` 只建了自发光面板、从来没被调用过，全车没有一盏真实光源，车漆高光全靠 Lumen 猜。补法：四块面板各挂一盏同尺寸 `ARectLight`——顶灯 2×5 m 朝下、左右侧光 2×1.6 m 朝车、尾部轮廓 3.2×1 m 朝前，按平方反比出真实面光。

强度是实测标定的：`-areascale=0` 与 `1` 对比车身平均亮度 59.8 vs 59.8（零贡献），`8` 倍才 66.1（+10% 且不爆），故基准定 6 倍：顶灯 24000、主侧 14400、辅侧 9600、轮廓 7200，再乘环境系数（白天 0.5 / 黄昏 1.0 / 雨天 0.95 / 夜 1.0）。只有顶灯与主侧光开投影，太阳阴影距离收到 300 m。

---

## 麋鹿场地改 ISO 3888-2 + 经典 8 锥段（2026-12-09）

锥桶换成 Fab 资产 `traffic_restriction_cone`（工程 Content 里原本没有，从 `大众ID7` 工程复制了 `traffic_restriction_cone` / `color_orange` / `color_white` 三个 uasset 到 `Content/Fab/Cone_for_traffic_restriction/`）。网格包围盒 extent `(19.5, 19.5, 35.5) cm`、轴心在底面、锥高 70.4 cm，两个材质槽都勾了 `bUsedWithInstancedStaticMeshes`，所以 `MakeISM` 传 `nullptr` 保留网格自带材质（传材质会把手里的 `M_Studio` 坑重演一遍）。

场地（`BuildMooseCones`）：

| 段 | 长度 | 宽度 |
|---|---|---|
| 1 入口 | 12 m | `1.1 × 车宽 + 0.25` = 238.1 cm |
| 2 变线引导 | 13.5 m | 不限宽，斜切到 B 区 |
| 3 避障区 | 11 m | `车宽 + 1` = 293.7 cm，中心左偏 100 cm |
| 4 回线引导 | 12.5 m | 斜切回 C 区 |
| 5 出口 | 12 m | `1.3 × 车宽 + 0.25`，不小于 300 cm → 取 300 cm |
| 6 经典段 | 出口后 20 m 起 | 单列 8 个锥，间距 `4 × 车身长` = 1514.7 cm |

关键取舍：**门宽按真车 1:1 尺寸（193.7 cm）套公式，锥距按屏幕里 0.75 倍的实测车身（378.7 cm）**。前者保证闸门松紧符合真实标准，后者避免锥桶稀成虚线。两个基准分别是 `CourseCarWidth` 和 `VehicleWidth/VehicleLength`，判定箱只用后者（半宽 72.6 / 半长 189.3 / 高 106.4），互不影响。

判定从"圆心距离 < 150 cm"改成**车身坐标系 OBB**：把 `D = Cone - CarLoc` 用 yaw 旋到车身系，`|LX| ≤ 半宽+12` 且 `|LY| ≤ 半长+12` 即撞倒（12 cm 是锥底半径容差）。原来用 32 位掩码记状态，38 个锥会溢出，改成 `TArray<uint8> ConeHit`，并在每帧做 `Num() != Cones.Num()` 的重建保护。

---

## 白天压暗 + 体积雾（2026-12-09）

白天偏亮且发灰，根因是环境光填得太满、没有空气介质。改动：

- 曝光 10.7 → 10.45（−0.25 EV）；太阳 3.5/3.6 → 3.20/3.30，色温 `(1.00, 0.95, 0.89)`
- 天光 0.45 → 0.30（赛道）/ 0.15 → 0.11（展台）
- 赛道天空球亮度 0.92 → 1.12（展台仍 0.92），让"天比地亮"
- 体积雾：白天密度 `5.0e-5`、高度衰减 0.22、只覆盖近 45 m，太阳散射 1.35；黄昏 1.6 / 雨天 0.35 / 夜 0.3，各自标定
- 白天单独加对比 1.06、饱和 0.96；黄昏/雨天保持 1.03 / 0.97

体积雾**只在赛道开**：展台那圈天空球半径只有几十米，一开体积雾整片天会被雾色糊成灰墙（实测第一版就是这样，已回退成 `SetVolumetricFog(bInTest)`）。实测赛道白天整体亮度 85.9 → 73.6（−14%）。

