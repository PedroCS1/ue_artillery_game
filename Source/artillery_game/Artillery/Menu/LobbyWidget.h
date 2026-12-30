#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyWidget.generated.h"

class ALobbyGameMode;
class ALobbyGameState;
class UUniformGridPanel;
class ULobbySlotWidget;
class UMenuButton;
class UTextBlock;
class UVerticalBox;
enum class ETeam : uint8;

/** The parts of one team's column. */
USTRUCT()
struct FLobbyTeamColumn
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UTextBlock> CountText;

	UPROPERTY()
	TArray<TObjectPtr<ULobbySlotWidget>> Places;

	UPROPERTY()
	TObjectPtr<UMenuButton> JoinButton;

	/** Only visible to the host. */
	UPROPERTY()
	TObjectPtr<UMenuButton> AddBotButton;
};

/** The room: red team on the left, blue on the right, and the map, mode and vehicle lists between them. */
UCLASS(Abstract)
class ULobbyWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

	/** Shows whatever the room is like now. The widgets are never rebuilt, so a click is never lost. */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BindTeam(FLobbyTeamColumn& Column, ETeam Team, UVerticalBox* Places);
	TArray<TObjectPtr<UMenuButton>> BindChoices(UUniformGridPanel* Grid, const TArray<FText>& Names, void (ULobbyWidget::*OnChosen)(int32));

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> RedPlaces;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> BluePlaces;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> MapGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> ModeGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UUniformGridPanel> VehicleGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RedCount;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BlueCount;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> JoinRed;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> JoinBlue;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> AddRedBot;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> AddBlueBot;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> LeaveButton;

	void RefreshTeam(const FLobbyTeamColumn& Column, const ALobbyGameState& Lobby, ETeam Team);

	void ChooseMap(int32 Index);
	void ChooseMode(int32 Index);
	void ChangeRounds();
	void ChooseVehicle(int32 Index);
	void ToggleReady();
	void StartMatch();

	/** Null for everyone but the host. */
	ALobbyGameMode* GetHostGameMode() const;

	UPROPERTY()
	FLobbyTeamColumn RedColumn;

	UPROPERTY()
	FLobbyTeamColumn BlueColumn;

	UPROPERTY()
	TArray<TObjectPtr<UMenuButton>> MapButtons;

	/** In the order of EMatchMode. */
	UPROPERTY()
	TArray<TObjectPtr<UMenuButton>> ModeButtons;

	/** Only visible for modes that are played in rounds. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> RoundsButton;

	UPROPERTY()
	TArray<TObjectPtr<UMenuButton>> VehicleButtons;

	/** The stats of the vehicle the player has chosen. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> VehicleStatsText;

	/** In the order of the room settings. Read once, because the screen is updated every frame. */
	TArray<FText> VehicleStats;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CodeText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> ReadyButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UMenuButton> StartButton;
};
