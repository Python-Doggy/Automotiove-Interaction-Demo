#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Brushes/SlateColorBrush.h"

class AShowcasePlayerController;

/** 展台小按钮（右上机位、底部灯光/车身） */
class SShowcaseButton : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SShowcaseButton) {}
		SLATE_ARGUMENT(FText, Label)
		SLATE_ATTRIBUTE(bool, Active)
		SLATE_EVENT(FSimpleDelegate, OnClicked)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

private:
	FSlateBrush NormalBrush;
	FSlateBrush HoverBrush;
	FSlateBrush PressedBrush;
	FSlateBrush ActiveBrush;
	TAttribute<bool> IsActive;
	FSimpleDelegate Clicked;

	bool bHovered = false;
	bool bPressed = false;
};

/** 左侧测试入口：编号 + 中文名 + 英文副标 */
class SNavRow : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNavRow) {}
		SLATE_ARGUMENT(FText, IndexText)
		SLATE_ARGUMENT(FText, Title)
		SLATE_ARGUMENT(FText, Subtitle)
		SLATE_ATTRIBUTE(bool, Active)
		SLATE_EVENT(FSimpleDelegate, OnClicked)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

private:
	FSlateBrush BaseBrush;
	FSlateBrush HoverBrush;
	FSlateBrush ActiveBrush;
	FSlateBrush BarBrush;
	TAttribute<bool> IsActive;
	FSimpleDelegate Clicked;

	bool bHovered = false;
	bool bPressed = false;
};

/** 车漆色块：填色小方块 + 对比色文字，选中时高亮描边 */
class SPaintChip : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SPaintChip) {}
		SLATE_ARGUMENT(FText, Label)
		SLATE_ATTRIBUTE(FLinearColor, Color)
		SLATE_ATTRIBUTE(bool, Active)
		SLATE_EVENT(FSimpleDelegate, OnClicked)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;
	virtual void OnMouseLeave(const FPointerEvent& MouseEvent) override;

private:
	TAttribute<FLinearColor> ChipColor;
	TAttribute<bool> IsActive;
	FSimpleDelegate Clicked;

	bool bHovered = false;
	bool bPressed = false;
	bool bArmed = false;
};

/** 结算面板特效层：光晕、涟漪、呼吸描边、扫光、频谱小柱、闪烁粒子 */
class SResultFx : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SResultFx) {}
		SLATE_ATTRIBUTE(float, FxTime)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FSpark
	{
		FVector2D Pos = FVector2D::ZeroVector;   // 归一化位置
		float RiseSpeed = 0.0f;
		float Phase = 0.0f;
		float Freq = 1.0f;
		float Size = 1.5f;
		float Alpha = 1.0f;
	};

	TAttribute<float> FxTime;
	TArray<FSpark> Sparks;
};

/** 带发光描边的面板容器 */
class SGlowPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGlowPanel) {}
		SLATE_ARGUMENT(FMargin, Padding)
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateBrush PanelBrush;
	FSlateBrush GlowOuterBrush;
	FSlateBrush GlowInnerBrush;
	FMargin Pad;
};

/** 左侧测试面板 + 顶部/底部 HUD */
class SShowcaseUI : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SShowcaseUI) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AShowcasePlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	TSharedRef<SWidget> MakeButton(const FText& Label, FSimpleDelegate OnClick, TAttribute<bool> Active);
	TSharedRef<SWidget> MakeNavRow(const FText& Index, const FText& Title, const FText& Sub, FSimpleDelegate OnClick, TFunction<bool()> Active);

	FText GetStatusText() const;
	FText GetSpeedText() const;
	FText GetMetricText() const;
	FText GetResultText() const;
	FText GetHintText() const;
	FText GetTestCN() const;
	FText GetTestEN() const;
	EVisibility GetShowcaseVisibility() const;
	EVisibility GetTestVisibility() const;
	EVisibility GetResultVisibility() const;

	TWeakObjectPtr<AShowcasePlayerController> WeakPC;
	TSharedPtr<STextBlock> StatusBlock;

	// 结算面板动效
	TSharedPtr<SBox> ResultBox;
	TSharedPtr<STextBlock> ResultTitle;
	float ResultAnim = 0.0f;
	float ResultFxTime = 0.0f;

	FSlateBrush PanelBrush;
	FSlateBrush GlowOuterBrush;
	FSlateBrush GlowInnerBrush;
	FSlateBrush DividerBrush;
	FSlateBrush BarBrush;
	FSlateBrush ResultBrush;
};
