#pragma once

#include "CoreMinimal.h"
#include "ArtilleryPlayerState.h"
#include "MatchTypes.generated.h"

UENUM(BlueprintType)
enum class EMatchMode : uint8
{
	/** Destroyed tanks return on their player's next turn. The team with the most points after the last round wins. */
	Score,
	/** Destroyed tanks stay out. The last team with a tank wins. */
	Deathmatch
};

/** The rules of the match and how it is going. */
USTRUCT(BlueprintType)
struct FMatchInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	EMatchMode Mode = EMatchMode::Score;

	/** The round being played, from 1. In a round both teams get the same number of turns, enough for everyone to play. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 Round = 1;

	/** How many rounds a Score match has. 0 if it never ends. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 Rounds = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 BlueScore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	int32 RedScore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Match")
	bool bEnded = false;

	/** Set when the match has ended. None is a draw. */
	UPROPERTY(BlueprintReadOnly, Category = "Match")
	ETeam Winner = ETeam::None;
};
