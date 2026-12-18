#include "ShowcaseUI.h"

#include "ShowcasePlayerController.h"
#include "CarShowcaseActor.h"
#include "TestTrackActor.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderTransform.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const FLinearColor TextMain(0.93f, 0.96f, 1.00f, 1.0f);
	const FLinearColor TextDim(0.48f, 0.58f, 0.72f, 1.0f);
	const FLinearColor Accent(0.32f, 0.70f, 1.00f, 1.0f);

	FSlateFontInfo UiFont(const FName& Typeface, int32 Size)
	{
		return FCoreStyle::GetDefaultFontStyle(Typeface, Size);
	}

	FLinearColor AccentAlpha(float A)
	{
		return FLinearColor(Accent.R, Accent.G, Accent.B, A);
	}

	// 纯色填充刷（FSlateColorBrush 会真正使用 RGB；RoundedBox 刷在 5.7 里只吃 alpha）
	FSlateBrush SolidBrush(const FLinearColor& C)
	{
		return FSlateColorBrush(C);
	}

	// 1px 级细描边：四条细矩形，保证颜色与粗细都可控
	void PaintBorder(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const FLinearColor& C, float W)
	{
		const FVector2f Size = Geo.GetLocalSize();
		if (Size.X <= 0.0f || Size.Y <= 0.0f)
		{
			return;
		}
		FSlateBrush B = SolidBrush(C);
		auto Line = [&](const FVector2f& Loc, const FVector2f& LineSize)
		{
			FSlateDrawElement::MakeBox(Out, Layer,
				Geo.ToPaintGeometry(LineSize, FSlateLayoutTransform(Loc)),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, C);
		};
		Line(FVector2f(0.0f, 0.0f), FVector2f(Size.X, W));
		Line(FVector2f(0.0f, Size.Y - W), FVector2f(Size.X, W));
		Line(FVector2f(0.0f, 0.0f), FVector2f(W, Size.Y));
		Line(FVector2f(Size.X - W, 0.0f), FVector2f(W, Size.Y));
	}
}

// =========================== 小按钮 ===========================

void SShowcaseButton::Construct(const FArguments& InArgs)
{
	IsActive = InArgs._Active;
	Clicked = InArgs._OnClicked;

	NormalBrush = SolidBrush(FLinearColor(0.020f, 0.045f, 0.080f, 0.86f));
	HoverBrush = SolidBrush(FLinearColor(0.045f, 0.110f, 0.190f, 0.94f));
	PressedBrush = SolidBrush(FLinearColor(0.070f, 0.170f, 0.290f, 0.96f));
	ActiveBrush = SolidBrush(FLinearColor(0.080f, 0.220f, 0.390f, 0.96f));

	SetCursor(EMouseCursor::Hand);

	ChildSlot
	[
		SNew(SBox)
		.Padding(FMargin(15.0f, 7.0f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(InArgs._Label)
			.Font(UiFont(TEXT("Regular"), 12))
			.ColorAndOpacity_Lambda([this]()
			{
				return IsActive.Get() ? FLinearColor(1.0f, 1.0f, 1.0f, 1.0f) : FLinearColor(0.72f, 0.80f, 0.92f, 1.0f);
			})
		]
	];
}

int32 SShowcaseButton::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FSlateBrush* Brush = &NormalBrush;
	FLinearColor Fill(0.020f, 0.045f, 0.080f, 0.86f);
	FLinearColor BorderColor(0.30f, 0.55f, 0.85f, 0.32f);
	if (IsActive.Get())
	{
		Brush = &ActiveBrush;
		Fill = FLinearColor(0.080f, 0.220f, 0.390f, 0.96f);
		BorderColor = FLinearColor(0.42f, 0.80f, 1.00f, 0.95f);
	}
	else if (bPressed)
	{
		Brush = &PressedBrush;
		Fill = FLinearColor(0.070f, 0.170f, 0.290f, 0.96f);
		BorderColor = FLinearColor(0.40f, 0.78f, 1.00f, 0.85f);
	}
	else if (bHovered)
	{
		Brush = &HoverBrush;
		Fill = FLinearColor(0.045f, 0.110f, 0.190f, 0.94f);
		BorderColor = FLinearColor(0.35f, 0.70f, 1.00f, 0.65f);
	}

	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Fill);
	PaintBorder(OutDrawElements, LayerId + 1, AllottedGeometry, BorderColor, 1.0f);

	const int32 TextLayer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
	return TextLayer;
}

FReply SShowcaseButton::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bPressed = true;
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	return FReply::Unhandled();
}

FReply SShowcaseButton::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bPressed && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bPressed = false;
		if (MyGeometry.IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			Clicked.ExecuteIfBound();
		}
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

void SShowcaseButton::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	bHovered = true;
}

void SShowcaseButton::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	bHovered = false;
}

// =========================== 车漆色块 ===========================

void SPaintChip::Construct(const FArguments& InArgs)
{
	ChipColor = InArgs._Color;
	IsActive = InArgs._Active;
	Clicked = InArgs._OnClicked;

	SetCursor(EMouseCursor::Hand);

	ChildSlot
	[
		SNew(SBox)
		.HeightOverride(26.0f)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(STextBlock)
			.Text(InArgs._Label)
			.Font(UiFont(TEXT("Regular"), 11))
			.ColorAndOpacity_Lambda([this]()
			{
				const FLinearColor C = ChipColor.Get();
				const float L = 0.2126f * C.R + 0.7152f * C.G + 0.0722f * C.B;
				// 亮色块用深字，暗色块用白字
				return (L > 0.42f) ? FLinearColor(0.05f, 0.07f, 0.11f, 0.94f)
								   : FLinearColor(0.94f, 0.96f, 1.00f, 0.94f);
			})
		]
	];
}

int32 SPaintChip::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	if (Size.X <= 0.0f || Size.Y <= 0.0f)
	{
		return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	}

	const FLinearColor C = ChipColor.Get();
	const bool bOn = IsActive.Get();

	// 底色
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(),
		FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(C.R, C.G, C.B, 1.0f));

	// 上半部提亮一点，像一块有弧度的漆面
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
		AllottedGeometry.ToPaintGeometry(FVector2f(Size.X, Size.Y * 0.5f), FSlateLayoutTransform(FVector2f(0.0f, 0.0f))),
		FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, 0.10f));

	// 未选中的色块整体压暗，选中的保持满亮度 —— 不管什么颜色都能一眼看出选的是哪块
	if (!bOn)
	{
		const float Dim = bHovered ? 0.18f : 0.32f;
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(),
			FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(0.004f, 0.010f, 0.022f, Dim));
	}

	// 选中：2px 亮描边 + 底部 2px 高亮条；未选中：一圈很淡的白描边
	if (bOn)
	{
		PaintBorder(OutDrawElements, LayerId + 3, AllottedGeometry, FLinearColor(0.60f, 0.88f, 1.00f, 0.98f), 2.0f);
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 4,
			AllottedGeometry.ToPaintGeometry(FVector2f(Size.X, 2.0f), FSlateLayoutTransform(FVector2f(0.0f, Size.Y - 2.0f))),
			FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(0.60f, 0.88f, 1.00f, 0.95f));
	}
	else
	{
		PaintBorder(OutDrawElements, LayerId + 3, AllottedGeometry, FLinearColor(1.0f, 1.0f, 1.0f, bHovered ? 0.45f : 0.12f), 1.0f);
	}

	const int32 TextLayer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 5, InWidgetStyle, bParentEnabled);
	return TextLayer;
}

FReply SPaintChip::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bPressed = true;
		bArmed = true;
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	return FReply::Unhandled();
}

FReply SPaintChip::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bPressed && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bPressed = false;
		bArmed = false;
		if (MyGeometry.IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			Clicked.ExecuteIfBound();
		}
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

void SPaintChip::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	bHovered = true;
}

void SPaintChip::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	bHovered = false;
	bPressed = false;
	bArmed = false;
}

// =========================== 测试入口行 ===========================

void SNavRow::Construct(const FArguments& InArgs)
{
	IsActive = InArgs._Active;
	Clicked = InArgs._OnClicked;

	BaseBrush = SolidBrush(FLinearColor(0.015f, 0.032f, 0.058f, 0.72f));
	HoverBrush = SolidBrush(FLinearColor(0.035f, 0.085f, 0.150f, 0.90f));
	ActiveBrush = SolidBrush(FLinearColor(0.045f, 0.120f, 0.210f, 0.94f));
	BarBrush = SolidBrush(Accent);

	SetCursor(EMouseCursor::Hand);

	ChildSlot
	[
		SNew(SBox)
		.Padding(FMargin(16.0f, 9.0f, 14.0f, 9.0f))
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(34.0f)
				[
					SNew(STextBlock)
					.Text(InArgs._IndexText)
					.Font(UiFont(TEXT("Light"), 11))
					.ColorAndOpacity(Accent)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(6.0f, 0.0f, 8.0f, 0.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock)
					.Text(InArgs._Title)
					.Font(UiFont(TEXT("Regular"), 15))
					.ColorAndOpacity(TextMain)
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(InArgs._Subtitle)
					.Font(UiFont(TEXT("Light"), 8))
					.ColorAndOpacity(TextDim)
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(FText::FromString(TEXT(">")))
				.Font(UiFont(TEXT("Light"), 13))
				.ColorAndOpacity_Lambda([this]() { return IsActive.Get() ? Accent : TextDim * 0.8f; })
			]
		]
	];
}

int32 SNavRow::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const bool bActive = IsActive.Get();
	const FSlateBrush* Brush = bActive ? &ActiveBrush : (bHovered ? &HoverBrush : &BaseBrush);
	const FLinearColor Fill = bActive ? FLinearColor(0.045f, 0.120f, 0.210f, 0.94f)
		: (bHovered ? FLinearColor(0.035f, 0.085f, 0.150f, 0.90f) : FLinearColor(0.015f, 0.032f, 0.058f, 0.72f));
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Fill);
	PaintBorder(OutDrawElements, LayerId + 1, AllottedGeometry,
		bActive ? FLinearColor(0.40f, 0.78f, 1.00f, 0.85f) : FLinearColor(0.25f, 0.48f, 0.75f, bHovered ? 0.55f : 0.20f), 1.0f);

	if (bActive || bHovered)
	{
		const FVector2D Size = AllottedGeometry.GetLocalSize();
		const float BarH = Size.Y * 0.56f;
		FSlateDrawElement::MakeBox(
			OutDrawElements,
			LayerId + 2,
			AllottedGeometry.ToPaintGeometry(FVector2D(2.0f, BarH), FSlateLayoutTransform(FVector2D(0.0f, (Size.Y - BarH) * 0.5f))),
			FCoreStyle::Get().GetBrush("WhiteBrush"),
			ESlateDrawEffect::None,
			bActive ? Accent : AccentAlpha(0.55f));
	}

	const int32 TextLayer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 3, InWidgetStyle, bParentEnabled);
	return TextLayer;
}

FReply SNavRow::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bPressed = true;
		return FReply::Handled().CaptureMouse(SharedThis(this));
	}
	return FReply::Unhandled();
}

FReply SNavRow::OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (bPressed && MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bPressed = false;
		if (MyGeometry.IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
		{
			Clicked.ExecuteIfBound();
		}
		return FReply::Handled().ReleaseMouseCapture();
	}
	return FReply::Unhandled();
}

void SNavRow::OnMouseEnter(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	bHovered = true;
}

void SNavRow::OnMouseLeave(const FPointerEvent& MouseEvent)
{
	bHovered = false;
}

// =========================== 发光面板 ===========================

void SGlowPanel::Construct(const FArguments& InArgs)
{
	Pad = InArgs._Padding;

	PanelBrush = SolidBrush(FLinearColor(0.008f, 0.018f, 0.034f, 0.94f));
	GlowOuterBrush = SolidBrush(FLinearColor(0.12f, 0.42f, 0.85f, 0.055f));
	GlowInnerBrush = SolidBrush(FLinearColor(0.16f, 0.50f, 0.95f, 0.10f));

	ChildSlot
	[
		SNew(SBox)
		.Padding(Pad)
		[
			InArgs._Content.Widget
		]
	];
}

int32 SGlowPanel::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();

	FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(Size + FVector2D(40.0f, 40.0f), FSlateLayoutTransform(FVector2D(-20.0f, -20.0f))),
		FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(0.10f, 0.38f, 0.80f, 0.05f));

	FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
		AllottedGeometry.ToPaintGeometry(Size + FVector2D(12.0f, 12.0f), FSlateLayoutTransform(FVector2D(-6.0f, -6.0f))),
		FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(0.14f, 0.46f, 0.90f, 0.09f));

	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(0.008f, 0.018f, 0.034f, 0.95f));
	PaintBorder(OutDrawElements, LayerId + 1, AllottedGeometry, FLinearColor(0.34f, 0.68f, 1.00f, 0.55f), 1.0f);

	return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 2, InWidgetStyle, bParentEnabled);
}

// =========================== 主界面 ===========================

void SShowcaseUI::Construct(const FArguments& InArgs)
{
	WeakPC = InArgs._Controller;


	PanelBrush = SolidBrush(FLinearColor(0.008f, 0.018f, 0.034f, 0.95f));
	GlowOuterBrush = SolidBrush(FLinearColor(0.10f, 0.38f, 0.80f, 0.05f));
	GlowInnerBrush = SolidBrush(FLinearColor(0.14f, 0.46f, 0.90f, 0.09f));
	DividerBrush = SolidBrush(FLinearColor(0.30f, 0.55f, 0.85f, 0.30f));
	BarBrush = SolidBrush(Accent);
	ResultBrush = SolidBrush(FLinearColor(0.006f, 0.016f, 0.030f, 0.96f));

	auto Active = [](TFunction<bool()> Fn) { return TAttribute<bool>::CreateLambda(MoveTemp(Fn)); };
	auto PC = [this]() { return WeakPC.Get(); };

	// ---------- 左侧：测试面板 ----------
	TSharedRef<SVerticalBox> TestList = SNew(SVerticalBox);

	TestList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 14.0f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("0 1   /   P E R F O R M A N C E   L A B")))
			.Font(UiFont(TEXT("Light"), 9))
			.ColorAndOpacity(AccentAlpha(0.9f))
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("TEST PROGRAM")))
			.Font(UiFont(TEXT("Light"), 28))
			.ColorAndOpacity(TextMain)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("性能测试 · 三条赛道")))
			.Font(UiFont(TEXT("Regular"), 11))
			.ColorAndOpacity(TextDim)
		]
	];

	TestList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
	[
		SNew(SBox).HeightOverride(1.0f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.30f, 0.55f, 0.85f, 0.30f)).Padding(FMargin(0.0f))
		]
	];

	TestList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)
	[
		MakeNavRow(FText::FromString(TEXT("01")), FText::FromString(TEXT("零百加速")), FText::FromString(TEXT("0 – 1 0 0   K M / H")),
			FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) { if (C->IsAutoShot()) return; C->StartTest(ETestKind::ZeroTo100); } }),
			[PC]() { auto* C = PC(); return C && C->IsInTest() && C->GetTestKind() == ETestKind::ZeroTo100; })
	];
	TestList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)
	[
		MakeNavRow(FText::FromString(TEXT("02")), FText::FromString(TEXT("制动测试")), FText::FromString(TEXT("B R A K I N G   T E S T")),
			FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) { if (C->IsAutoShot()) return; C->StartTest(ETestKind::Braking); } }),
			[PC]() { auto* C = PC(); return C && C->IsInTest() && C->GetTestKind() == ETestKind::Braking; })
	];
	TestList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
	[
		MakeNavRow(FText::FromString(TEXT("03")), FText::FromString(TEXT("麋鹿测试")), FText::FromString(TEXT("M O O S E   T E S T")),
			FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) { if (C->IsAutoShot()) return; C->StartTest(ETestKind::Moose); } }),
			[PC]() { auto* C = PC(); return C && C->IsInTest() && C->GetTestKind() == ETestKind::Moose; })
	];

	TestList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
	[
		SNew(SBox).HeightOverride(1.0f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.30f, 0.55f, 0.85f, 0.30f)).Padding(FMargin(0.0f))
		]
	];

	TestList->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("L I G H T I N G   /   环 境 光")))
			.Font(UiFont(TEXT("Light"), 8))
			.ColorAndOpacity(TextDim)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 3.0f, 0.0f)
			[
				MakeButton(FText::FromString(TEXT("白天  DAY")),
					FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) C->SetEnvMode(EShowcaseEnv::Day); }),
					Active([PC]() { auto* C = PC(); return C && C->GetEnvMode() == EShowcaseEnv::Day; }))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(3.0f, 0.0f, 0.0f, 0.0f)
			[
				MakeButton(FText::FromString(TEXT("黑夜  NIGHT")),
					FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) C->SetEnvMode(EShowcaseEnv::Night); }),
					Active([PC]() { auto* C = PC(); return C && C->GetEnvMode() == EShowcaseEnv::Night; }))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 4.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 3.0f, 0.0f)
			[
				MakeButton(FText::FromString(TEXT("黄昏  DUSK")),
					FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) C->SetEnvMode(EShowcaseEnv::Dusk); }),
					Active([PC]() { auto* C = PC(); return C && C->GetEnvMode() == EShowcaseEnv::Dusk; }))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(3.0f, 0.0f, 0.0f, 0.0f)
			[
				MakeButton(FText::FromString(TEXT("雨天  RAIN")),
					FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) C->SetEnvMode(EShowcaseEnv::Rain); }),
					Active([PC]() { auto* C = PC(); return C && C->GetEnvMode() == EShowcaseEnv::Rain; }))
			]
		]
	];

	TestList->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Text(FText::FromString(TEXT("N 键循环：白天 / 黑夜 / 黄昏 / 雨天")))
		.Font(UiFont(TEXT("Regular"), 9))
		.ColorAndOpacity(TextDim * 0.85f)
	];

	// ---------- 车漆 ----------
	TestList->AddSlot().AutoHeight().Padding(0.0f, 16.0f, 0.0f, 0.0f)
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("P A I N T   /   车 漆")))
			.Font(UiFont(TEXT("Light"), 8))
			.ColorAndOpacity(TextDim)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				SNew(SPaintChip)
				.Label(FText::FromString(TEXT("白")))
				.Color(FLinearColor(0.87f, 0.88f, 0.90f, 1.0f))
				.Active(Active([PC]() { auto* C = PC(); return C && C->GetCar() && C->GetCar()->GetPaintColor() == ECarPaint::White; }))
				.OnClicked(FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) if (auto* K = C->GetCar()) K->SetPaintColor(ECarPaint::White); }))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f, 0.0f, 2.0f, 0.0f)
			[
				SNew(SPaintChip)
				.Label(FText::FromString(TEXT("银")))
				.Color(FLinearColor(0.56f, 0.58f, 0.62f, 1.0f))
				.Active(Active([PC]() { auto* C = PC(); return C && C->GetCar() && C->GetCar()->GetPaintColor() == ECarPaint::Silver; }))
				.OnClicked(FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) if (auto* K = C->GetCar()) K->SetPaintColor(ECarPaint::Silver); }))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f, 0.0f, 2.0f, 0.0f)
			[
				SNew(SPaintChip)
				.Label(FText::FromString(TEXT("蓝")))
				.Color(FLinearColor(0.055f, 0.135f, 0.380f, 1.0f))
				.Active(Active([PC]() { auto* C = PC(); return C && C->GetCar() && C->GetCar()->GetPaintColor() == ECarPaint::Blue; }))
				.OnClicked(FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) if (auto* K = C->GetCar()) K->SetPaintColor(ECarPaint::Blue); }))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f, 0.0f, 2.0f, 0.0f)
			[
				SNew(SPaintChip)
				.Label(FText::FromString(TEXT("黑")))
				.Color(FLinearColor(0.030f, 0.032f, 0.038f, 1.0f))
				.Active(Active([PC]() { auto* C = PC(); return C && C->GetCar() && C->GetCar()->GetPaintColor() == ECarPaint::Black; }))
				.OnClicked(FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) if (auto* K = C->GetCar()) K->SetPaintColor(ECarPaint::Black); }))
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(2.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SPaintChip)
				.Label(FText::FromString(TEXT("红")))
				.Color(FLinearColor(0.550f, 0.045f, 0.055f, 1.0f))
				.Active(Active([PC]() { auto* C = PC(); return C && C->GetCar() && C->GetCar()->GetPaintColor() == ECarPaint::Red; }))
				.OnClicked(FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) if (auto* K = C->GetCar()) K->SetPaintColor(ECarPaint::Red); }))
			]
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("仅改基础色 · 金属度 / 粗糙度不变")))
			.Font(UiFont(TEXT("Regular"), 9))
			.ColorAndOpacity(TextDim * 0.85f)
		]
	];

	// ---------- 左侧：测试进行中面板 ----------
	TSharedRef<SVerticalBox> RunPanel = SNew(SVerticalBox);

	RunPanel->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Text(FText::FromString(TEXT("0 2   /   T E S T   R U N")))
		.Font(UiFont(TEXT("Light"), 9))
		.ColorAndOpacity(AccentAlpha(0.9f))
	];
	RunPanel->AddSlot().AutoHeight().Padding(0.0f, 6.0f, 0.0f, 0.0f)
	[
		SNew(STextBlock)
		.Text_Lambda([this]() { return GetTestCN(); })
		.Font(UiFont(TEXT("Regular"), 22))
		.ColorAndOpacity(TextMain)
	];
	RunPanel->AddSlot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 0.0f)
	[
		SNew(STextBlock)
		.Text_Lambda([this]() { return GetTestEN(); })
		.Font(UiFont(TEXT("Light"), 8))
		.ColorAndOpacity(TextDim)
	];
	RunPanel->AddSlot().AutoHeight().Padding(0.0f, 12.0f, 0.0f, 10.0f)
	[
		SNew(SBox).HeightOverride(1.0f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.30f, 0.55f, 0.85f, 0.30f)).Padding(FMargin(0.0f))
		]
	];
	RunPanel->AddSlot().AutoHeight()
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Bottom)
		[
			SNew(STextBlock)
			.Text_Lambda([this]() { return GetSpeedText(); })
			.Font(UiFont(TEXT("Light"), 56))
			.ColorAndOpacity(TextMain)
		]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.0f, 0.0f, 0.0f, 12.0f).VAlign(VAlign_Bottom)
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("km / h")))
			.Font(UiFont(TEXT("Light"), 10))
			.ColorAndOpacity(TextDim)
		]
	];
	RunPanel->AddSlot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 12.0f)
	[
		SNew(STextBlock)
		.Text_Lambda([this]() { return GetMetricText(); })
		.Font(UiFont(TEXT("Regular"), 11))
		.ColorAndOpacity(AccentAlpha(0.95f))
	];
	RunPanel->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 12.0f)
	[
		SNew(SBox).HeightOverride(1.0f)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.30f, 0.55f, 0.85f, 0.30f)).Padding(FMargin(0.0f))
		]
	];
	RunPanel->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 8.0f)
	[
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 3.0f, 0.0f)
		[
			MakeButton(FText::FromString(TEXT("重新开始  R")),
				FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) C->RestartTest(); }),
				Active([]() { return false; }))
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(3.0f, 0.0f, 0.0f, 0.0f)
		[
			MakeButton(FText::FromString(TEXT("结算 / 退出  O")),
				FSimpleDelegate::CreateLambda([PC]() { if (auto* C = PC()) C->ExitTest(); }),
				Active([]() { return false; }))
		]
	];
	RunPanel->AddSlot().AutoHeight()
	[
		SNew(STextBlock)
		.Text_Lambda([this]() { return GetHintText(); })
		.Font(UiFont(TEXT("Regular"), 9))
		.ColorAndOpacity(TextDim * 0.9f)
		.AutoWrapText(true)
	];

	// ---------- 顶部标题 ----------
	TSharedRef<SWidget> Brand = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("P O R S C H E   P A N A M E R A")))
			.Font(UiFont(TEXT("Light"), 15))
			.ColorAndOpacity(TextMain)
		]
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 5.0f, 0.0f, 0.0f)
		[
			SAssignNew(StatusBlock, STextBlock)
			.Font(UiFont(TEXT("Regular"), 10))
			.ColorAndOpacity(TextDim)
		];

	// ---------- 右上机位 ----------
	TSharedRef<SHorizontalBox> ViewRow = SNew(SHorizontalBox);
	auto AddView = [&](const FText& Label, int32 Index)
	{
		ViewRow->AddSlot().AutoWidth().Padding(3.0f, 0.0f)
		[
			MakeButton(Label,
				FSimpleDelegate::CreateLambda([PC, Index]() { if (auto* C = PC()) C->ApplyView(Index); }),
				Active([PC, Index]() { auto* C = PC(); return C && C->GetView() == Index; }))
		];
	};
	AddView(FText::FromString(TEXT("整车")), 0);
	AddView(FText::FromString(TEXT("侧面")), 1);
	AddView(FText::FromString(TEXT("尾部")), 2);
	AddView(FText::FromString(TEXT("尾翼")), 3);
	AddView(FText::FromString(TEXT("低角")), 4);
	AddView(FText::FromString(TEXT("俯视")), 5);

	// ---------- 底部灯光 / 车身 ----------
	TSharedRef<SHorizontalBox> LightRow = SNew(SHorizontalBox);
	auto AddLight = [&](const FText& Label, TFunction<void()> Click, TFunction<bool()> IsOn)
	{
		LightRow->AddSlot().AutoWidth().Padding(3.0f, 0.0f)
		[
			MakeButton(Label, FSimpleDelegate::CreateLambda(MoveTemp(Click)), Active(MoveTemp(IsOn)))
		];
	};
	AddLight(FText::FromString(TEXT("大灯")), [PC]() { if (auto* C = PC()) C->OnHeadlights(); }, [PC]() { auto* C = PC(); return C && C->IsHeadlightsOn(); });
	AddLight(FText::FromString(TEXT("左转向")), [PC]() { if (auto* C = PC()) C->OnTurnLeft(); }, [PC]() { auto* C = PC(); return C && C->GetTurnMode() == ETurnMode::Left; });
	AddLight(FText::FromString(TEXT("双闪")), [PC]() { if (auto* C = PC()) C->OnHazard(); }, [PC]() { auto* C = PC(); return C && C->GetTurnMode() == ETurnMode::Hazard; });
	AddLight(FText::FromString(TEXT("右转向")), [PC]() { if (auto* C = PC()) C->OnTurnRight(); }, [PC]() { auto* C = PC(); return C && C->GetTurnMode() == ETurnMode::Right; });
	AddLight(FText::FromString(TEXT("刹车")), [PC]() { if (auto* C = PC()) C->OnBrake(); }, [PC]() { auto* C = PC(); return C && C->IsBraking(); });

	TSharedRef<SHorizontalBox> BodyRow = SNew(SHorizontalBox);
	auto AddBody = [&](const FText& Label, TFunction<void()> Click, TFunction<bool()> IsOn)
	{
		BodyRow->AddSlot().AutoWidth().Padding(3.0f, 0.0f)
		[
			MakeButton(Label, FSimpleDelegate::CreateLambda(MoveTemp(Click)), Active(MoveTemp(IsOn)))
		];
	};
	AddBody(FText::FromString(TEXT("左前门")), [PC]() { if (auto* C = PC()) C->OnDoor(0); }, [PC]() { auto* C = PC(); return C && C->IsDoorOpen(0); });
	AddBody(FText::FromString(TEXT("右前门")), [PC]() { if (auto* C = PC()) C->OnDoor(1); }, [PC]() { auto* C = PC(); return C && C->IsDoorOpen(1); });
	AddBody(FText::FromString(TEXT("左后门")), [PC]() { if (auto* C = PC()) C->OnDoor(2); }, [PC]() { auto* C = PC(); return C && C->IsDoorOpen(2); });
	AddBody(FText::FromString(TEXT("右后门")), [PC]() { if (auto* C = PC()) C->OnDoor(3); }, [PC]() { auto* C = PC(); return C && C->IsDoorOpen(3); });
	AddBody(FText::FromString(TEXT("尾门")), [PC]() { if (auto* C = PC()) C->OnHatch(); }, [PC]() { auto* C = PC(); return C && C->IsHatchOpen(); });
	AddBody(FText::FromString(TEXT("尾翼")), [PC]() { if (auto* C = PC()) C->OnSpoiler(); }, [PC]() { auto* C = PC(); return C && C->IsSpoilerUp(); });

	// ---------- 组装 ----------
	ChildSlot
	[
		SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)

		// 左侧测试面板
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(46.0f, 104.0f, 0.0f, 0.0f))
		[
			SNew(SBox)
			.WidthOverride(342.0f)
			.Visibility_Lambda([this]() { return GetShowcaseVisibility(); })
			[
				SNew(SGlowPanel)
				.Padding(FMargin(22.0f, 20.0f, 22.0f, 18.0f))
				[
					TestList
				]
			]
		]

		// 左侧测试中面板
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(46.0f, 104.0f, 0.0f, 0.0f))
		[
			SNew(SBox)
			.WidthOverride(342.0f)
			.Visibility_Lambda([this]() { return GetTestVisibility(); })
			[
				SNew(SGlowPanel)
				.Padding(FMargin(22.0f, 20.0f, 22.0f, 18.0f))
				[
					RunPanel
				]
			]
		]

		// 左上品牌
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(44.0f, 30.0f))
		[
			Brand
		]

		// 右上机位
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(FMargin(44.0f, 28.0f))
		[
			SNew(SBox).Visibility_Lambda([this]() { return GetShowcaseVisibility(); })
			[
				ViewRow
			]
		]

		// 底部灯光 / 车身
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.0f, 0.0f, 0.0f, 30.0f))
		[
			SNew(SBox).Visibility_Lambda([this]() { return GetShowcaseVisibility(); })
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 3.0f)
				[
					LightRow
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 3.0f)
				[
					BodyRow
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 10.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("鼠标左键拖拽旋转　滚轮缩放　WASD / 方向键转视角　1-6 切换机位　N 昼夜")))
					.Font(UiFont(TEXT("Regular"), 9))
					.ColorAndOpacity(FLinearColor(0.38f, 0.46f, 0.58f, 1.0f))
				]
			]
		]

		// 测试中：底部提示
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.0f, 0.0f, 0.0f, 26.0f))
		[
			SNew(SBox).Visibility_Lambda([this]() { return GetTestVisibility(); })
			[
				SNew(STextBlock)
				.Text_Lambda([this]() { return GetHintText(); })
				.Font(UiFont(TEXT("Regular"), 10))
				.ColorAndOpacity(FLinearColor(0.55f, 0.66f, 0.82f, 1.0f))
			]
		]

		// 结算条
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(FMargin(0.0f, 0.0f, 0.0f, 0.0f))
		[
			SAssignNew(ResultBox, SBox)
			.WidthOverride(680.0f)
			.Visibility_Lambda([this]() { return GetResultVisibility(); })
			[
				SNew(SOverlay)

				// 面板底色
				+ SOverlay::Slot()
				[
					SNew(SBorder)
					.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.006f, 0.016f, 0.030f, 0.96f))
					.Padding(FMargin(30.0f, 20.0f))
					[
						SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SAssignNew(ResultTitle, STextBlock)
						.Text(FText::FromString(TEXT("R E S U L T")))
						.Font(UiFont(TEXT("Light"), 10))
						.ColorAndOpacity(Accent)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 8.0f, 0.0f, 6.0f)
					[
						SNew(STextBlock)
						.Text_Lambda([this]() { return GetResultText(); })
						.Font(UiFont(TEXT("Light"), 24))
						.ColorAndOpacity(TextMain)
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock)
						.Text(FText::FromString(TEXT("R 重新开始      O 返回展台")))
						.Font(UiFont(TEXT("Regular"), 9))
						.ColorAndOpacity(TextDim)
					]
				]
			]

			// 动效层：光晕 / 涟漪 / 呼吸描边 / 扫光 / 频谱 / 粒子，与面板同槽位、同尺寸
			+ SOverlay::Slot()
			[
				SNew(SResultFx)
				.FxTime_Lambda([this]() { return ResultFxTime; })
			]
			]
		]
	];
}

TSharedRef<SWidget> SShowcaseUI::MakeButton(const FText& Label, FSimpleDelegate OnClick, TAttribute<bool> Active)
{
	return SNew(SShowcaseButton)
		.Label(Label)
		.Active(Active)
		.OnClicked(OnClick);
}

TSharedRef<SWidget> SShowcaseUI::MakeNavRow(const FText& Index, const FText& Title, const FText& Sub, FSimpleDelegate OnClick, TFunction<bool()> Active)
{
	return SNew(SNavRow)
		.IndexText(Index)
		.Title(Title)
		.Subtitle(Sub)
		.Active(TAttribute<bool>::CreateLambda(MoveTemp(Active)))
		.OnClicked(OnClick);
}

FText SShowcaseUI::GetStatusText() const
{
	if (auto* PC = WeakPC.Get())
	{
		return PC->GetStatusText();
	}
	return FText::GetEmpty();
}

FText SShowcaseUI::GetSpeedText() const
{
	if (auto* PC = WeakPC.Get())
	{
		return PC->GetSpeedText();
	}
	return FText::FromString(TEXT("000"));
}

FText SShowcaseUI::GetMetricText() const
{
	if (auto* PC = WeakPC.Get())
	{
		return PC->GetMetricText();
	}
	return FText::GetEmpty();
}

FText SShowcaseUI::GetResultText() const
{
	if (auto* PC = WeakPC.Get())
	{
		return PC->GetResultText();
	}
	return FText::GetEmpty();
}

FText SShowcaseUI::GetHintText() const
{
	if (auto* PC = WeakPC.Get())
	{
		return PC->GetHintText();
	}
	return FText::GetEmpty();
}

FText SShowcaseUI::GetTestCN() const
{
	if (auto* PC = WeakPC.Get())
	{
		return PC->GetTestTitleCN();
	}
	return FText::GetEmpty();
}

FText SShowcaseUI::GetTestEN() const
{
	if (auto* PC = WeakPC.Get())
	{
		return PC->GetTestTitleEN();
	}
	return FText::GetEmpty();
}

EVisibility SShowcaseUI::GetShowcaseVisibility() const
{
	if (auto* PC = WeakPC.Get())
	{
		return PC->IsInTest() ? EVisibility::Collapsed : EVisibility::Visible;
	}
	return EVisibility::Visible;
}

EVisibility SShowcaseUI::GetTestVisibility() const
{
	if (auto* PC = WeakPC.Get())
	{
		return (PC->IsInTest() && !PC->IsShowingResult()) ? EVisibility::Visible : EVisibility::Collapsed;
	}
	return EVisibility::Collapsed;
}

EVisibility SShowcaseUI::GetResultVisibility() const
{
	if (auto* PC = WeakPC.Get())
	{
		return (PC->IsInTest() && PC->IsShowingResult()) ? EVisibility::Visible : EVisibility::Collapsed;
	}
	return EVisibility::Collapsed;
}

void SResultFx::Construct(const FArguments& InArgs)
{
	FxTime = InArgs._FxTime;

	FRandomStream Rnd(20261206);

	// 46 颗面板内部微尘：各自频率闪烁 + 缓慢上升
	for (int32 i = 0; i < 46; ++i)
	{
		FSpark S;
		const float EdgeBias = Rnd.FRandRange(0.0f, 1.0f);

		float Y = Rnd.FRandRange(0.03f, 0.97f);
		if (EdgeBias < 0.34f)
		{
			Y = Rnd.FRandRange(0.02f, 0.16f);
		}
		else if (EdgeBias < 0.64f)
		{
			Y = Rnd.FRandRange(0.84f, 0.98f);
		}

		S.Pos = FVector2D(Rnd.FRandRange(0.02f, 0.98f), Y);
		S.RiseSpeed = Rnd.FRandRange(0.05f, 0.20f);
		S.Phase = Rnd.FRandRange(0.0f, 1.0f);
		S.Freq = Rnd.FRandRange(0.5f, 1.9f);
		S.Size = Rnd.FRandRange(1.6f, 3.2f);
		S.Alpha = Rnd.FRandRange(0.55f, 1.0f);
		Sparks.Add(S);
	}

	// 10 颗更亮的大星点：慢闪，闪到峰值时带十字光
	for (int32 i = 0; i < 10; ++i)
	{
		FSpark S;
		S.Pos = FVector2D(Rnd.FRandRange(0.05f, 0.95f), Rnd.FRandRange(0.08f, 0.92f));
		S.RiseSpeed = Rnd.FRandRange(0.012f, 0.05f);
		S.Phase = Rnd.FRandRange(0.0f, 1.0f);
		S.Freq = Rnd.FRandRange(0.22f, 0.55f);
		S.Size = Rnd.FRandRange(3.4f, 4.8f);
		S.Alpha = 1.0f;
		Sparks.Add(S);
	}

	Sparks.Reserve(Sparks.Num());
}

FVector2D SResultFx::ComputeDesiredSize(float) const
{
	// 尺寸完全由同槽位的面板决定，自己不要撑开布局
	return FVector2D(1.0f, 1.0f);
}

int32 SResultFx::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	if (Size.X < 20.0f || Size.Y < 10.0f)
	{
		return LayerId;
	}

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const float T = FxTime.Get();

	auto Box = [&](const FVector2D& P, const FVector2D& S, const FLinearColor& C)
	{
		if (S.X <= 0.0f || S.Y <= 0.0f || C.A <= 0.002f)
		{
			return;
		}
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
			AllottedGeometry.ToPaintGeometry(S, FSlateLayoutTransform(P)), White, ESlateDrawEffect::None, C);
	};

	auto Outline = [&](const FVector2D& P, const FVector2D& S, float Thick, const FLinearColor& C)
	{
		Box(FVector2D(P.X, P.Y), FVector2D(S.X, Thick), C);
		Box(FVector2D(P.X, P.Y + S.Y - Thick), FVector2D(S.X, Thick), C);
		Box(FVector2D(P.X, P.Y + Thick), FVector2D(Thick, S.Y - Thick * 2.0f), C);
		Box(FVector2D(P.X + S.X - Thick, P.Y + Thick), FVector2D(Thick, S.Y - Thick * 2.0f), C);
	};

	const FVector2D Origin(0.0f, 0.0f);

	// 1) 面板外：极轻的呼吸光晕（两层细线，不要明显的硬框）
	const float GlowPulse = 0.5f + 0.5f * FMath::Sin(T * 1.9f);
	Outline(FVector2D(-4.0f, -4.0f), FVector2D(Size.X + 8.0f, Size.Y + 8.0f), 1.0f, AccentAlpha(0.05f * GlowPulse));
	Outline(FVector2D(-9.0f, -9.0f), FVector2D(Size.X + 18.0f, Size.Y + 18.0f), 1.0f, AccentAlpha(0.028f * GlowPulse));
	// 3) 呼吸描边
	const float BorderPulse = 0.28f + 0.40f * (0.5f + 0.5f * FMath::Sin(T * 2.6f));
	Outline(Origin, Size, 1.0f, AccentAlpha(BorderPulse));

	// 4) 四角伸缩角标
	{
		const float Tick = 30.0f + 10.0f * (0.5f + 0.5f * FMath::Sin(T * 1.5f));
		const FLinearColor CT = AccentAlpha(0.9f);
		Box(Origin, FVector2D(Tick, 2.0f), CT);
		Box(Origin, FVector2D(2.0f, Tick * 0.55f), CT);
		Box(FVector2D(Size.X - Tick, Size.Y - 2.0f), FVector2D(Tick, 2.0f), CT);
		Box(FVector2D(Size.X - 2.0f, Size.Y - Tick * 0.55f), FVector2D(2.0f, Tick * 0.55f), CT);
	}

	// 5) 扫光：高斯光带自左向右，2.8s 一轮，前缘一根亮线（全部裁在面板内）
	{
		const float Cycle = 2.8f;
		const float Sweep = FMath::Fmod(T, Cycle) / Cycle;
		const float HeadX = -60.0f + (Size.X + 120.0f) * Sweep;
		const float FadeIn = FMath::Clamp(Sweep * 6.0f, 0.0f, 1.0f);
		const float FadeOut = FMath::Clamp((1.0f - Sweep) * 5.0f, 0.0f, 1.0f);
		const float Amp = FadeIn * FadeOut;

		const int32 Slices = 40;
		for (int32 i = 0; i < Slices; ++i)
		{
			const float Off = (i - (Slices - 1) * 0.5f) * 3.0f;
			const float W = FMath::Exp(-(Off * Off) / (2.0f * 20.0f * 20.0f));
			float X0 = HeadX + Off;
			float X1 = X0 + 3.0f;
			X0 = FMath::Max(X0, 1.0f);
			X1 = FMath::Min(X1, Size.X - 1.0f);
			if (X1 <= X0)
			{
				continue;
			}
			Box(FVector2D(X0, 1.0f), FVector2D(X1 - X0, Size.Y - 2.0f),
				FLinearColor(0.55f, 0.80f, 1.0f, W * 0.17f * Amp));
		}

		const float LineX = HeadX + 40.0f;
		if (LineX > 1.0f && LineX < Size.X - 2.0f)
		{
			Box(FVector2D(LineX, 1.0f), FVector2D(1.0f, Size.Y - 2.0f),
				FLinearColor(0.85f, 0.96f, 1.0f, 0.55f * Amp));
		}
	}
	// 6) 顶部一条沿边游走的高光段，制造“仪表在跑”的感觉
	{
		const float Cycle = 3.4f;
		const float P0 = FMath::Fmod(T, Cycle) / Cycle;
		const float Smooth = P0 * P0 * (3.0f - 2.0f * P0);
		const float SegW = 90.0f;
		const float X = -SegW + (Size.X + SegW * 2.0f) * Smooth;
		const float Edge = FMath::Clamp(1.0f - FMath::Abs(P0 - 0.5f) * 2.0f, 0.0f, 1.0f);

		const int32 Steps = 18;
		for (int32 i = 0; i < Steps; ++i)
		{
			const float T0 = float(i) / float(Steps);
			const float T1 = float(i + 1) / float(Steps);
			const float W = FMath::Sin(T0 * 3.14159f);
			float X0 = FMath::Max(X + SegW * T0, 1.0f);
			float X1 = FMath::Min(X + SegW * T1, Size.X - 1.0f);
			if (X1 <= X0)
			{
				continue;
			}
			Box(FVector2D(X0, 0.0f), FVector2D(X1 - X0, 1.5f),
				FLinearColor(0.62f, 0.88f, 1.0f, W * 0.55f * Edge));
		}
	}

	// 7) 底部频谱小柱：2px 细柱各自起伏，呼应参考 UI 的声波语言
	{
		const int32 Bars = 30;
		const float Pitch = Size.X / float(Bars);
		const float BaseY = Size.Y - 8.0f;
		for (int32 i = 0; i < Bars; ++i)
		{
			const float Ph = T * (1.6f + 0.9f * FMath::Frac(i * 0.37f)) + i * 0.55f;
			const float V = FMath::Abs(FMath::Sin(Ph));
			const float Hgt = 1.5f + 6.5f * V * V;
			Box(FVector2D(Pitch * i + Pitch * 0.35f, BaseY - Hgt), FVector2D(2.0f, Hgt),
				AccentAlpha(0.10f + 0.32f * V));
		}
	}

	// 8) 粒子：上升 + 闪烁（三次方让亮点更“点状”），峰值时加十字星芒
	for (const FSpark& S : Sparks)
	{
		const float Tw0 = 0.5f + 0.5f * FMath::Sin((T * S.Freq + S.Phase) * 6.28318f);
		const float Tw = Tw0 * Tw0 * Tw0;
		const float Bright = Tw * S.Alpha;
		if (Bright < 0.02f)
		{
			continue;
		}

		float Y01 = S.Pos.Y - T * S.RiseSpeed;
		Y01 -= FMath::FloorToFloat(Y01);
		const float X01 = S.Pos.X + FMath::Sin((T * 0.7f + S.Phase) * 6.28318f) * 0.006f;

		const FVector2D P(X01 * Size.X, Y01 * Size.Y);
		const float Sz = S.Size * (0.55f + 0.75f * Tw);

		Box(P - FVector2D(Sz * 1.6f, Sz * 1.6f), FVector2D(Sz * 3.2f, Sz * 3.2f),
			FLinearColor(0.50f, 0.78f, 1.0f, Bright * 0.18f));

		if (Bright > 0.5f)
		{
			const float Ray = Sz * 2.4f;
			const float RA = (Bright - 0.5f) * 0.6f;
			Box(P - FVector2D(Ray, 0.5f), FVector2D(Ray * 2.0f, 1.0f), FLinearColor(0.85f, 0.95f, 1.0f, RA));
			Box(P - FVector2D(0.5f, Ray), FVector2D(1.0f, Ray * 2.0f), FLinearColor(0.85f, 0.95f, 1.0f, RA));
		}

		Box(P - FVector2D(Sz * 0.5f, Sz * 0.5f), FVector2D(Sz, Sz), FLinearColor(0.88f, 0.97f, 1.0f, Bright));
	}

	return LayerId + 1;
}
void SShowcaseUI::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	if (StatusBlock.IsValid())
	{
		StatusBlock->SetText(GetStatusText());
	}

	// 结算面板动效：淡入 + 轻微上浮 + 从 96.5% 放大到 100%，0.32s ease-out
	if (ResultBox.IsValid())
	{
		bool bShowing = false;
		if (auto* PC = WeakPC.Get())
		{
			bShowing = PC->IsInTest() && PC->IsShowingResult();
		}

		if (bShowing)
		{
			if (ResultAnim <= 0.0f)
			{
				ResultFxTime = 0.0f;   // 每次弹出重新开始扫光/涟漪/粒子相位
			}
			ResultAnim = FMath::Min(1.0f, ResultAnim + InDeltaTime / 0.32f);
			ResultFxTime += InDeltaTime;
		}
		else
		{
			ResultAnim = 0.0f;
			ResultFxTime = 0.0f;
		}

		// 标题字做呼吸，跟着边框一起亮
		if (ResultTitle.IsValid())
		{
			const float TitlePulse = 0.55f + 0.45f * (0.5f + 0.5f * FMath::Sin(ResultFxTime * 2.6f));
			ResultTitle->SetColorAndOpacity(AccentAlpha(TitlePulse));
		}

		const float Eased = 1.0f - FMath::Pow(1.0f - ResultAnim, 3.0f);
		ResultBox->SetRenderOpacity(Eased);

		const float Scale = FMath::Lerp(0.965f, 1.0f, Eased);
		const float SlideY = FMath::Lerp(26.0f, 0.0f, Eased);
		ResultBox->SetRenderTransform(FSlateRenderTransform(FScale2D(Scale, Scale), FVector2D(0.0f, SlideY)));
	}

	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 SShowcaseUI::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// 屏幕四角的细线装饰
	const FVector2D Size = AllottedGeometry.GetLocalSize();
	const float Len = 46.0f;
	const FLinearColor Line(0.30f, 0.62f, 1.0f, 0.22f);

	auto LineBox = [&](const FVector2D& Pos, const FVector2D& Extent)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId,
			AllottedGeometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Pos)), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Line);
	};

	LineBox(FVector2D(28.0f, 28.0f), FVector2D(Len, 1.0f));
	LineBox(FVector2D(28.0f, 28.0f), FVector2D(1.0f, Len));
	LineBox(FVector2D(Size.X - 28.0f - Len, 28.0f), FVector2D(Len, 1.0f));
	LineBox(FVector2D(Size.X - 29.0f, 28.0f), FVector2D(1.0f, Len));
	LineBox(FVector2D(28.0f, Size.Y - 29.0f), FVector2D(Len, 1.0f));
	LineBox(FVector2D(28.0f, Size.Y - 28.0f - Len), FVector2D(1.0f, Len));
	LineBox(FVector2D(Size.X - 28.0f - Len, Size.Y - 29.0f), FVector2D(Len, 1.0f));
	LineBox(FVector2D(Size.X - 29.0f, Size.Y - 28.0f - Len), FVector2D(1.0f, Len));

	// 结算面板动效由独立的 SResultFx 图层绘制，这里只画屏幕四角装饰
	const int32 ChildLayer = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId + 1, InWidgetStyle, bParentEnabled);
	return ChildLayer + 1;
}

