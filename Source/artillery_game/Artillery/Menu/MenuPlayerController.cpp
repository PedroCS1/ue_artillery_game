#include "MenuPlayerController.h"

#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "MainMenuWidget.h"

AMenuPlayerController::AMenuPlayerController()
{
	ScreenClass = UMainMenuWidget::StaticClass();
	bShowMouseCursor = true;
	// The camera placed in the level is used instead of a pawn's.
	bAutoManageActiveCameraTarget = false;
}

void AMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	if (const TActorIterator<ACameraActor> Camera(GetWorld()); Camera)
	{
		SetViewTarget(*Camera);
	}
	Screen = CreateWidget<UUserWidget>(this, ScreenClass);
	Screen->AddToViewport();
	SetInputMode(FInputModeUIOnly());
}

void AMenuPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Screen)
	{
		Screen->RemoveFromParent();
		Screen = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}
