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
	DOREPLIFETIME_CONDITION(AArtilleryPlayerState, Inventory, COND_OwnerOnly);
}

bool AArtilleryPlayerState::HasItem(EShotItem Item) const
{
	return Item != EShotItem::None && Inventory.Contains(Item);
}

void AArtilleryPlayerState::ResetInventory()
{
	check(HasAuthority());
	Delay = 0;
	Inventory = GetClass()->GetDefaultObject<AArtilleryPlayerState>()->Inventory;
	ForceNetUpdate();
}

bool AArtilleryPlayerState::ConsumeItem(EShotItem Item)
{
	if (!HasAuthority() || Item == EShotItem::None || Inventory.RemoveSingle(Item) == 0)
	{
		return false;
	}
	switch (Item)
	{
	case EShotItem::Dual:  Delay += DualDelay; break;
	case EShotItem::Spade: Delay += SpadeDelay; break;
	default: break;
	}
	ForceNetUpdate();
	return true;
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
