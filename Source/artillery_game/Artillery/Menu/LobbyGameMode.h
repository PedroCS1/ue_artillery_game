#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LobbyGameMode.generated.h"

class AArtilleryPlayerState;
class ALobbyGameState;
enum class EBotDifficulty : uint8;
enum class EMatchMode : uint8;
enum class ETeam : uint8;

/** The room before a match. Exists only on the host, so anything called on it directly is a host's choice. */
UCLASS()
class ALobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALobbyGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/** Moves a player to a team that has room for them. */
	void JoinTeam(AArtilleryPlayerState& Player, ETeam Team);

	/** Does nothing if the team is full. */
	void AddBot(ETeam Team, EBotDifficulty Difficulty);
	void RemoveBot(int32 BotIndex);

	/** Easy, Medium, Hard, then Easy again. */
	void CycleBotDifficulty(int32 BotIndex);

	/** The next vehicle in the room settings, then the first again. */
	void CycleBotVehicle(int32 BotIndex);

	void SelectMap(int32 MapIndex);
	void SelectMode(EMatchMode Mode);

	/** 5, 10, 15, 20, then 5 again. */
	void CycleRounds();

	/** Takes everyone to the chosen map. Does nothing until the room is ready. */
	void StartMatch();

	/** The address of the chosen map, with the mode and bots as options. */
	FString GetMatchURL() const;

protected:
	virtual void BeginPlay() override;

	/** Nobody has a tank in the lobby. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}

private:
	ALobbyGameState& GetLobby() const;

	/** The smaller team. If both are full, a bot gives up its place. */
	ETeam MakePlaceForPlayer();

	bool bStarting = false;
};
