#include "ArtilleryGameMode.h"

#include "ArtilleryGameState.h"
#include "ArtilleryHUD.h"
#include "ArtilleryPlayerController.h"
#include "ArtilleryPlayerState.h"
#include "BotController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TankPawn.h"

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
	AssignTeam(*NewPlayer);
	Super::PostLogin(NewPlayer);
}

void AArtilleryGameMode::HandleMatchHasStarted()
{
	Super::HandleMatchHasStarted();
	for (const TPair<EBotDifficulty, int32>& Bots : StartingBots)
	{
		for (int32 Count = 0; Count < Bots.Value && AddBot(Bots.Key); ++Count)
		{
		}
	}
}

bool AArtilleryGameMode::AddBot(EBotDifficulty Difficulty)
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
	AssignTeam(*Bot);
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

void AArtilleryGameMode::AssignTeam(const AController& Controller)
{
	int32 Blue = 0;
	int32 Red = 0;
	for (const APlayerState* Player : GameState->PlayerArray)
	{
		const AArtilleryPlayerState* State = Cast<AArtilleryPlayerState>(Player);
		Blue += State && State->Team == ETeam::Blue ? 1 : 0;
		Red += State && State->Team == ETeam::Red ? 1 : 0;
	}
	Controller.GetPlayerState<AArtilleryPlayerState>()->Team = Blue <= Red ? ETeam::Blue : ETeam::Red;
}
