#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "LobbyWidget.generated.h"

class ALobbyGameMode;
class ALobbyGameState;
class UHorizontalBox;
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
UCLASS()
class ULobbyWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;

	/** Shows whatever the room is like now. The widgets are never rebuilt, so a click is never lost. */
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void BuildTeam(UHorizontalBox& Row, FLobbyTeamColumn& Column, ETeam Team);

	/** A heading with one button for each name, two in a row. */
	TArray<TObjectPtr<UMenuButton>> BuildList(UVerticalBox& Parent, const FText& Heading, const TArray<FText>& Names, void (ULobbyWidget::*OnChosen)(int32));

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
	UPROPERTY()
	TObjectPtr<UMenuButton> RoundsButton;

	UPROPERTY()
	TArray<TObjectPtr<UMenuButton>> VehicleButtons;

	/** The stats of the vehicle the player has chosen. */
	UPROPERTY()
	TObjectPtr<UTextBlock> VehicleStatsText;

	/** In the order of the room settings. Read once, because the screen is updated every frame. */
	TArray<FText> VehicleStats;

	UPROPERTY()
	TObjectPtr<UTextBlock> CodeText;

	UPROPERTY()
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY()
	TObjectPtr<UMenuButton> ReadyButton;

	UPROPERTY()
	TObjectPtr<UMenuButton> StartButton;
};
