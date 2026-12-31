#include "InventoryButton.h"

#include "ArtilleryPlayerState.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "TankPawn.h"
#include "WeaponComponent.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	// Draw in a 64-unit square so the pictograms scale with the HUD's DPI.
	class SItemIcon : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SItemIcon) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, EShotItem InItem)
		{
			Item = InItem;
			SetVisibility(EVisibility::HitTestInvisible);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(64, 64); }

		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool) const override
		{
			const FLinearColor Steel(0.83f, 0.89f, 0.92f);
			const FLinearColor Brass(1.0f, 0.57f, 0.12f);
			const FLinearColor Shadow(0.12f, 0.16f, 0.19f);
			const auto Stroke = [&](TArray<FVector2D> Points, float Width, FLinearColor Color)
			{
				const auto* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
				for (int32 Index = 1; Index < Points.Num(); ++Index)
				{
					const FVector2D A = Points[Index - 1].GetRotated(35.0);
					const FVector2D B = Points[Index].GetRotated(35.0);
					const FVector2f Size(Width, FVector2D::Distance(A, B) + 0.6f);
					const FVector2f Offset = (FVector2f(Geometry.GetLocalSize()) + FVector2f(A + B) - Size) * 0.5f;
					const float Angle = FMath::Atan2(A.X - B.X, B.Y - A.Y);
					const auto Box = Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Offset),
						FSlateRenderTransform(FQuat2D(Angle)));
					FSlateDrawElement::MakeBox(Out, ++Layer, Box, Brush, ESlateDrawEffect::None,
						Color * Style.GetColorAndOpacityTint());
				}
			};

			if (Item == EShotItem::Dual)
			{
				for (double X : { -8.0, 8.0 })
				{
					Stroke({{X,-10}, {X,12}}, 11, Steel);
					Stroke({{X,-16}, {X,-10}}, 5, Brass);
					Stroke({{X,-13}, {X,-9}}, 8, Brass);
					Stroke({{X,-10}, {X,-7}}, 11, Brass);
					Stroke({{X,6}, {X,8}}, 11, Shadow);
					Stroke({{X,12}, {X,16}}, 13, Brass);
				}
			}
			else
			{
				Stroke({{0,-10}, {0,8}}, 5, Brass);
				Stroke({{0,-8}, {-6,-14}, {-6,-19}, {6,-19}, {6,-14}, {0,-8}}, 3, Steel);
				Stroke({{0,4}, {0,13}}, 20, Steel);
				Stroke({{0,13}, {0,16}}, 17, Steel);
				Stroke({{0,16}, {0,19}}, 11, Steel);
				Stroke({{0,19}, {0,21}}, 5, Steel);
				Stroke({{0,4}, {0,14}}, 3, Shadow);
			}
			return Layer;
		}

	private:
		EShotItem Item{};
	};

	FButtonStyle ItemStyle(bool bSelected)
	{
		const FLinearColor Gold(1.0f, 0.64f, 0.09f);
		const FLinearColor Fill = bSelected ? FLinearColor(0.22f, 0.11f, 0.015f) : FLinearColor(0.022f, 0.031f, 0.04f);
		const FSlateRoundedBoxBrush Base(Fill, 7.0f, bSelected ? Gold : FLinearColor(0.24f, 0.28f, 0.3f), bSelected ? 3.0f : 1.0f);
		FButtonStyle Style;
		Style.SetNormal(Base).SetDisabled(Base)
			.SetHovered(FSlateRoundedBoxBrush(Fill * 1.45f, 7.0f, bSelected ? Gold : FLinearColor::White, 2.0f))
			.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.32f, 0.17f, 0.02f), 7.0f, Gold, 3.0f))
			.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0));
		return Style;
	}
}

UInventoryButton::UInventoryButton(const FObjectInitializer& Init) : Super(Init)
{
	InitIsFocusable(false);
}

void UInventoryButton::Setup(EShotItem InItem)
{
	Item = InItem;
	SetCursor(EMouseCursor::Hand);
	SetStyle(ItemStyle(false));
	SetToolTipText(Item == EShotItem::Dual
		? NSLOCTEXT("CombatHUD", "DualHint", "Dual - Fire two shells in succession at the same spot")
		: NSLOCTEXT("CombatHUD", "SpadeHint", "Spade - Dig a wider, deeper crater"));
	OnClicked.AddDynamic(this, &UInventoryButton::SelectItem);
}

TSharedRef<SWidget> UInventoryButton::RebuildWidget()
{
	TSharedRef<SWidget> Widget = Super::RebuildWidget();
	MyButton->SetContent(
		SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SItemIcon, Item)]
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(4)
		[
			SAssignNew(Quantity, STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
			.ShadowOffset(FVector2D(1, 1)).ShadowColorAndOpacity(FLinearColor::Black)
			.Visibility(EVisibility::HitTestInvisible)
		]);
	if (LastCount > 1)
	{
		Quantity->SetText(FText::AsNumber(LastCount));
	}
	return Widget;
}

void UInventoryButton::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	Quantity.Reset();
}

void UInventoryButton::UpdateItem(int32 Count, bool bCanSelect, bool bSelected)
{
	if (LastCount != Count)
	{
		LastCount = Count;
		SetVisibility(Count > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (Quantity)
		{
			Quantity->SetText(Count > 1 ? FText::AsNumber(Count) : FText::GetEmpty());
		}
	}
	if (bHighlighted != bSelected)
	{
		bHighlighted = bSelected;
		SetStyle(ItemStyle(bSelected));
	}
	SetIsEnabled(bCanSelect && Count > 0);
	SetRenderOpacity(bCanSelect || bSelected ? 1.0f : 0.55f);
}

void UInventoryButton::SelectItem()
{
	auto* Controller = GetOwningPlayer();
	if (auto* Tank = Controller ? Cast<ATankPawn>(Controller->GetPawn()) : nullptr)
	{
		Tank->GetWeapon()->ToggleItem(Item);
	}
}
