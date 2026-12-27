#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "ArtilleryGameMode.generated.h"

/** Server-side match rules. Turns, teams and win conditions will be added here. */
UCLASS()
class AArtilleryGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AArtilleryGameMode();
};
