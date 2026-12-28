#pragma once

#include "CoreMinimal.h"
#include "BotTypes.h"
#include "GameFramework/GameMode.h"
#include "ArtilleryGameMode.generated.h"

/**
 * Server-side match rules. Turns and win conditions will be added here.
 * Bots can be added at match start with the options ?EasyBots=1?MediumBots=1?HardBots=1.
 */
UCLASS()
class AArtilleryGameMode : public AGameMode
{
	GENERATED_BODY()

public:
	AArtilleryGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/** Adds one bot. False if the match is full. In the host's console: AddBot Hard */
	UFUNCTION(Exec, BlueprintCallable, Category = "Bots")
	bool AddBot(EBotDifficulty Difficulty);

	/** Fills every empty place with bots. In the host's console: FillWithBots Medium */
	UFUNCTION(Exec, BlueprintCallable, Category = "Bots")
	void FillWithBots(EBotDifficulty Difficulty);

	const FBotSettings& GetBotSettings(EBotDifficulty Difficulty) const;

protected:
	virtual void HandleMatchHasStarted() override;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings EasyBot;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings MediumBot;

	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	FBotSettings HardBot;

	/** How many bots of each level join when the match starts. The match options replace these numbers. */
	UPROPERTY(EditDefaultsOnly, Category = "Bots")
	TMap<EBotDifficulty, int32> StartingBots;

	/** Most tanks in a match, players and bots together. */
	UPROPERTY(EditDefaultsOnly, Category = "Match", meta = (ClampMin = 2))
	int32 MaxTanks = 8;

private:
	/** Puts a player or bot in the smaller team. */
	void AssignTeam(const AController& Controller);
};
