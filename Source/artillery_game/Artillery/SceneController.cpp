#include "SceneController.h"

#include "ArtilleryGameState.h"
#include "Engine/World.h"

void ASceneController::BeginPlay()
{
	Super::BeginPlay();
	if (AArtilleryGameState* State = GetWorld()->GetGameState<AArtilleryGameState>())
	{
		if (ensureMsgf(!State->SceneController.IsValid(), TEXT("Place only one Scene Controller per level.")))
		{
			State->SceneController = this;
		}
	}
}
