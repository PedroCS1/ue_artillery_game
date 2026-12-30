#pragma once

#include "CoreMinimal.h"
#include "ArtilleryPlayerState.h"
#include "BotTypes.h"
#include "GameFramework/GameStateBase.h"
#include "MatchTypes.h"
#include "LobbyGameState.generated.h"

/** A place in a team that the host gave to a bot. */
USTRUCT()
struct FLobbyBot
{
	GENERATED_BODY()

	UPROPERTY()
	ETeam Team = ETeam::None;

	UPROPERTY()
	EBotDifficulty Difficulty = EBotDifficulty::Medium;

	/** Index into the vehicles in the room settings. */
	UPROPERTY()
	int32 VehicleIndex = 0;
};

/** What everyone in a room can see. Only the lobby game mode changes it. */
UCLASS()
class ALobbyGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	static constexpr int32 TeamSize = 4;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated)
	FString RoomCode;

	/** Index into the maps in the room settings. */
	UPROPERTY(Replicated)
	int32 MapIndex = 0;

	UPROPERTY(Replicated)
	EMatchMode Mode = EMatchMode::Score;

	/** Length of a Score match. */
	UPROPERTY(Replicated)
	int32 Rounds = 10;

	/** The bots of both teams, in the order they were added. */
	UPROPERTY(Replicated)
	TArray<FLobbyBot> Bots;

	/** The team's players, oldest first. */
	TArray<AArtilleryPlayerState*> GetPlayers(ETeam Team) const;

	/** Indices into Bots. */
	TArray<int32> GetBots(ETeam Team) const;

	/** Players and bots. */
	int32 GetTeamCount(ETeam Team) const { return GetPlayers(Team).Num() + GetBots(Team).Num(); }

	/** Why the match cannot start yet. Empty if it can. */
	FText GetStartProblem() const;
};
