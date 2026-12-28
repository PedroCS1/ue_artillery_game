#include "MenuStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"

FSlateBrush MenuStyle::MakeBrush(const FLinearColor& Color)
{
	return FSlateRoundedBoxBrush(Color, 6.0f);
}

UTextBlock* MenuStyle::MakeText(UWidgetTree& Tree, const FText& Text, int32 Size, const FLinearColor& Color, bool bBold)
{
	UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
	Block->SetText(Text);
	Block->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	Block->SetColorAndOpacity(Color);
	return Block;
}

UBorder* MenuStyle::MakePanel(UWidgetTree& Tree, const FLinearColor& Color, const FMargin& Padding)
{
	UBorder* Border = Tree.ConstructWidget<UBorder>();
	Border->SetBrush(MakeBrush(Color));
	Border->SetPadding(Padding);
	return Border;
}

UMenuButton* UMenuButton::Make(UWidgetTree& Tree, const FText& Text, int32 TextSize)
{
	UMenuButton* Button = Tree.ConstructWidget<UMenuButton>();
	Button->Label = MenuStyle::MakeText(Tree, Text, TextSize, FLinearColor::White, true);
	UButtonSlot* LabelSlot = CastChecked<UButtonSlot>(Button->AddChild(Button->Label));
	LabelSlot->SetPadding(FMargin(TextSize * 0.9f, TextSize * 0.45f));
	Button->OnClicked.AddDynamic(Button, &UMenuButton::HandleClicked);
	Button->ApplyStyle();
	return Button;
}

void UMenuButton::SetLabel(const FText& Text)
{
	Label->SetText(Text);
}

void UMenuButton::SetHighlighted(bool bNewHighlighted)
{
	if (bHighlighted != bNewHighlighted)
	{
		bHighlighted = bNewHighlighted;
		ApplyStyle();
	}
}

void UMenuButton::ApplyStyle()
{
	const FLinearColor Normal = bHighlighted ? MenuStyle::Accent : FLinearColor(0.06f, 0.09f, 0.16f);
	const FLinearColor Hovered = bHighlighted ? FLinearColor(1.0f, 0.75f, 0.25f) : FLinearColor(0.11f, 0.17f, 0.3f);
	const FLinearColor Pressed = bHighlighted ? FLinearColor(0.7f, 0.42f, 0.03f) : FLinearColor(0.03f, 0.05f, 0.09f);
	// A list entry a player cannot change still has to show which one is chosen.
	const FLinearColor Disabled = bHighlighted ? FLinearColor(0.45f, 0.29f, 0.04f) : FLinearColor(0.025f, 0.035f, 0.06f);

	FButtonStyle Style;
	Style.SetNormal(MenuStyle::MakeBrush(Normal));
	Style.SetHovered(MenuStyle::MakeBrush(Hovered));
	Style.SetPressed(MenuStyle::MakeBrush(Pressed));
	Style.SetDisabled(MenuStyle::MakeBrush(Disabled));
	SetStyle(Style);
	Label->SetColorAndOpacity(bHighlighted ? FLinearColor(0.01f, 0.01f, 0.02f) : FLinearColor::White);
}

void UMenuButton::HandleClicked()
{
	OnPressedNative.Broadcast();
}
