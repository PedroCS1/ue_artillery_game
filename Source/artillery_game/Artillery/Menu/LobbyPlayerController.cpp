#include "LobbyPlayerController.h"

#include "ArtilleryPlayerState.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "LobbyGameMode.h"
#include "LobbyWidget.h"
#include "RoomSettings.h"
#include "RoomSubsystem.h"

ALobbyPlayerController::ALobbyPlayerController()
{
	ScreenClass = ULobbyWidget::StaticClass();
}

void ALobbyPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		GetGameInstance()->GetSubsystem<URoomSubsystem>()->HandleRoomEntered();
	}
}

void ALobbyPlayerController::ServerSetReady_Implementation(bool bReady)
{
	AArtilleryPlayerState* State = GetPlayerState<AArtilleryPlayerState>();
	State->bReady = bReady;
	State->ForceNetUpdate();
}

void ALobbyPlayerController::ServerJoinTeam_Implementation(ETeam Team)
{
	// Null if the request arrives while the match is loading.
	if (ALobbyGameMode* GameMode = GetWorld()->GetAuthGameMode<ALobbyGameMode>())
	{
		GameMode->JoinTeam(*GetPlayerState<AArtilleryPlayerState>(), Team);
	}
}

void ALobbyPlayerController::ServerSetVehicle_Implementation(int32 VehicleIndex)
{
	if (GetDefault<URoomSettings>()->Vehicles.IsValidIndex(VehicleIndex))
	{
		AArtilleryPlayerState* State = GetPlayerState<AArtilleryPlayerState>();
		State->VehicleIndex = VehicleIndex;
		State->ForceNetUpdate();
	}
}

void ALobbyPlayerController::ClientReturnToMainMenuWithTextReason_Implementation(const FText& ReturnReason)
{
	GetGameInstance()->GetSubsystem<URoomSubsystem>()->SetMessage(ReturnReason);
	Super::ClientReturnToMainMenuWithTextReason_Implementation(ReturnReason);
}
