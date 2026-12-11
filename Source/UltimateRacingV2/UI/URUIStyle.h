// Ultimate Racing V2 - shared look of all menus (original design: dark glass panels, orange accent).

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"

namespace URUI
{
	// ---- palette ----
	inline FLinearColor Accent()      { return FLinearColor(1.0f, 0.36f, 0.05f, 1.0f); }
	inline FLinearColor AccentDim()   { return FLinearColor(0.55f, 0.18f, 0.03f, 1.0f); }
	inline FLinearColor PanelColor()  { return FLinearColor(0.012f, 0.014f, 0.02f, 0.86f); }
	inline FLinearColor RowColor()    { return FLinearColor(0.04f, 0.045f, 0.06f, 0.9f); }
	inline FLinearColor TextColor()   { return FLinearColor(0.92f, 0.93f, 0.95f, 1.0f); }
	inline FLinearColor MutedText()   { return FLinearColor(0.55f, 0.58f, 0.64f, 1.0f); }
	inline FLinearColor Good()        { return FLinearColor(0.25f, 0.85f, 0.4f, 1.0f); }
	inline FLinearColor Bad()         { return FLinearColor(0.95f, 0.25f, 0.2f, 1.0f); }
	inline FLinearColor Gold()        { return FLinearColor(1.0f, 0.78f, 0.15f, 1.0f); }

	// ---- fonts ----
	inline FSlateFontInfo Font(int32 Size, const FName Weight = TEXT("Regular")) { return FCoreStyle::GetDefaultFontStyle(Weight, Size); }
	inline FSlateFontInfo Title(int32 Size = 54) { return Font(Size, TEXT("Bold")); }

	// ---- brushes (static: Slate keeps pointers to them) ----
	inline const FSlateBrush* Panel()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 10.0f);
		return &Brush;
	}
	inline const FSlateBrush* Solid()
	{
		static const FSlateColorBrush Brush(FLinearColor::White);
		return &Brush;
	}

	inline const FButtonStyle& ButtonStyle()
	{
		static const FButtonStyle Style = []()
		{
			FButtonStyle S;
			S.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.06f, 0.065f, 0.085f, 0.92f), 6.0f));
			S.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.85f, 0.3f, 0.04f, 0.95f), 6.0f));
			S.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.6f, 0.2f, 0.02f, 1.0f), 6.0f));
			S.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.04f, 0.04f, 0.05f, 0.6f), 6.0f));
			S.SetNormalPadding(FMargin(0));
			S.SetPressedPadding(FMargin(0));
			return S;
		}();
		return Style;
	}

	/**
	 *  Standard menu button. The left accent bar lights up when the button has keyboard/gamepad focus
	 *  so controller navigation is always visible.
	 */
	inline TSharedRef<SWidget> MakeButton(TAttribute<FText> Label, FOnClicked OnClicked, TAttribute<bool> Enabled = true, int32 FontSize = 22, float MinWidth = 0.0f, TSharedPtr<SButton>* OutButton = nullptr)
	{
		TSharedPtr<SButton> Button;
		TSharedRef<SWidget> Widget =
			SNew(SBox)
			.MinDesiredWidth(MinWidth)
			[
				SAssignNew(Button, SButton)
				.ButtonStyle(&ButtonStyle())
				.IsEnabled(Enabled)
				.OnClicked(OnClicked)
				.IsFocusable(true)
				.ContentPadding(FMargin(0))
			];

		TWeakPtr<SButton> WeakButton = Button;
		Button->SetContent(
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()
			[
				SNew(SBox).WidthOverride(5.0f)
				[
					SNew(SBorder)
					.BorderImage(Solid())
					.BorderBackgroundColor_Lambda([WeakButton]()
					{
						const TSharedPtr<SButton> Pinned = WeakButton.Pin();
						return Pinned.IsValid() && Pinned->HasKeyboardFocus() ? FSlateColor(Accent()) : FSlateColor(FLinearColor::Transparent);
					})
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(FMargin(18, 10, 22, 10)).VAlign(VAlign_Center)
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(Font(FontSize, TEXT("Bold")))
				.ColorAndOpacity_Lambda([Enabled]() { return Enabled.Get() ? FSlateColor(TextColor()) : FSlateColor(MutedText()); })
			]);
		if (OutButton)
		{
			*OutButton = Button;
		}
		return Widget;
	}

	/** Dark rounded panel */
	inline TSharedRef<SBorder> MakePanel(TSharedRef<SWidget> Content, FMargin Padding = FMargin(28))
	{
		return SNew(SBorder)
			.BorderImage(Panel())
			.BorderBackgroundColor(PanelColor())
			.Padding(Padding)
			[
				Content
			];
	}

	/** Horizontal 0..10 rating bar */
	inline TSharedRef<SWidget> MakeStatBar(const FText& Label, TAttribute<float> Rating10)
	{
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(150.0f)
				[
					SNew(STextBlock).Text(Label).Font(Font(15)).ColorAndOpacity(MutedText())
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SBox).HeightOverride(10.0f)
				[
					SNew(SOverlay)
					+ SOverlay::Slot()
					[
						SNew(SBorder).BorderImage(Solid()).BorderBackgroundColor(FLinearColor(1, 1, 1, 0.08f))
					]
					+ SOverlay::Slot()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda([Rating10]() { return FMath::Clamp(Rating10.Get() / 10.0f, 0.02f, 1.0f); }))
						[
							SNew(SBorder).BorderImage(Solid()).BorderBackgroundColor(Accent())
						]
						+ SHorizontalBox::Slot().FillWidth(TAttribute<float>::CreateLambda([Rating10]() { return FMath::Clamp(1.0f - Rating10.Get() / 10.0f, 0.0f, 0.98f); }))
						[
							SNew(SSpacer)
						]
					]
				]
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(12, 0, 0, 0)
			[
				SNew(SBox).WidthOverride(36.0f)
				[
					SNew(STextBlock).Font(Font(15, TEXT("Bold"))).ColorAndOpacity(TextColor())
					.Text_Lambda([Rating10]() { return FText::AsNumber(FMath::RoundToInt(Rating10.Get() * 10.0f) / 10.0f); })
				]
			];
	}

	/**
	 *  Setting row:  Label        <  Value  >
	 *  OnStep(+1 / -1) changes the value; GetValue returns the text to show.
	 */
	inline TSharedRef<SWidget> MakeCycler(const FText& Label, TAttribute<FText> GetValue, TFunction<void(int32)> OnStep, bool bCompact = false)
	{
		auto Arrow = [OnStep, bCompact](const TCHAR* Glyph, int32 Dir)
		{
			return SNew(SButton)
				.ButtonStyle(&ButtonStyle())
				.ContentPadding(bCompact ? FMargin(10, 2) : FMargin(16, 4))
				.OnClicked_Lambda([OnStep, Dir]() { OnStep(Dir); return FReply::Handled(); })
				[
					SNew(STextBlock).Text(FText::FromString(Glyph)).Font(Font(20, TEXT("Bold"))).ColorAndOpacity(TextColor())
				];
		};

		// compact: small label above the arrows, for narrow columns
		if (bCompact)
		{
			return SNew(SBorder)
				.BorderImage(Panel())
				.BorderBackgroundColor(RowColor())
				.Padding(FMargin(10, 4))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(Label).Font(Font(12)).ColorAndOpacity(MutedText())
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ Arrow(TEXT("<"), -1) ]
						+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center).HAlign(HAlign_Center).Padding(6, 0)
						[
							SNew(STextBlock).Text(GetValue).Font(Font(16, TEXT("Bold"))).ColorAndOpacity(Accent())
						]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center) [ Arrow(TEXT(">"), 1) ]
					]
				];
		}

		return SNew(SBorder)
			.BorderImage(Panel())
			.BorderBackgroundColor(RowColor())
			.Padding(FMargin(16, 6))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(Label).Font(Font(18)).ColorAndOpacity(TextColor())
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Arrow(TEXT("<"), -1)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8, 0)
				[
					SNew(SBox).WidthOverride(260.0f).HAlign(HAlign_Center)
					[
						SNew(STextBlock).Text(GetValue).Font(Font(18, TEXT("Bold"))).ColorAndOpacity(Accent())
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					Arrow(TEXT(">"), 1)
				]
			];
	}

	inline FText Coins(int32 Amount)
	{
		return FText::Format(NSLOCTEXT("URUI", "CoinsFmt", "{0} COINS"), FText::AsNumber(Amount));
	}
}
