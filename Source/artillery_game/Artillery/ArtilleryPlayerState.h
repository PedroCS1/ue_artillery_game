#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "ArtilleryPlayerState.generated.h"

UENUM(BlueprintType)
enum class ETeam : uint8
{
	None,
	Blue,
	Red
};

/** What everyone knows about a player or bot. */
UCLASS()
class AArtilleryPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Set by the server. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Team")
	ETeam Team = ETeam::None;

	/** Server only: the number of the last turn this player had. 0 if they have not played yet. */
	int32 LastTurnNumber = 0;
};
