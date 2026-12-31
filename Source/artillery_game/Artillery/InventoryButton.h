#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "InventoryButton.generated.h"

enum class EShotItem : uint8;
class STextBlock;

/** One mouse-selectable type of ammunition, with a badge for extra copies. */
UCLASS()
class UInventoryButton : public UButton
{
	GENERATED_BODY()

public:
	UInventoryButton(const FObjectInitializer& Init);
	void Setup(EShotItem InItem);
	void UpdateItem(int32 Count, bool bCanSelect, bool bSelected);
	EShotItem GetItem() const { return Item; }

	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void SelectItem();

	EShotItem Item{};
	TSharedPtr<STextBlock> Quantity;
	int32 LastCount = INDEX_NONE;
	bool bHighlighted = false;
};
