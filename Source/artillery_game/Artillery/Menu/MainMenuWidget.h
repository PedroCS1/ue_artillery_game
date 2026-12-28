#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuWidget.generated.h"

class UEditableTextBox;
class UMenuButton;
class UTextBlock;
class UVerticalBox;
class UWidgetSwitcher;

/** The title screen, the screen to create or join a room, and the credits. */
UCLASS()
class UMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** In the order they are added to the switcher. */
	enum class EPage : int32 { Title, Play, Credits };

	void ShowPage(EPage Page);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTitlePage();
	void BuildPlayPage();
	void BuildCreditsPage();

	/** Adds an empty page with a heading. */
	UVerticalBox* AddPage(const FText& Heading);
	UMenuButton* AddButton(UVerticalBox& Page, const FText& Text);

	void JoinRoom();

	UFUNCTION()
	void HandleCodeCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UPROPERTY()
	TObjectPtr<UWidgetSwitcher> Pages;

	UPROPERTY()
	TObjectPtr<UEditableTextBox> CodeBox;

	UPROPERTY()
	TObjectPtr<UMenuButton> CreateButton;

	UPROPERTY()
	TObjectPtr<UMenuButton> JoinButton;

	/** Shown under every page, because a room can also close while the player is in it. */
	UPROPERTY()
	TObjectPtr<UTextBlock> MessageText;
};
