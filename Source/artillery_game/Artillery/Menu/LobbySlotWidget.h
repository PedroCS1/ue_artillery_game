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
UCLASS()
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

	UPROPERTY()
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY()
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UMenuButton> VehicleButton;

	UPROPERTY()
	TObjectPtr<UMenuButton> DifficultyButton;

	UPROPERTY()
	TObjectPtr<UMenuButton> RemoveButton;

	int32 BotIndex = INDEX_NONE;
};
