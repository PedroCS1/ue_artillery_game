#include "LobbySlotWidget.h"

#include "ArtilleryPlayerState.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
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

	// A fixed height, so the list does not jump when a place changes.
	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>();
	Size->SetHeightOverride(92.0f);
	WidgetTree->RootWidget = Size;
	UBorder* Panel = MenuStyle::MakePanel(*WidgetTree, MenuStyle::Panel, FMargin(20.0f, 8.0f));
	Panel->SetVerticalAlignment(VAlign_Center);
	Size->AddChild(Panel);
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Panel->AddChild(Row);

	UVerticalBox* Names = WidgetTree->ConstructWidget<UVerticalBox>();
	NameText = MenuStyle::MakeText(*WidgetTree, FText::GetEmpty(), 22, FLinearColor::White, true);
	DetailText = MenuStyle::MakeText(*WidgetTree, FText::GetEmpty(), 15, MenuStyle::Muted);
	Names->AddChildToVerticalBox(NameText);
	Names->AddChildToVerticalBox(DetailText);
	UHorizontalBoxSlot* NamesSlot = Row->AddChildToHorizontalBox(Names);
	NamesSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	NamesSlot->SetVerticalAlignment(VAlign_Center);

	StatusText = MenuStyle::MakeText(*WidgetTree, FText::GetEmpty(), 18, FLinearColor::White, true);
	VehicleButton = UMenuButton::Make(*WidgetTree, FText::GetEmpty(), 16);
	VehicleButton->SetToolTipText(LOCTEXT("ChangeVehicle", "Change the bot's vehicle"));
	DifficultyButton = UMenuButton::Make(*WidgetTree, FText::GetEmpty(), 16);
	DifficultyButton->SetToolTipText(LOCTEXT("ChangeLevel", "Change the bot's level"));
	RemoveButton = UMenuButton::Make(*WidgetTree, LOCTEXT("Remove", "X"), 16);
	RemoveButton->SetToolTipText(LOCTEXT("RemoveBot", "Remove the bot"));
	for (UWidget* Widget : { static_cast<UWidget*>(StatusText), static_cast<UWidget*>(VehicleButton), static_cast<UWidget*>(DifficultyButton), static_cast<UWidget*>(RemoveButton) })
	{
		UHorizontalBoxSlot* WidgetSlot = Row->AddChildToHorizontalBox(Widget);
		WidgetSlot->SetVerticalAlignment(VAlign_Center);
		WidgetSlot->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
	}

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
	NameText->SetColorAndOpacity(FLinearColor::White);
	DetailText->SetText(GetVehicleName(Player.VehicleIndex));
	StatusText->SetText(Player.bReady ? LOCTEXT("Ready", "READY") : LOCTEXT("NotReadyYet", "NOT READY"));
	StatusText->SetColorAndOpacity(Player.bReady ? MenuStyle::Good : MenuStyle::Muted);
	ShowBotButtons(false);
}

void ULobbySlotWidget::ShowBot(const FLobbyBot& Bot, int32 NewBotIndex)
{
	BotIndex = NewBotIndex;
	const FText Level = StaticEnum<EBotDifficulty>()->GetDisplayNameTextByValue(static_cast<int64>(Bot.Difficulty));
	NameText->SetText(LOCTEXT("Bot", "Bot"));
	NameText->SetColorAndOpacity(FLinearColor::White);
	DetailText->SetText(GetVehicleName(Bot.VehicleIndex));
	StatusText->SetText(Level.ToUpper());
	StatusText->SetColorAndOpacity(MenuStyle::Muted);
	VehicleButton->SetLabel(GetVehicleName(Bot.VehicleIndex).ToUpper());
	DifficultyButton->SetLabel(Level.ToUpper());
	ShowBotButtons(GetHostGameMode() != nullptr);
}

void ULobbySlotWidget::ShowEmpty()
{
	NameText->SetText(LOCTEXT("Open", "Open place"));
	NameText->SetColorAndOpacity(MenuStyle::Muted);
	DetailText->SetText(FText::GetEmpty());
	StatusText->SetText(FText::GetEmpty());
	ShowBotButtons(false);
}

#undef LOCTEXT_NAMESPACE
