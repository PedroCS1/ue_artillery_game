#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "RoomSettings.generated.h"

class ATankPawn;

/** A map the host can choose. It needs a player start for every tank. */
USTRUCT()
struct FRoomMap
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Map")
	FText Name;

	UPROPERTY(EditAnywhere, Category = "Map")
	TSoftObjectPtr<UWorld> Map;
};

/** A vehicle players can choose. */
USTRUCT()
struct FRoomVehicle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Vehicle")
	FText Name;

	UPROPERTY(EditAnywhere, Category = "Vehicle")
	TSoftClassPtr<ATankPawn> Vehicle;
};

/** What a room offers. Edited in Project Settings > Game > Rooms. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Rooms"))
class URoomSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Where players wait for each other. */
	UPROPERTY(Config, EditAnywhere, Category = "Room")
	TSoftObjectPtr<UWorld> LobbyMap;

	UPROPERTY(Config, EditAnywhere, Category = "Room")
	TArray<FRoomMap> Maps;

	UPROPERTY(Config, EditAnywhere, Category = "Room")
	TArray<FRoomVehicle> Vehicles;
};
