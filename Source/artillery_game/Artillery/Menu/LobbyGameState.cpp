#include "LobbyGameState.h"

#include "Net/UnrealNetwork.h"

#define LOCTEXT_NAMESPACE "Lobby"

void ALobbyGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALobbyGameState, RoomCode);
	DOREPLIFETIME(ALobbyGameState, MapIndex);
	DOREPLIFETIME(ALobbyGameState, Mode);
	DOREPLIFETIME(ALobbyGameState, Rounds);
	DOREPLIFETIME(ALobbyGameState, Bots);
}

TArray<AArtilleryPlayerState*> ALobbyGameState::GetPlayers(ETeam Team) const
{
	TArray<AArtilleryPlayerState*> Players;
	for (APlayerState* Player : PlayerArray)
	{
		AArtilleryPlayerState* State = Cast<AArtilleryPlayerState>(Player);
		if (State && State->Team == Team)
		{
			Players.Add(State);
		}
	}
	// Each machine receives the players in its own order. Ids are given out in the order players join.
	Players.Sort([](const AArtilleryPlayerState& A, const AArtilleryPlayerState& B) { return A.GetPlayerId() < B.GetPlayerId(); });
	return Players;
}

TArray<int32> ALobbyGameState::GetBots(ETeam Team) const
{
	TArray<int32> Indices;
	for (int32 Index = 0; Index < Bots.Num(); ++Index)
	{
		if (Bots[Index].Team == Team)
		{
			Indices.Add(Index);
		}
	}
	return Indices;
}

FText ALobbyGameState::GetStartProblem() const
{
	int32 NotReady = 0;
	for (const APlayerState* Player : PlayerArray)
	{
		const AArtilleryPlayerState* State = Cast<AArtilleryPlayerState>(Player);
		NotReady += State && !State->bReady ? 1 : 0;
	}
	if (GetTeamCount(ETeam::Red) == 0 || GetTeamCount(ETeam::Blue) == 0)
	{
		return LOCTEXT("EmptyTeam", "Both teams need at least one player or bot");
	}
	if (NotReady > 0)
	{
		return FText::Format(LOCTEXT("NotReady", "Waiting for {0} {0}|plural(one=player,other=players) to be ready"), NotReady);
	}
	return FText::GetEmpty();
}

#undef LOCTEXT_NAMESPACE
