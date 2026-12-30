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

	/** Which vehicle from the room settings the player chose. INDEX_NONE uses the game mode's default pawn. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Room")
	int32 VehicleIndex = INDEX_NONE;

	/** Ready for the host to start the match. Only used in the lobby. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Room")
	bool bReady = false;

	/** Out of a Deathmatch: their tank was destroyed. Set by the server. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Match")
	bool bEliminated = false;

	/** Extra turns to wait before playing. No items add delay yet. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Turn")
	int32 Delay = 0;

	/** Server only: the number of the last turn this player had. 0 if they have not played yet. */
	int32 LastTurnNumber = 0;

protected:
	/** Keeps the choices made in the lobby when travelling to the match. */
	virtual void CopyProperties(APlayerState* PlayerState) override;
};
