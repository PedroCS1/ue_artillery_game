#pragma once

#include "CoreMinimal.h"
#include "VehicleStats.generated.h"

/** What makes one vehicle different from another. 1 is the standard tank, and 1.5 is half as much again. */
USTRUCT(BlueprintType)
struct FVehicleStats
{
	GENERATED_BODY()

	/** Damage taken is divided by this. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = 0.1))
	float Armor = 1.0f;

	/** Multiplies the damage of its shells. Not related to the power bar, which sets how far they fly. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = 0.1))
	float Attack = 1.0f;

	/** Multiplies the radius and the depth of its craters. Their walls stay equally steep. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = 0.1))
	float Digging = 1.0f;

	/** Multiplies the driving speed, and how far it can drive each turn. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = 0.1))
	float Speed = 1.0f;
};
