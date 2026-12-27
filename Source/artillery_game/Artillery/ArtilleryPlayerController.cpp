#include "ArtilleryPlayerController.h"

#include "ArtilleryCameraManager.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"

AArtilleryPlayerController::AArtilleryPlayerController()
{
	PlayerCameraManagerClass = AArtilleryCameraManager::StaticClass();
}

void AArtilleryPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(TankMappingContext, 0);
	}
}
