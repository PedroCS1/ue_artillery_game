#include "LobbySlotWidget.h"

#include "ArtilleryPlayerState.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "LobbyGameMode.h"
#include "LobbyGameState.h"
#include "MenuStyle.h"
#include "RoomSettings.h"

#define LOCTEXT_NAMESPACE "Lobby"

namespace
{
	FText GetVehicleName(int32 VehicleIndex)
	{
		const TArray<FRoomVehicle>& Vehicles = GetDefault<URoomSettings>()->Vehicles;
		return Vehicles.IsValidIndex(VehicleIndex) ? Vehicles[VehicleIndex].Name : FText::GetEmpty();
	}
}

void ULobbySlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	VehicleButton->OnPressedNative.AddWeakLambda(this, [this]
	{
		if (ALobbyGameMode* GameMode = GetHostGameMode())
		{
			GameMode->CycleBotVehicle(BotIndex);
		}
	});
	DifficultyButton->OnPressedNative.AddWeakLambda(this, [this]
	{
		if (ALobbyGameMode* GameMode = GetHostGameMode())
		{
			GameMode->CycleBotDifficulty(BotIndex);
		}
	});
	RemoveButton->OnPressedNative.AddWeakLambda(this, [this]
	{
		if (ALobbyGameMode* GameMode = GetHostGameMode())
		{
			GameMode->RemoveBot(BotIndex);
		}
	});
	ShowEmpty();
}

ALobbyGameMode* ULobbySlotWidget::GetHostGameMode() const
{
	return GetWorld()->GetAuthGameMode<ALobbyGameMode>();
}

void ULobbySlotWidget::ShowBotButtons(bool bShow)
{
	const ESlateVisibility ButtonVisibility = bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
	VehicleButton->SetVisibility(ButtonVisibility);
	DifficultyButton->SetVisibility(ButtonVisibility);
	RemoveButton->SetVisibility(ButtonVisibility);
	StatusText->SetVisibility(bShow ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void ULobbySlotWidget::ShowPlayer(const AArtilleryPlayerState& Player, bool bIsLocal)
{
	NameText->SetText(FText::FromString(Player.GetPlayerName() + (bIsLocal ? TEXT(" (you)") : TEXT(""))));
	DetailText->SetText(GetVehicleName(Player.VehicleIndex));
	StatusText->SetText(Player.bReady ? LOCTEXT("Ready", "READY") : LOCTEXT("NotReadyYet", "NOT READY"));
	ShowBotButtons(false);
}

void ULobbySlotWidget::ShowBot(const FLobbyBot& Bot, int32 NewBotIndex)
{
	BotIndex = NewBotIndex;
	const FText Level = StaticEnum<EBotDifficulty>()->GetDisplayNameTextByValue(static_cast<int64>(Bot.Difficulty));
	NameText->SetText(LOCTEXT("Bot", "Bot"));
	DetailText->SetText(GetVehicleName(Bot.VehicleIndex));
	StatusText->SetText(Level.ToUpper());
	VehicleButton->SetLabel(GetVehicleName(Bot.VehicleIndex).ToUpper());
	DifficultyButton->SetLabel(Level.ToUpper());
	ShowBotButtons(GetHostGameMode() != nullptr);
}

void ULobbySlotWidget::ShowEmpty()
{
	NameText->SetText(LOCTEXT("Open", "Open place"));
	DetailText->SetText(FText::GetEmpty());
	StatusText->SetText(FText::GetEmpty());
	ShowBotButtons(false);
}

#undef LOCTEXT_NAMESPACE
