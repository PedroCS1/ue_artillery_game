#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "MenuStyle.generated.h"

class UBorder;
class UTextBlock;
class UWidgetTree;

/** Colours and parts shared by every menu screen, so they all look the same. */
namespace MenuStyle
{
	const FLinearColor Background(0.008f, 0.014f, 0.03f, 0.92f);
	const FLinearColor Panel(0.022f, 0.036f, 0.07f, 0.95f);
	const FLinearColor Accent(1.0f, 0.62f, 0.05f);
	const FLinearColor Red(0.75f, 0.06f, 0.05f);
	const FLinearColor Blue(0.04f, 0.25f, 0.85f);
	const FLinearColor Good(0.15f, 0.7f, 0.2f);
	const FLinearColor Muted(0.4f, 0.46f, 0.56f);

	UTextBlock* MakeText(UWidgetTree& Tree, const FText& Text, int32 Size, const FLinearColor& Color = FLinearColor::White, bool bBold = false);
	UBorder* MakePanel(UWidgetTree& Tree, const FLinearColor& Color, const FMargin& Padding);
	FSlateBrush MakeBrush(const FLinearColor& Color);
}

DECLARE_MULTICAST_DELEGATE(FOnMenuButtonPressed);

/** A button with a label. */
UCLASS()
class UMenuButton : public UButton
{
	GENERATED_BODY()

public:
	/** Set the size once, right after creating the button. */
	static UMenuButton* Make(UWidgetTree& Tree, const FText& Text, int32 TextSize = 20);

	void SetLabel(const FText& Text);

	/** Yellow with dark text: the main action, or the chosen entry of a list. */
	void SetHighlighted(bool bNewHighlighted);

	FOnMenuButtonPressed OnPressedNative;

private:
	void ApplyStyle();

	UFUNCTION()
	void HandleClicked();

	UPROPERTY()
	TObjectPtr<UTextBlock> Label;

	bool bHighlighted = false;
};
