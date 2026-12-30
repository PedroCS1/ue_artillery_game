#include "ArtilleryGameState.h"

#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "WindComponent.h"

AArtilleryGameState::AArtilleryGameState()
{
	Wind = CreateDefaultSubobject<UWindComponent>(TEXT("Wind"));
}

void AArtilleryGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AArtilleryGameState, Turn);
	DOREPLIFETIME(AArtilleryGameState, Match);
}

void AArtilleryGameState::SetTurn(const FTurnInfo& NewTurn)
{
	Turn = NewTurn;
	// The game state is sent rarely. Clients should see the turn change together with the tank being unlocked.
	ForceNetUpdate();
}

void AArtilleryGameState::SetMatch(const FMatchInfo& NewMatch)
{
	Match = NewMatch;
	ForceNetUpdate();
}

int32 AArtilleryGameState::CountPlayersLeft(ETeam Team) const
{
	int32 Count = 0;
	for (const APlayerState* Player : PlayerArray)
	{
		const AArtilleryPlayerState* State = Cast<AArtilleryPlayerState>(Player);
		Count += State && State->Team == Team && !State->bEliminated && !State->IsOnlyASpectator() ? 1 : 0;
	}
	return Count;
}

float AArtilleryGameState::GetTurnTimeLeft() const
{
	return Turn.Phase == ETurnPhase::Acting ? FMath::Max(Turn.EndTime - GetServerWorldTimeSeconds(), 0.0) : 0.0f;
}
