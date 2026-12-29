#include "LobbyWidget.h"

#include "ArtilleryPlayerState.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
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
	void AddFill(UHorizontalBox& Row, UWidget& Widget, float Share, const FMargin& Padding)
	{
		UHorizontalBoxSlot* WidgetSlot = Row.AddChildToHorizontalBox(&Widget);
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Share;
		WidgetSlot->SetSize(Size);
		WidgetSlot->SetPadding(Padding);
	}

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

	UBorder* Background = MenuStyle::MakePanel(*WidgetTree, MenuStyle::Background, FMargin(70.0f, 40.0f));
	WidgetTree->RootWidget = Background;
	UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>();
	Background->AddChild(Page);

	CodeText = MenuStyle::MakeText(*WidgetTree, FText::GetEmpty(), 44, MenuStyle::Accent, true);
	UVerticalBoxSlot* CodeSlot = Page->AddChildToVerticalBox(CodeText);
	CodeSlot->SetHorizontalAlignment(HAlign_Center);
	UVerticalBoxSlot* HintSlot = Page->AddChildToVerticalBox(MenuStyle::MakeText(*WidgetTree, LOCTEXT("CodeHint", "Friends can join with this code"), 17, MenuStyle::Muted));
	HintSlot->SetHorizontalAlignment(HAlign_Center);
	HintSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 30.0f));

	UHorizontalBox* Middle = WidgetTree->ConstructWidget<UHorizontalBox>();
	Page->AddChildToVerticalBox(Middle)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	BuildTeam(*Middle, RedColumn, ETeam::Red);

	UVerticalBox* Lists = WidgetTree->ConstructWidget<UVerticalBox>();
	AddFill(*Middle, *Lists, 0.7f, FMargin(40.0f, 0.0f));
	TArray<FText> MapNames;
	for (const FRoomMap& Map : GetDefault<URoomSettings>()->Maps)
	{
		MapNames.Add(Map.Name);
	}
	MapButtons = BuildList(*Lists, LOCTEXT("Map", "MAP"), MapNames, &ULobbyWidget::ChooseMap);
	ModeButtons = BuildList(*Lists, LOCTEXT("Mode", "MODE"), { LOCTEXT("Score", "Score"), LOCTEXT("Deathmatch", "Deathmatch") }, &ULobbyWidget::ChooseMode);
	RoundsButton = UMenuButton::Make(*WidgetTree, FText::GetEmpty(), 20);
	RoundsButton->OnPressedNative.AddUObject(this, &ULobbyWidget::ChangeRounds);
	Lists->AddChildToVerticalBox(RoundsButton)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	TArray<FText> VehicleNames;
	for (const FRoomVehicle& Vehicle : GetDefault<URoomSettings>()->Vehicles)
	{
		VehicleNames.Add(Vehicle.Name);
		VehicleStats.Add(DescribeStats(Vehicle));
	}
	VehicleButtons = BuildList(*Lists, LOCTEXT("Vehicle", "YOUR VEHICLE"), VehicleNames, &ULobbyWidget::ChooseVehicle);
	VehicleStatsText = MenuStyle::MakeText(*WidgetTree, FText::GetEmpty(), 17);
	Lists->AddChildToVerticalBox(VehicleStatsText);

	BuildTeam(*Middle, BlueColumn, ETeam::Blue);

	UHorizontalBox* Bottom = WidgetTree->ConstructWidget<UHorizontalBox>();
	Page->AddChildToVerticalBox(Bottom)->SetPadding(FMargin(0.0f, 24.0f, 0.0f, 0.0f));
	UMenuButton* LeaveButton = UMenuButton::Make(*WidgetTree, LOCTEXT("Leave", "LEAVE"), 24);
	LeaveButton->OnPressedNative.AddUObject(GetGameInstance()->GetSubsystem<URoomSubsystem>(), &URoomSubsystem::LeaveRoom);
	Bottom->AddChildToHorizontalBox(LeaveButton);

	StatusText = MenuStyle::MakeText(*WidgetTree, FText::GetEmpty(), 20);
	StatusText->SetJustification(ETextJustify::Center);
	AddFill(*Bottom, *StatusText, 1.0f, FMargin(20.0f, 0.0f));
	CastChecked<UHorizontalBoxSlot>(StatusText->Slot)->SetVerticalAlignment(VAlign_Center);

	ReadyButton = UMenuButton::Make(*WidgetTree, FText::GetEmpty(), 24);
	ReadyButton->OnPressedNative.AddUObject(this, &ULobbyWidget::ToggleReady);
	Bottom->AddChildToHorizontalBox(ReadyButton);
	StartButton = UMenuButton::Make(*WidgetTree, LOCTEXT("Start", "START"), 24);
	StartButton->SetHighlighted(true);
	StartButton->OnPressedNative.AddUObject(this, &ULobbyWidget::StartMatch);
	StartButton->SetVisibility(GetHostGameMode() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	Bottom->AddChildToHorizontalBox(StartButton)->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
}

void ULobbyWidget::BuildTeam(UHorizontalBox& Row, FLobbyTeamColumn& Column, ETeam Team)
{
	const bool bRed = Team == ETeam::Red;
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddFill(Row, *Box, 1.0f, FMargin(0.0f));

	UBorder* Header = MenuStyle::MakePanel(*WidgetTree, bRed ? MenuStyle::Red : MenuStyle::Blue, FMargin(20.0f, 10.0f));
	Box->AddChildToVerticalBox(Header)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
	UHorizontalBox* HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	Header->AddChild(HeaderRow);
	AddFill(*HeaderRow, *MenuStyle::MakeText(*WidgetTree, bRed ? LOCTEXT("RedTeam", "RED TEAM") : LOCTEXT("BlueTeam", "BLUE TEAM"), 26, FLinearColor::White, true), 1.0f, FMargin(0.0f));
	Column.CountText = MenuStyle::MakeText(*WidgetTree, FText::GetEmpty(), 26, FLinearColor::White, true);
	HeaderRow->AddChildToHorizontalBox(Column.CountText);

	for (int32 Index = 0; Index < ALobbyGameState::TeamSize; ++Index)
	{
		ULobbySlotWidget* Place = WidgetTree->ConstructWidget<ULobbySlotWidget>();
		Box->AddChildToVerticalBox(Place)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 10.0f));
		Column.Places.Add(Place);
	}

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
	Box->AddChildToVerticalBox(Buttons);
	Column.JoinButton = UMenuButton::Make(*WidgetTree, bRed ? LOCTEXT("JoinRed", "JOIN RED") : LOCTEXT("JoinBlue", "JOIN BLUE"), 18);
	Column.JoinButton->OnPressedNative.AddWeakLambda(this, [this, Team]
	{
		GetOwningPlayer<ALobbyPlayerController>()->ServerJoinTeam(Team);
	});
	AddFill(*Buttons, *Column.JoinButton, 1.0f, FMargin(0.0f));

	Column.AddBotButton = UMenuButton::Make(*WidgetTree, LOCTEXT("AddBot", "ADD BOT"), 18);
	Column.AddBotButton->OnPressedNative.AddWeakLambda(this, [this, Team]
	{
		if (ALobbyGameMode* GameMode = GetHostGameMode())
		{
			GameMode->AddBot(Team, EBotDifficulty::Medium);
		}
	});
	Column.AddBotButton->SetVisibility(GetHostGameMode() ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	AddFill(*Buttons, *Column.AddBotButton, 1.0f, FMargin(10.0f, 0.0f, 0.0f, 0.0f));
}

TArray<TObjectPtr<UMenuButton>> ULobbyWidget::BuildList(UVerticalBox& Parent, const FText& Heading, const TArray<FText>& Names, void (ULobbyWidget::*OnChosen)(int32))
{
	TArray<TObjectPtr<UMenuButton>> Buttons;
	Parent.AddChildToVerticalBox(MenuStyle::MakeText(*WidgetTree, Heading, 20, MenuStyle::Muted, true))->SetPadding(FMargin(0.0f, 10.0f));
	UHorizontalBox* Row = nullptr;
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		const bool bLeft = Index % 2 == 0;
		if (bLeft)
		{
			Row = WidgetTree->ConstructWidget<UHorizontalBox>();
			Parent.AddChildToVerticalBox(Row)->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
		}
		UMenuButton* Button = UMenuButton::Make(*WidgetTree, Names[Index], 20);
		Button->OnPressedNative.AddUObject(this, OnChosen, Index);
		AddFill(*Row, *Button, 1.0f, bLeft ? FMargin(0.0f, 0.0f, 4.0f, 0.0f) : FMargin(4.0f, 0.0f, 0.0f, 0.0f));
		Buttons.Add(Button);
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
