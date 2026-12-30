#include "LobbyWidget.h"

#include "ArtilleryPlayerState.h"
#include "Components/UniformGridPanel.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "LobbyGameMode.h"
#include "LobbyGameState.h"
#include "LobbyPlayerController.h"
#include "LobbySlotWidget.h"
#include "MenuStyle.h"
#include "RoomSettings.h"
#include "RoomSubsystem.h"
#include "TankPawn.h"

#define LOCTEXT_NAMESPACE "Lobby"

namespace
{
	/** The stats as players see them: the standard tank has 100 of each. */
	FText DescribeStats(const FRoomVehicle& Vehicle)
	{
		const UClass* Class = Vehicle.Vehicle.LoadSynchronous();
		if (!Class)
		{
			return FText::GetEmpty();
		}
		const FVehicleStats& Stats = Class->GetDefaultObject<ATankPawn>()->GetBlueprintStats();
		const auto ToPoints = [](float Stat) { return FMath::RoundToInt(Stat * 100.0f); };
		return FText::Format(LOCTEXT("VehicleStats", "Armor {0}   Attack {1}\nDigging {2}   Speed {3}"),
			ToPoints(Stats.Armor), ToPoints(Stats.Attack), ToPoints(Stats.Digging), ToPoints(Stats.Speed));
	}
}

void ULobbyWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	RedColumn.CountText = RedCount;
	RedColumn.JoinButton = JoinRed;
	RedColumn.AddBotButton = AddRedBot;
	BindTeam(RedColumn, ETeam::Red, RedPlaces);
	BlueColumn.CountText = BlueCount;
	BlueColumn.JoinButton = JoinBlue;
	BlueColumn.AddBotButton = AddBlueBot;
	BindTeam(BlueColumn, ETeam::Blue, BluePlaces);

	TArray<FText> MapNames;
	for (const FRoomMap& Map : GetDefault<URoomSettings>()->Maps)
	{
		MapNames.Add(Map.Name);
	}
	MapButtons = BindChoices(MapGrid, MapNames, &ThisClass::ChooseMap);
	ModeButtons = BindChoices(ModeGrid, { LOCTEXT("Score", "Score"), LOCTEXT("Deathmatch", "Deathmatch") }, &ThisClass::ChooseMode);
	TArray<FText> VehicleNames;
	for (const FRoomVehicle& Vehicle : GetDefault<URoomSettings>()->Vehicles)
	{
		VehicleNames.Add(Vehicle.Name);
		VehicleStats.Add(DescribeStats(Vehicle));
	}
	VehicleButtons = BindChoices(VehicleGrid, VehicleNames, &ThisClass::ChooseVehicle);
	RoundsButton->OnPressedNative.AddUObject(this, &ThisClass::ChangeRounds);
	LeaveButton->OnPressedNative.AddUObject(GetGameInstance()->GetSubsystem<URoomSubsystem>(), &URoomSubsystem::LeaveRoom);
	ReadyButton->OnPressedNative.AddUObject(this, &ThisClass::ToggleReady);
	StartButton->OnPressedNative.AddUObject(this, &ThisClass::StartMatch);
	StartButton->SetVisibility(GetHostGameMode() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void ULobbyWidget::BindTeam(FLobbyTeamColumn& Column, ETeam Team, UVerticalBox* Places)
{
	for (UWidget* Child : Places->GetAllChildren())
	{
		if (ULobbySlotWidget* Place = Cast<ULobbySlotWidget>(Child))
		{
			Column.Places.Add(Place);
		}
	}
	Column.JoinButton->OnPressedNative.AddWeakLambda(this, [this, Team]
	{
		GetOwningPlayer<ALobbyPlayerController>()->ServerJoinTeam(Team);
	});

	Column.AddBotButton->OnPressedNative.AddWeakLambda(this, [this, Team]
	{
		if (ALobbyGameMode* GameMode = GetHostGameMode())
		{
			GameMode->AddBot(Team, EBotDifficulty::Medium);
		}
	});
	Column.AddBotButton->SetVisibility(GetHostGameMode() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

// The Designer supplies the initial cells. Extra configured choices reuse the first cell's class.
TArray<TObjectPtr<UMenuButton>> ULobbyWidget::BindChoices(UUniformGridPanel* Grid, const TArray<FText>& Names, void (ULobbyWidget::*OnChosen)(int32))
{
	TArray<TObjectPtr<UMenuButton>> Buttons;
	for (UWidget* Child : Grid->GetAllChildren())
	{
		if (UMenuButton* Button = Cast<UMenuButton>(Child))
		{
			Buttons.Add(Button);
		}
	}
	if (!ensure(!Buttons.IsEmpty()))
	{
		return Buttons;
	}
	while (Buttons.Num() < Names.Num())
	{
		const int32 Index = Buttons.Num();
		UMenuButton* Button = CreateWidget<UMenuButton>(GetOwningPlayer(), Buttons[0]->GetClass());
		Grid->AddChildToUniformGrid(Button, Index / 2, Index % 2);
		Buttons.Add(Button);
	}
	for (int32 Index = 0; Index < Buttons.Num(); ++Index)
	{
		if (Names.IsValidIndex(Index))
		{
			Buttons[Index]->SetLabel(Names[Index]);
			Buttons[Index]->OnPressedNative.AddUObject(this, OnChosen, Index);
		}
		else
		{
			Buttons[Index]->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	return Buttons;
}

ALobbyGameMode* ULobbyWidget::GetHostGameMode() const
{
	return GetWorld()->GetAuthGameMode<ALobbyGameMode>();
}

void ULobbyWidget::ChooseMap(int32 Index)
{
	if (ALobbyGameMode* GameMode = GetHostGameMode())
	{
		GameMode->SelectMap(Index);
	}
}

void ULobbyWidget::ChooseMode(int32 Index)
{
	if (ALobbyGameMode* GameMode = GetHostGameMode())
	{
		GameMode->SelectMode(static_cast<EMatchMode>(Index));
	}
}

void ULobbyWidget::ChangeRounds()
{
	if (ALobbyGameMode* GameMode = GetHostGameMode())
	{
		GameMode->CycleRounds();
	}
}

void ULobbyWidget::ChooseVehicle(int32 Index)
{
	GetOwningPlayer<ALobbyPlayerController>()->ServerSetVehicle(Index);
}

void ULobbyWidget::ToggleReady()
{
	if (const AArtilleryPlayerState* Player = GetOwningPlayerState<AArtilleryPlayerState>())
	{
		GetOwningPlayer<ALobbyPlayerController>()->ServerSetReady(!Player->bReady);
	}
}

void ULobbyWidget::StartMatch()
{
	if (ALobbyGameMode* GameMode = GetHostGameMode())
	{
		GameMode->StartMatch();
	}
}

void ULobbyWidget::RefreshTeam(const FLobbyTeamColumn& Column, const ALobbyGameState& Lobby, ETeam Team)
{
	const TArray<AArtilleryPlayerState*> Players = Lobby.GetPlayers(Team);
	const TArray<int32> Bots = Lobby.GetBots(Team);
	const int32 Count = Players.Num() + Bots.Num();
	const AArtilleryPlayerState* Me = GetOwningPlayerState<AArtilleryPlayerState>();

	Column.CountText->SetText(FText::Format(LOCTEXT("TeamCount", "{0} / {1}"), Count, ALobbyGameState::TeamSize));
	for (int32 Index = 0; Index < Column.Places.Num(); ++Index)
	{
		if (Players.IsValidIndex(Index))
		{
			Column.Places[Index]->ShowPlayer(*Players[Index], Players[Index] == Me);
		}
		else if (Index < Count)
		{
			const int32 BotIndex = Bots[Index - Players.Num()];
			Column.Places[Index]->ShowBot(Lobby.Bots[BotIndex], BotIndex);
		}
		else
		{
			Column.Places[Index]->ShowEmpty();
		}
	}
	Column.JoinButton->SetIsEnabled(Count < ALobbyGameState::TeamSize && Me && Me->Team != Team);
	Column.AddBotButton->SetIsEnabled(Count < ALobbyGameState::TeamSize);
}

void ULobbyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Both arrive a moment later on players who join.
	const ALobbyGameState* Lobby = GetWorld()->GetGameState<ALobbyGameState>();
	const AArtilleryPlayerState* Me = GetOwningPlayerState<AArtilleryPlayerState>();
	if (!Lobby || !Me)
	{
		return;
	}
	const bool bHost = GetHostGameMode() != nullptr;

	const URoomSubsystem* Room = GetGameInstance()->GetSubsystem<URoomSubsystem>();
	const FText CodeFormat = Room->IsOnline() ? LOCTEXT("RoomCode", "ROOM {0}") : LOCTEXT("LocalRoomCode", "ROOM {0} (local network only)");
	CodeText->SetText(FText::Format(CodeFormat, FText::FromString(Lobby->RoomCode)));
	RefreshTeam(RedColumn, *Lobby, ETeam::Red);
	RefreshTeam(BlueColumn, *Lobby, ETeam::Blue);
	for (int32 Index = 0; Index < MapButtons.Num(); ++Index)
	{
		MapButtons[Index]->SetHighlighted(Index == Lobby->MapIndex);
		MapButtons[Index]->SetIsEnabled(bHost);
	}
	for (int32 Index = 0; Index < ModeButtons.Num(); ++Index)
	{
		ModeButtons[Index]->SetHighlighted(Index == static_cast<int32>(Lobby->Mode));
		ModeButtons[Index]->SetIsEnabled(bHost);
	}
	RoundsButton->SetLabel(FText::Format(LOCTEXT("Rounds", "Rounds: {0}"), Lobby->Rounds));
	RoundsButton->SetIsEnabled(bHost);
	// Hidden rather than collapsed, so the vehicles below do not move.
	RoundsButton->SetVisibility(Lobby->Mode == EMatchMode::Score ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	for (int32 Index = 0; Index < VehicleButtons.Num(); ++Index)
	{
		VehicleButtons[Index]->SetHighlighted(Index == Me->VehicleIndex);
	}
	VehicleStatsText->SetText(VehicleStats.IsValidIndex(Me->VehicleIndex) ? VehicleStats[Me->VehicleIndex] : FText::GetEmpty());

	ReadyButton->SetLabel(Me->bReady ? LOCTEXT("CancelReady", "CANCEL READY") : LOCTEXT("Ready", "READY"));
	const FText Problem = Lobby->GetStartProblem();
	StartButton->SetIsEnabled(Problem.IsEmpty());

	// A room that could not be opened to others is still good for playing with bots.
	const FText& RoomMessage = Room->GetMessage();
	if (!RoomMessage.IsEmpty())
	{
		StatusText->SetText(RoomMessage);
	}
	else if (!Problem.IsEmpty())
	{
		StatusText->SetText(Problem);
	}
	else
	{
		StatusText->SetText(bHost ? LOCTEXT("CanStart", "Everyone is ready") : LOCTEXT("WaitForHost", "Waiting for the host to start"));
	}
}

#undef LOCTEXT_NAMESPACE
