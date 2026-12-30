#include "MenuStyle.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"

void UMenuButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	NormalButton->OnClicked.AddDynamic(this, &ThisClass::HandleClicked);
	SelectedButton->OnClicked.AddDynamic(this, &ThisClass::HandleClicked);
}

void UMenuButton::NativePreConstruct()
{
	Super::NativePreConstruct();
	SetLabel(Caption);
	States->SetActiveWidget(bHighlighted ? SelectedButton : NormalButton);
	// Scale the type before layout so captions stay sharp and the button sizes to its text.
	const auto Resize = [this](UTextBlock* Label, TOptional<float>& OriginalSize)
	{
		FSlateFontInfo Font = Label->GetFont();
		if (!OriginalSize.IsSet())
		{
			OriginalSize = Font.Size;
		}
		Font.Size = OriginalSize.GetValue() * LabelScale;
		Label->SetFont(Font);
	};
	Resize(NormalLabel, NormalSize);
	Resize(SelectedLabel, SelectedSize);
}

void UMenuButton::SetLabel(const FText& Text)
{
	Caption = Text;
	NormalLabel->SetText(Text);
	SelectedLabel->SetText(Text);
}

void UMenuButton::SetHighlighted(bool bNewHighlighted)
{
	if (bHighlighted != bNewHighlighted)
	{
		bHighlighted = bNewHighlighted;
		States->SetActiveWidget(bHighlighted ? SelectedButton : NormalButton);
	}
}

void UMenuButton::HandleClicked()
{
	OnPressedNative.Broadcast();
}
