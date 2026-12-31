#include "ArtilleryGameMode.h"

#include "ArtilleryGameState.h"
#include "ArtilleryHUD.h"
#include "ArtilleryPlayerController.h"
#include "ArtilleryPlayerState.h"
#include "BotController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectileBase.h"
#include "RoomSettings.h"
#include "TankPawn.h"
#include "TimerManager.h"
#include "WeaponComponent.h"
#include "WindComponent.h"

namespace
{
	/** Longest wait for falling tanks before the next turn. A tank wedged in a hole may count as falling forever. */
	constexpr double MaxFallWait = 3.0;
	constexpr float FallCheckInterval = 0.1f;
}

AArtilleryGameMode::AArtilleryGameMode()
{
	DefaultPawnClass = ATankPawn::StaticClass();
	PlayerControllerClass = AArtilleryPlayerController::StaticClass();
	PlayerStateClass = AArtilleryPlayerState::StaticClass();
	GameStateClass = AArtilleryGameState::StaticClass();
	HUDClass = AArtilleryHUD::StaticClass();

	EasyBot.MissChance = 0.5f;
	MediumBot.MissChance = 0.2f;
	HardBot.MissChance = 0.0f;

	StartingBots = { { EBotDifficulty::Easy, 0 }, { EBotDifficulty::Medium, 0 }, { EBotDifficulty::Hard, 0 } };
}

void AArtilleryGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	StartingBots.Add(EBotDifficulty::Easy, UGameplayStatics::GetIntOption(Options, TEXT("EasyBots"), StartingBots.FindRef(EBotDifficulty::Easy)));
	StartingBots.Add(EBotDifficulty::Medium, UGameplayStatics::GetIntOption(Options, TEXT("MediumBots"), StartingBots.FindRef(EBotDifficulty::Medium)));
	StartingBots.Add(EBotDifficulty::Hard, UGameplayStatics::GetIntOption(Options, TEXT("HardBots"), StartingBots.FindRef(EBotDifficulty::Hard)));

	const int64 ChosenMode = StaticEnum<EMatchMode>()->GetValueByNameString(UGameplayStatics::ParseOption(Options, TEXT("Mode")));
	if (ChosenMode != INDEX_NONE)
	{
		Mode = static_cast<EMatchMode>(ChosenMode);
	}
	Rounds = FMath::Max(UGameplayStatics::GetIntOption(Options, TEXT("Rounds"), Rounds), 0);
}

void AArtilleryGameMode::InitGameState()
{
	Super::InitGameState();
	SetRules(Mode, Rounds);
}

void AArtilleryGameMode::SetRules(EMatchMode NewMode, int32 NewRounds)
{
	Mode = NewMode;
	Rounds = NewRounds;
	TurnsThisRound = 0;
	FMatchInfo Match;
	Match.Mode = Mode;
	Match.Rounds = Rounds;
	GetGameState<AArtilleryGameState>()->SetMatch(Match);
}

void AArtilleryGameMode::PostLogin(APlayerController* NewPlayer)
{
	NewPlayer->GetPlayerState<AArtilleryPlayerState>()->Team = GetSmallerTeam();
	Super::PostLogin(NewPlayer);
	RefreshTurnOrder();
}

void AArtilleryGameMode::Logout(AController* Exiting)
{
	Super::Logout(Exiting);
	RefreshTurnOrder(Exiting);
}

void AArtilleryGameMode::HandleMatchHasStarted()
{
	Super::HandleMatchHasStarted();
	for (APlayerState* Entry : GameState->PlayerArray)
	{
		if (auto* Player = Cast<AArtilleryPlayerState>(Entry))
		{
			Player->ResetInventory();
		}
	}
	if (UGameplayStatics::HasOption(OptionsString, TEXT("RedBots")) || UGameplayStatics::HasOption(OptionsString, TEXT("BlueBots")))
	{
		SpawnRoomBots(TEXT("RedBots"), ETeam::Red);
		SpawnRoomBots(TEXT("BlueBots"), ETeam::Blue);
	}
	else
	{
		for (const TPair<EBotDifficulty, int32>& Bots : StartingBots)
		{
			for (int32 Count = 0; Count < Bots.Value && AddBot(Bots.Key); ++Count)
			{
			}
		}
	}
	ScheduleNextTurn(0.0f);
}

void AArtilleryGameMode::SpawnRoomBots(const FString& Option, ETeam Team)
{
	TArray<FString> Bots;
	UGameplayStatics::ParseOption(OptionsString, Option).ParseIntoArray(Bots, TEXT(","));
	for (const FString& Bot : Bots)
	{
		FString Level = Bot;
		FString Vehicle;
		const int32 VehicleIndex = Bot.Split(TEXT("-"), &Level, &Vehicle) && Vehicle.IsNumeric() ? FCString::Atoi(*Vehicle) : INDEX_NONE;
		const int64 Difficulty = StaticEnum<EBotDifficulty>()->GetValueByNameString(Level);
		if (Difficulty != INDEX_NONE)
		{
			SpawnBot(static_cast<EBotDifficulty>(Difficulty), Team, VehicleIndex);
		}
	}
}

bool AArtilleryGameMode::ReadyToStartMatch_Implementation()
{
	return NumTravellingPlayers == 0 && Super::ReadyToStartMatch_Implementation();
}

UClass* AArtilleryGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	const AArtilleryPlayerState* Player = InController ? InController->GetPlayerState<AArtilleryPlayerState>() : nullptr;
	const TArray<FRoomVehicle>& Vehicles = GetDefault<URoomSettings>()->Vehicles;
	if (Player && Vehicles.IsValidIndex(Player->VehicleIndex))
	{
		if (UClass* Vehicle = Vehicles[Player->VehicleIndex].Vehicle.LoadSynchronous())
		{
			return Vehicle;
		}
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

void AArtilleryGameMode::ScheduleNextTurn(float Delay)
{
	FallWaitEnd = GetWorld()->GetTimeSeconds() + Delay + MaxFallWait;
	// A timer of 0 seconds would never run. The shortest one runs on the next frame.
	GetWorldTimerManager().SetTimer(TurnTimer, this, &AArtilleryGameMode::StartNextTurn, FMath::Max(Delay, UE_KINDA_SMALL_NUMBER), false);
}

void AArtilleryGameMode::StartNextTurn()
{
	if (ShouldWaitForFalls())
	{
		GetWorldTimerManager().SetTimer(TurnTimer, this, &AArtilleryGameMode::StartNextTurn, FallCheckInterval, false);
		return;
	}
	if (TryEndMatch())
	{
		return;
	}
	AArtilleryPlayerState* Skipped = nullptr;
	auto Order = BuildTurnOrder(false, nullptr, &Skipped);
	AArtilleryPlayerState* Player = Order.IsEmpty() ? nullptr : Order[0].Get();
	if (!Player)
	{
		// Everyone has left. Look again on the next frame.
		ScheduleNextTurn(0.0f);
		return;
	}
	if (Skipped)
	{
		--Skipped->Delay;
		Skipped->ForceNetUpdate();
	}
	if (Player->Delay > 0)
	{
		// If everyone is equally delayed, allow the normal turn to proceed.
		Player->Delay = 0;
		Player->ForceNetUpdate();
	}
	Player->LastTurnNumber = ++TurnNumber;
	++TurnsThisRound;

	if (!IsValid(Player->GetPawn()))
	{
		RestartPlayer(Player->GetOwningController());
	}
	ATankPawn* Tank = Cast<ATankPawn>(Player->GetPawn());
	if (!Tank)
	{
		// Something blocks the place where the tank would return. The player tries again when their turn comes round.
		ScheduleNextTurn(0.0f);
		return;
	}
	ActiveTank = Tank;
	Tank->OnDestroyed.AddDynamic(this, &AArtilleryGameMode::HandleActiveTankDestroyed);
	Tank->GetWeapon()->OnShotFired.AddUObject(this, &AArtilleryGameMode::HandleShotFired);
	GetGameState<AArtilleryGameState>()->GetWind()->UpdateWindForTurn();
	Tank->StartTurn();

	FTurnInfo Turn;
	Turn.Player = Player;
	Turn.Order = MoveTemp(Order);
	Turn.Phase = ETurnPhase::Acting;
	Turn.EndTime = GameState->GetServerWorldTimeSeconds() + TurnDuration;
	GetGameState<AArtilleryGameState>()->SetTurn(Turn);
	GetWorldTimerManager().SetTimer(TurnTimer, this, &AArtilleryGameMode::HandleTurnTimeout, TurnDuration, false);
}

bool AArtilleryGameMode::ShouldWaitForFalls() const
{
	if (GetWorld()->GetTimeSeconds() >= FallWaitEnd)
	{
		return false;
	}
	for (TActorIterator<ATankPawn> It(GetWorld()); It; ++It)
	{
		if (It->GetCharacterMovement()->IsFalling())
		{
			return true;
		}
	}
	return false;
}

int32 AArtilleryGameMode::GetTurnsPerRound() const
{
	const AArtilleryGameState* State = GetGameState<AArtilleryGameState>();
	const int32 Blue = State->CountPlayersLeft(ETeam::Blue);
	const int32 Red = State->CountPlayersLeft(ETeam::Red);
	return Blue > 0 && Red > 0 ? 2 * FMath::Max(Blue, Red) : Blue + Red;
}

bool AArtilleryGameMode::IsTeamOut() const
{
	const AArtilleryGameState* State = GetGameState<AArtilleryGameState>();
	return Mode == EMatchMode::Deathmatch && bHadBothTeams
		&& (State->CountPlayersLeft(ETeam::Blue) == 0 || State->CountPlayersLeft(ETeam::Red) == 0);
}

bool AArtilleryGameMode::TryEndMatch()
{
	AArtilleryGameState* State = GetGameState<AArtilleryGameState>();
	const int32 Blue = State->CountPlayersLeft(ETeam::Blue);
	const int32 Red = State->CountPlayersLeft(ETeam::Red);
	bHadBothTeams |= Blue > 0 && Red > 0;

	FMatchInfo Match = State->GetMatch();
	int32 BlueResult = Match.BlueScore;
	int32 RedResult = Match.RedScore;
	if (Mode == EMatchMode::Deathmatch)
	{
		Match.bEnded = IsTeamOut();
		BlueResult = Blue;
		RedResult = Red;
	}
	else if (TurnsThisRound > 0 && TurnsThisRound >= GetTurnsPerRound())
	{
		Match.bEnded = Rounds > 0 && Match.Round >= Rounds;
		if (!Match.bEnded)
		{
			++Match.Round;
			TurnsThisRound = 0;
		}
		State->SetMatch(Match);
	}
	if (!Match.bEnded)
	{
		return false;
	}
	Match.Winner = BlueResult == RedResult ? ETeam::None : BlueResult > RedResult ? ETeam::Blue : ETeam::Red;
	State->SetMatch(Match);
	EndMatch();
	return true;
}

void AArtilleryGameMode::HandleTankDeath(const ATankPawn& Tank, const AController* Killer)
{
	AArtilleryGameState* State = GetGameState<AArtilleryGameState>();
	AArtilleryPlayerState* Victim = Tank.GetPlayerState<AArtilleryPlayerState>();
	FMatchInfo Match = State->GetMatch();
	if (!Victim || Match.bEnded)
	{
		return;
	}
	if (Mode == EMatchMode::Deathmatch)
	{
		Victim->bEliminated = true;
		Victim->ForceNetUpdate();
		RefreshTurnOrder();
		if (ActiveTank.IsValid() && IsTeamOut())
		{
			// Nobody is left to shoot at, so the turn does not have to run out first.
			EndTurn(ETurnPhase::Waiting);
			ScheduleNextTurn(0.0f);
		}
		return;
	}

	// An enemy's kill is worth a point. Dying alone or by the hand of their own team costs one.
	const AArtilleryPlayerState* KillerState = Killer ? Killer->GetPlayerState<AArtilleryPlayerState>() : nullptr;
	const bool bByEnemy = KillerState && KillerState->Team != Victim->Team;
	const ETeam ScoringTeam = bByEnemy ? KillerState->Team : Victim->Team;
	(ScoringTeam == ETeam::Blue ? Match.BlueScore : Match.RedScore) += bByEnemy ? 1 : -1;
	State->SetMatch(Match);
}

void AArtilleryGameMode::EndTurn(ETurnPhase NextPhase)
{
	GetWorldTimerManager().ClearTimer(TurnTimer);
	if (ATankPawn* Tank = ActiveTank.Get())
	{
		Tank->OnDestroyed.RemoveDynamic(this, &AArtilleryGameMode::HandleActiveTankDestroyed);
		Tank->GetWeapon()->OnShotFired.RemoveAll(this);
		Tank->EndTurn();
	}
	ActiveTank = nullptr;

	AArtilleryGameState* State = GetGameState<AArtilleryGameState>();
	FTurnInfo Turn = State->GetTurn();
	Turn.Phase = NextPhase;
	State->SetTurn(Turn);
}

void AArtilleryGameMode::HandleTurnTimeout()
{
	EndTurn(ETurnPhase::Waiting);
	ScheduleNextTurn(0.0f);
}

void AArtilleryGameMode::HandleShotFired(AProjectileBase& First, FOnProjectileFinished* FollowUp)
{
	PendingShells = FollowUp ? 2 : 1;
	First.OnFinished.AddUObject(this, &AArtilleryGameMode::HandleShotFinished);
	if (FollowUp)
	{
		FollowUp->AddUObject(this, &AArtilleryGameMode::HandleShotFinished);
	}
	EndTurn(ETurnPhase::ShotFlying);
	RefreshTurnOrder(nullptr);
}

void AArtilleryGameMode::HandleShotFinished()
{
	if (PendingShells <= 0 || --PendingShells > 0)
	{
		return;
	}
	EndTurn(ETurnPhase::Waiting);
	ScheduleNextTurn(NextTurnDelay);
}

void AArtilleryGameMode::HandleActiveTankDestroyed(AActor* Tank)
{
	EndTurn(ETurnPhase::Waiting);
	ScheduleNextTurn(0.0f);
}

void AArtilleryGameMode::RefreshTurnOrder(const AController* Leaving)
{
	auto* State = GetGameState<AArtilleryGameState>();
	if (State && State->GetTurn().Player && !State->GetMatch().bEnded)
	{
		FTurnInfo Turn = State->GetTurn();
		Turn.Order = BuildTurnOrder(true, Leaving);
		State->SetTurn(Turn);
	}
}

TArray<TObjectPtr<AArtilleryPlayerState>> AArtilleryGameMode::BuildTurnOrder(bool bIncludeCurrent,
	const AController* Leaving, AArtilleryPlayerState** OutSkipped) const
{
	if (OutSkipped)
	{
		*OutSkipped = nullptr;
	}
	struct FEntry
	{
		AArtilleryPlayerState* Player;
		int32 LastTurn;
		int32 Delay;
	};
	TArray<FEntry> Candidates;
	TArray<TObjectPtr<AArtilleryPlayerState>> Order;
	const auto* Previous = Cast<AArtilleryPlayerState>(GetGameState<AArtilleryGameState>()->GetTurn().Player);
	ETeam PreviousTeam = Previous && Previous->GetOwningController() != Leaving ? Previous->Team : ETeam::None;
	int32 Blue = 0;
	int32 Red = 0;
	for (APlayerState* Player : GameState->PlayerArray)
	{
		auto* State = Cast<AArtilleryPlayerState>(Player);
		if (!State || !State->GetOwningController() || State->GetOwningController() == Leaving || State->IsOnlyASpectator() || State->bEliminated)
		{
			continue;
		}
		Candidates.Add({ State, State->LastTurnNumber, State->Delay });
		Blue += State->Team == ETeam::Blue;
		Red += State->Team == ETeam::Red;
		if (bIncludeCurrent && State == Previous)
		{
			Order.Add(State);
		}
	}

	// Forecast on copies so asking for the list never consumes a turn or changes delay.
	const int32 Count = Blue && Red ? 2 * FMath::Max(Blue, Red) : Candidates.Num();
	int32 Number = TurnNumber;
	while (Order.Num() < Count)
	{
		// First find who would act without item penalties.
		const auto Earlier = [PreviousTeam](const FEntry& A, const FEntry& B)
		{
			const bool bOtherA = A.Player->Team != PreviousTeam;
			const bool bOtherB = B.Player->Team != PreviousTeam;
			return bOtherA != bOtherB ? bOtherA : A.LastTurn < B.LastTurn;
		};
		FEntry* Due = &Candidates[0];
		for (FEntry& Entry : Candidates)
		{
			if (Earlier(Entry, *Due))
			{
				Due = &Entry;
			}
		}

		FEntry* Next = Due;
		if (Due->Delay > 0)
		{
			for (FEntry& Entry : Candidates)
			{
				if (Entry.Delay < Next->Delay || (Entry.Delay == Next->Delay && Earlier(Entry, *Next)))
				{
					Next = &Entry;
				}
			}
			if (Next != Due)
			{
				--Due->Delay;
				if (Order.IsEmpty() && OutSkipped)
				{
					*OutSkipped = Due->Player;
				}
			}
		}
		Order.Add(Next->Player);
		PreviousTeam = Next->Player->Team;
		Next->LastTurn = ++Number;
		Next->Delay = 0;
	}
	return Order;
}

bool AArtilleryGameMode::AddBot(EBotDifficulty Difficulty)
{
	return SpawnBot(Difficulty, GetSmallerTeam());
}

bool AArtilleryGameMode::AddBotInVehicle(EBotDifficulty Difficulty, int32 VehicleIndex)
{
	return SpawnBot(Difficulty, GetSmallerTeam(), VehicleIndex);
}

bool AArtilleryGameMode::SpawnBot(EBotDifficulty Difficulty, ETeam Team, int32 VehicleIndex)
{
	if (GameState->PlayerArray.Num() >= MaxTanks)
	{
		return false;
	}
	ABotController* Bot = GetWorld()->SpawnActor<ABotController>();
	if (!Bot)
	{
		return false;
	}
	Bot->SetSettings(GetBotSettings(Difficulty));
	const FString Level = StaticEnum<EBotDifficulty>()->GetNameStringByValue(static_cast<int64>(Difficulty));
	Bot->PlayerState->SetPlayerName(Level + TEXT(" Bot"));
	AArtilleryPlayerState* State = Bot->GetPlayerState<AArtilleryPlayerState>();
	State->Team = Team;
	State->VehicleIndex = VehicleIndex;
	RestartPlayer(Bot);
	RefreshTurnOrder();
	return true;
}

void AArtilleryGameMode::FillWithBots(EBotDifficulty Difficulty)
{
	while (AddBot(Difficulty))
	{
	}
}

const FBotSettings& AArtilleryGameMode::GetBotSettings(EBotDifficulty Difficulty) const
{
	switch (Difficulty)
	{
	case EBotDifficulty::Easy:
		return EasyBot;
	case EBotDifficulty::Medium:
		return MediumBot;
	default:
		return HardBot;
	}
}

ETeam AArtilleryGameMode::GetSmallerTeam() const
{
	int32 Blue = 0;
	int32 Red = 0;
	for (const APlayerState* Player : GameState->PlayerArray)
	{
		const AArtilleryPlayerState* State = Cast<AArtilleryPlayerState>(Player);
		Blue += State && State->Team == ETeam::Blue ? 1 : 0;
		Red += State && State->Team == ETeam::Red ? 1 : 0;
	}
	return Blue <= Red ? ETeam::Blue : ETeam::Red;
}
