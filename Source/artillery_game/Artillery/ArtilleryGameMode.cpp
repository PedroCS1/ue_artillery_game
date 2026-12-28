#include "ArtilleryGameMode.h"

#include "ArtilleryGameState.h"
#include "ArtilleryHUD.h"
#include "ArtilleryPlayerController.h"
#include "ArtilleryPlayerState.h"
#include "BotController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectileBase.h"
#include "RoomSettings.h"
#include "TankPawn.h"
#include "TimerManager.h"
#include "WeaponComponent.h"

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
}

void AArtilleryGameMode::PostLogin(APlayerController* NewPlayer)
{
	NewPlayer->GetPlayerState<AArtilleryPlayerState>()->Team = GetSmallerTeam();
	Super::PostLogin(NewPlayer);
}

void AArtilleryGameMode::HandleMatchHasStarted()
{
	Super::HandleMatchHasStarted();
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
	TArray<FString> Levels;
	UGameplayStatics::ParseOption(OptionsString, Option).ParseIntoArray(Levels, TEXT(","));
	for (const FString& Level : Levels)
	{
		const int64 Difficulty = StaticEnum<EBotDifficulty>()->GetValueByNameString(Level);
		if (Difficulty != INDEX_NONE)
		{
			SpawnBot(static_cast<EBotDifficulty>(Difficulty), Team);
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
	// A timer of 0 seconds would never run. The shortest one runs on the next frame.
	GetWorldTimerManager().SetTimer(TurnTimer, this, &AArtilleryGameMode::StartNextTurn, FMath::Max(Delay, UE_KINDA_SMALL_NUMBER), false);
}

void AArtilleryGameMode::StartNextTurn()
{
	AArtilleryPlayerState* Player = FindNextPlayer();
	if (!Player)
	{
		// Everyone has left. Look again on the next frame.
		ScheduleNextTurn(0.0f);
		return;
	}
	Player->LastTurnNumber = ++TurnNumber;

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
	Tank->StartTurn();

	FTurnInfo Turn;
	Turn.Player = Player;
	Turn.Phase = ETurnPhase::Acting;
	Turn.EndTime = GameState->GetServerWorldTimeSeconds() + TurnDuration;
	GetGameState<AArtilleryGameState>()->SetTurn(Turn);
	GetWorldTimerManager().SetTimer(TurnTimer, this, &AArtilleryGameMode::HandleTurnTimeout, TurnDuration, false);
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

void AArtilleryGameMode::HandleShotFired(AProjectileBase& Projectile)
{
	// Listens to the shell itself, because the tank may be gone before its shell lands.
	Projectile.OnFinished.AddUObject(this, &AArtilleryGameMode::HandleShotFinished);
	EndTurn(ETurnPhase::ShotFlying);
}

void AArtilleryGameMode::HandleShotFinished()
{
	EndTurn(ETurnPhase::Waiting);
	ScheduleNextTurn(NextTurnDelay);
}

void AArtilleryGameMode::HandleActiveTankDestroyed(AActor* Tank)
{
	EndTurn(ETurnPhase::Waiting);
	ScheduleNextTurn(0.0f);
}

AArtilleryPlayerState* AArtilleryGameMode::FindNextPlayer() const
{
	const AArtilleryPlayerState* Previous = Cast<AArtilleryPlayerState>(GetGameState<AArtilleryGameState>()->GetTurn().Player);
	// A player who left takes their team with them. The longest wait then decides alone.
	const ETeam PreviousTeam = Previous ? Previous->Team : ETeam::None;

	AArtilleryPlayerState* Next = nullptr;
	for (APlayerState* Player : GameState->PlayerArray)
	{
		AArtilleryPlayerState* Candidate = Cast<AArtilleryPlayerState>(Player);
		if (!Candidate || !Candidate->GetOwningController() || Candidate->IsOnlyASpectator())
		{
			continue;
		}
		const bool bOtherTeam = Candidate->Team != PreviousTeam;
		const bool bNextIsOtherTeam = Next && Next->Team != PreviousTeam;
		if (!Next || (bOtherTeam != bNextIsOtherTeam ? bOtherTeam : Candidate->LastTurnNumber < Next->LastTurnNumber))
		{
			Next = Candidate;
		}
	}
	return Next;
}

bool AArtilleryGameMode::AddBot(EBotDifficulty Difficulty)
{
	return SpawnBot(Difficulty, GetSmallerTeam());
}

bool AArtilleryGameMode::SpawnBot(EBotDifficulty Difficulty, ETeam Team)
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
	Bot->GetPlayerState<AArtilleryPlayerState>()->Team = Team;
	RestartPlayer(Bot);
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
