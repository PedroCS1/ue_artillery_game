#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MenuGameMode.generated.h"

/** The main menu map. */
UCLASS()
class AMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMenuGameMode();

protected:
	virtual void BeginPlay() override;

	/** Nobody has a tank in the menu. */
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}
};
