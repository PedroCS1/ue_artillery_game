#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MainMenuWidget.generated.h"

class UEditableTextBox;
class UMenuButton;
class UTextBlock;
class UWidgetSwitcher;

/** The title screen, the screen to create or join a room, and the credits. */
UCLASS(Abstract)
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
	void JoinRoom();

	UFUNCTION()
	void HandleCodeCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UWidgetSwitcher> Pages;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UEditableTextBox> CodeBox;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> MessageText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> PlayButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> CreditsButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> ExitButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> CreateButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> JoinButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> PlayBackButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> CreditsBackButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> LinkedInButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> ItchButton;
};
