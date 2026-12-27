#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "ArtilleryGameState.generated.h"

class UWindComponent;

/** Match state every player can see. */
UCLASS()
class AArtilleryGameState : public AGameState
{
	GENERATED_BODY()

public:
	AArtilleryGameState();

	UWindComponent* GetWind() const { return Wind; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wind")
	TObjectPtr<UWindComponent> Wind;
};
