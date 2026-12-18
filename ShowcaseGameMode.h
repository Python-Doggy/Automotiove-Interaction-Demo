#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShowcaseGameMode.generated.h"

class AStaticMeshActor;
class APointLight;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UStaticMesh;
class ADirectionalLight;
class ARectLight;
class ASkyLight;
class ASkyAtmosphere;
class AVolumetricCloud;
class APostProcessVolume;
class AExponentialHeightFog;
class ATestTrackActor;
class ARainFX;
class ABackdropScenery;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class USkyAtmosphereComponent;
class UVolumetricCloudComponent;

/** 环境光预设：白天 HDR / 黑夜 EXR / 黄昏（大气+体积云+低角度定向光）/ 雨天 */
UENUM(BlueprintType)
enum class EShowcaseEnv : uint8
{
	Day,
	Night,
	Dusk,
	Rain
};

UCLASS()
class PANAMERATEST_API AShowcaseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AShowcaseGameMode();

	virtual void BeginPlay() override;

	/** 白天/黑夜：换天空球贴图并整体调光（旧接口，等价于 SetEnvironment(Day/Night)） */
	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void SetDayNight(bool bWantNight);

	/** 环境预设：白天 / 黑夜 / 黄昏 / 雨天 */
	UFUNCTION(BlueprintCallable, Category = "Showcase")
	void SetEnvironment(EShowcaseEnv NewEnv);

	EShowcaseEnv GetEnvironment() const { return Env; }

	bool IsNight() const { return Env == EShowcaseEnv::Night; }

	/** 进/出测试赛道时调整雾与天空可见性 */
	void SetTestMode(bool bInTest);

	/** 仅调试用：直接改天空球亮度，用于标定曝光 */
	void DebugSetSkyBrightness(float Brightness);

	ATestTrackActor* GetTrack() const { return Track; }

private:
	void BuildStudio();
	void BuildSky();
	void BuildAtmosphere();
	void BuildRain();
	void EnsurePlayerPawn();

	void ApplyEnvironment();

	AStaticMeshActor* SpawnShape(UStaticMesh* Mesh, const FVector& Loc, const FRotator& Rot, const FVector& Scale, UMaterialInterface* Mat);
	UMaterialInstanceDynamic* MakeStudioMat(const FLinearColor& Base, float Roughness, float Metallic, const FLinearColor& Emissive);
	void SpawnSoftbox(const FVector& Loc, const FRotator& Rot, float W, float H, const FLinearColor& Color, float Intensity, bool bCastShadow = false);

	UPROPERTY()
	TObjectPtr<UMaterialInterface> StudioMat;

	UPROPERTY()
	TObjectPtr<ATestTrackActor> Track;

	UPROPERTY()
	TObjectPtr<ADirectionalLight> Sun;

	UPROPERTY()
	TObjectPtr<ASkyLight> SkyLight;

	UPROPERTY()
	TObjectPtr<APostProcessVolume> PostVolume;

	UPROPERTY()
	TObjectPtr<AExponentialHeightFog> Fog;

	UPROPERTY()
	TObjectPtr<AStaticMeshActor> SkyDome;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SkyMat;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SkyMatDay;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SkyMatNight;

	UPROPERTY()
	TObjectPtr<ASkyAtmosphere> SkyAtmos;

	UPROPERTY()
	TObjectPtr<AVolumetricCloud> CloudLayer;

	UPROPERTY()
	TObjectPtr<ARainFX> RainFX;

	UPROPERTY()
	TObjectPtr<ABackdropScenery> Scenery;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> RainPPMat;

	UPROPERTY()
	TArray<TObjectPtr<APointLight>> StudioPointLights;

	/** 柔光箱背后的真实面光源（ARectLight），以及各自的基础强度，用来按环境整体缩放 */
	UPROPERTY()
	TArray<TObjectPtr<ARectLight>> AreaLights;

	TArray<float> AreaBaseIntensity;

	EShowcaseEnv Env = EShowcaseEnv::Day;
	bool bInTest = false;
	bool bSkyOverride = false;
	float SkyOverrideValue = 1.0f;
};
