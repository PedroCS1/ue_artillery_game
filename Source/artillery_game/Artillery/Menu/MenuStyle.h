#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MenuStyle.generated.h"

class UButton;
class UTextBlock;
class UWidgetSwitcher;

DECLARE_MULTICAST_DELEGATE(FOnMenuButtonPressed);

/** Both visual states live in WBP_MenuButton. Instances supply their own caption. */
UCLASS(Abstract)
class UMenuButton : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Button", meta = (ExposeOnSpawn = true))
	FText Caption = NSLOCTEXT("Menu", "ButtonPreview", "BUTTON");

	UPROPERTY(EditAnywhere, Category = "Button", meta = (ClampMin = 0.1))
	float LabelScale = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Button")
	bool bHighlighted = false;

	void SetLabel(const FText& Text);
	void SetHighlighted(bool bNewHighlighted);
	FOnMenuButtonPressed OnPressedNative;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;

private:
	TOptional<float> NormalSize;
	TOptional<float> SelectedSize;

	UFUNCTION()
	void HandleClicked();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> States;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NormalButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> SelectedButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NormalLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> SelectedLabel;
};
