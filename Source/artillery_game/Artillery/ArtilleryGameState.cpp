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
}

void AArtilleryGameState::SetTurn(const FTurnInfo& NewTurn)
{
	Turn = NewTurn;
	// The game state is sent rarely. Clients should see the turn change together with the tank being unlocked.
	ForceNetUpdate();
}

float AArtilleryGameState::GetTurnTimeLeft() const
{
	return Turn.Phase == ETurnPhase::Acting ? FMath::Max(Turn.EndTime - GetServerWorldTimeSeconds(), 0.0) : 0.0f;
}
