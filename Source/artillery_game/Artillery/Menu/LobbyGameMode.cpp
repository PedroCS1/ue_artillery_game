#include "LobbyGameMode.h"

#include "ArtilleryPlayerState.h"
#include "BotTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameSession.h"
#include "LobbyGameState.h"
#include "LobbyPlayerController.h"
#include "RoomSettings.h"
#include "RoomSubsystem.h"

ALobbyGameMode::ALobbyGameMode()
{
	PlayerControllerClass = ALobbyPlayerController::StaticClass();
	PlayerStateClass = AArtilleryPlayerState::StaticClass();
	GameStateClass = ALobbyGameState::StaticClass();
	DefaultPawnClass = nullptr;
	// Players stay connected on the way to the match, which keeps their team and vehicle.
	bUseSeamlessTravel = true;
}

void ALobbyGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	GameSession->MaxPlayers = 2 * ALobbyGameState::TeamSize;
}

void ALobbyGameMode::BeginPlay()
{
	Super::BeginPlay();
	GetLobby().RoomCode = URoomSubsystem::MakeCode();
	GetGameInstance()->GetSubsystem<URoomSubsystem>()->AdvertiseRoom(GetLobby().RoomCode, GameSession->MaxPlayers);
}

ALobbyGameState& ALobbyGameMode::GetLobby() const
{
	return *GetGameState<ALobbyGameState>();
}

void ALobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	AArtilleryPlayerState* Player = NewPlayer->GetPlayerState<AArtilleryPlayerState>();
	Player->Team = MakePlaceForPlayer();
	Player->VehicleIndex = 0;

	// There are no accounts yet, so players are named by the lowest free number.
	int32 Number = 1;
	const auto IsTaken = [this](const FString& Name)
	{
		return GameState->PlayerArray.ContainsByPredicate([&Name](const APlayerState* Other) { return Other->GetPlayerName() == Name; });
	};
	while (IsTaken(FString::Printf(TEXT("Player %d"), Number)))
	{
		++Number;
	}
	ChangeName(NewPlayer, FString::Printf(TEXT("Player %d"), Number), false);

	Super::PostLogin(NewPlayer);
}

ETeam ALobbyGameMode::MakePlaceForPlayer()
{
	ALobbyGameState& Lobby = GetLobby();
	const int32 Red = Lobby.GetTeamCount(ETeam::Red);
	const int32 Blue = Lobby.GetTeamCount(ETeam::Blue);
	if (Red < ALobbyGameState::TeamSize || Blue < ALobbyGameState::TeamSize)
	{
		return Red <= Blue ? ETeam::Red : ETeam::Blue;
	}
	// The team with fewer people has more bots, so it always has one to give up.
	const ETeam Team = Lobby.GetPlayers(ETeam::Red).Num() <= Lobby.GetPlayers(ETeam::Blue).Num() ? ETeam::Red : ETeam::Blue;
	const TArray<int32> Bots = Lobby.GetBots(Team);
	if (ensure(!Bots.IsEmpty()))
	{
		RemoveBot(Bots.Last());
	}
	return Team;
}

void ALobbyGameMode::JoinTeam(AArtilleryPlayerState& Player, ETeam Team)
{
	const bool bPlayableTeam = Team == ETeam::Red || Team == ETeam::Blue;
	if (!bStarting && bPlayableTeam && Player.Team != Team && GetLobby().GetTeamCount(Team) < ALobbyGameState::TeamSize)
	{
		Player.Team = Team;
		Player.ForceNetUpdate();
	}
}

void ALobbyGameMode::AddBot(ETeam Team, EBotDifficulty Difficulty)
{
	if (!bStarting && GetLobby().GetTeamCount(Team) < ALobbyGameState::TeamSize)
	{
		FLobbyBot& Bot = GetLobby().Bots.AddDefaulted_GetRef();
		Bot.Team = Team;
		Bot.Difficulty = Difficulty;
	}
}

void ALobbyGameMode::RemoveBot(int32 BotIndex)
{
	if (!bStarting && GetLobby().Bots.IsValidIndex(BotIndex))
	{
		GetLobby().Bots.RemoveAt(BotIndex);
	}
}

void ALobbyGameMode::CycleBotDifficulty(int32 BotIndex)
{
	if (!bStarting && GetLobby().Bots.IsValidIndex(BotIndex))
	{
		EBotDifficulty& Difficulty = GetLobby().Bots[BotIndex].Difficulty;
		Difficulty = Difficulty == EBotDifficulty::Hard ? EBotDifficulty::Easy : static_cast<EBotDifficulty>(static_cast<uint8>(Difficulty) + 1);
	}
}

void ALobbyGameMode::CycleBotVehicle(int32 BotIndex)
{
	const int32 NumVehicles = GetDefault<URoomSettings>()->Vehicles.Num();
	if (!bStarting && NumVehicles > 0 && GetLobby().Bots.IsValidIndex(BotIndex))
	{
		int32& VehicleIndex = GetLobby().Bots[BotIndex].VehicleIndex;
		VehicleIndex = (VehicleIndex + 1) % NumVehicles;
	}
}

void ALobbyGameMode::SelectMap(int32 MapIndex)
{
	if (!bStarting && GetDefault<URoomSettings>()->Maps.IsValidIndex(MapIndex))
	{
		GetLobby().MapIndex = MapIndex;
	}
}

void ALobbyGameMode::SelectMode(EMatchMode Mode)
{
	if (!bStarting)
	{
		GetLobby().Mode = Mode;
	}
}

void ALobbyGameMode::CycleRounds()
{
	constexpr int32 Step = 5;
	constexpr int32 MostRounds = 20;
	if (!bStarting)
	{
		int32& Rounds = GetLobby().Rounds;
		Rounds = Rounds >= MostRounds ? Step : Rounds + Step;
	}
}

FString ALobbyGameMode::GetMatchURL() const
{
	const TArray<FRoomMap>& Maps = GetDefault<URoomSettings>()->Maps;
	const ALobbyGameState& Lobby = GetLobby();
	if (!Maps.IsValidIndex(Lobby.MapIndex))
	{
		return FString();
	}
	const auto ListBots = [&Lobby](ETeam Team)
	{
		return FString::JoinBy(Lobby.GetBots(Team), TEXT(","), [&Lobby](int32 Index)
		{
			const FLobbyBot& Bot = Lobby.Bots[Index];
			return FString::Printf(TEXT("%s-%d"), *StaticEnum<EBotDifficulty>()->GetNameStringByValue(static_cast<int64>(Bot.Difficulty)), Bot.VehicleIndex);
		});
	};
	return FString::Printf(TEXT("%s?Mode=%s?Rounds=%d?RedBots=%s?BlueBots=%s"), *Maps[Lobby.MapIndex].Map.GetLongPackageName(),
		*StaticEnum<EMatchMode>()->GetNameStringByValue(static_cast<int64>(Lobby.Mode)), Lobby.Rounds, *ListBots(ETeam::Red), *ListBots(ETeam::Blue));
}

void ALobbyGameMode::StartMatch()
{
	const FString URL = GetMatchURL();
	if (bStarting || URL.IsEmpty() || !GetLobby().GetStartProblem().IsEmpty())
	{
		return;
	}
	bStarting = GetWorld()->ServerTravel(URL);
	if (bStarting)
	{
		GetGameInstance()->GetSubsystem<URoomSubsystem>()->LockRoom();
	}
}
