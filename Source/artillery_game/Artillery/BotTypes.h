#pragma once

#include "CoreMinimal.h"
#include "BotTypes.generated.h"

UENUM(BlueprintType)
enum class EBotDifficulty : uint8
{
	Easy,
	Medium,
	Hard
};

/** How one difficulty level plays. */
USTRUCT(BlueprintType)
struct FBotSettings
{
	GENERATED_BODY()

	/** Chance of missing on purpose, rolled for each shot. 0 never misses, 1 always misses. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot", meta = (ClampMin = 0, ClampMax = 1))
	float MissChance = 0.0f;

	/** Chance to use one remaining inventory entry when starting a shot. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot", meta = (ClampMin = 0, ClampMax = 1))
	float ItemUseChance = 0.5f;

	/** Nearest and furthest a miss is aimed from the target, in cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot")
	FVector2D MissDistance = FVector2D(200.0, 500.0);

	/** Shortest and longest pause before acting, in seconds. */
	UPROPERTY(EditDefaultsOnly, Category = "Bot")
	FVector2D ThinkTime = FVector2D(1.0, 2.0);
};
