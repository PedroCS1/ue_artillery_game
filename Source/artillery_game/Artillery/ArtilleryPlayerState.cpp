#include "ArtilleryPlayerState.h"

#include "Net/UnrealNetwork.h"

void AArtilleryPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AArtilleryPlayerState, Team);
}
