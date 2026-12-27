#include "ArtilleryGameState.h"

#include "WindComponent.h"

AArtilleryGameState::AArtilleryGameState()
{
	Wind = CreateDefaultSubobject<UWindComponent>(TEXT("Wind"));
}
