#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbySlotWidget.generated.h"

class AArtilleryPlayerState;
class ALobbyGameMode;
class UMenuButton;
class UTextBlock;
struct FLobbyBot;

/** One of a team's four places: a player, a bot or nobody. */
UCLASS(Abstract)
class ULobbySlotWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowPlayer(const AArtilleryPlayerState& Player, bool bIsLocal);

	/** The host also gets buttons to change or remove the bot. */
	void ShowBot(const FLobbyBot& Bot, int32 NewBotIndex);
	void ShowEmpty();

protected:
	virtual void NativeOnInitialized() override;

private:
	/** Null for everyone but the host. */
	ALobbyGameMode* GetHostGameMode() const;
	void ShowBotButtons(bool bShow);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> VehicleButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> DifficultyButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> RemoveButton;

	int32 BotIndex = INDEX_NONE;
};
