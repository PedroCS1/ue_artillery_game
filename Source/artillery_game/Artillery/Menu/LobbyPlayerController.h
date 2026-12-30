#pragma once

#include "CoreMinimal.h"
#include "MenuPlayerController.h"
#include "LobbyPlayerController.generated.h"

enum class ETeam : uint8;

/** Sends a player's own choices in the lobby to the host. */
UCLASS()
class ALobbyPlayerController : public AMenuPlayerController
{
	GENERATED_BODY()

public:
	ALobbyPlayerController();

	UFUNCTION(Server, Reliable)
	void ServerSetReady(bool bReady);

	UFUNCTION(Server, Reliable)
	void ServerJoinTeam(ETeam Team);

	UFUNCTION(Server, Reliable)
	void ServerSetVehicle(int32 VehicleIndex);

	virtual void ClientReturnToMainMenuWithTextReason_Implementation(const FText& ReturnReason) override;

protected:
	virtual void BeginPlay() override;
};
