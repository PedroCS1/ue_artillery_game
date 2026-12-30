#include "ArtilleryPlayerState.h"

#include "Net/UnrealNetwork.h"

void AArtilleryPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AArtilleryPlayerState, Team);
	DOREPLIFETIME(AArtilleryPlayerState, VehicleIndex);
	DOREPLIFETIME(AArtilleryPlayerState, bReady);
	DOREPLIFETIME(AArtilleryPlayerState, bEliminated);
	DOREPLIFETIME(AArtilleryPlayerState, Delay);
}

void AArtilleryPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (AArtilleryPlayerState* NewState = Cast<AArtilleryPlayerState>(PlayerState))
	{
		NewState->Team = Team;
		NewState->VehicleIndex = VehicleIndex;
	}
}
