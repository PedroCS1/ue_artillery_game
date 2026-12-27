#include "ArtilleryGameMode.h"

#include "ArtilleryGameState.h"
#include "ArtilleryHUD.h"
#include "ArtilleryPlayerController.h"
#include "TankPawn.h"

AArtilleryGameMode::AArtilleryGameMode()
{
	DefaultPawnClass = ATankPawn::StaticClass();
	PlayerControllerClass = AArtilleryPlayerController::StaticClass();
	GameStateClass = AArtilleryGameState::StaticClass();
	HUDClass = AArtilleryHUD::StaticClass();
}
