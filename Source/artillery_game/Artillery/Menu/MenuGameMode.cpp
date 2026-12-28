#include "MenuGameMode.h"

#include "Engine/GameInstance.h"
#include "MenuPlayerController.h"
#include "RoomSubsystem.h"

AMenuGameMode::AMenuGameMode()
{
	PlayerControllerClass = AMenuPlayerController::StaticClass();
	DefaultPawnClass = nullptr;
}

void AMenuGameMode::BeginPlay()
{
	Super::BeginPlay();
	GetGameInstance()->GetSubsystem<URoomSubsystem>()->CloseRoom();
}
