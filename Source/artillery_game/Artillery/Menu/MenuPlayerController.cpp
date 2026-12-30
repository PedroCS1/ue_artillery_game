#include "MenuPlayerController.h"

#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "MainMenuWidget.h"
#include "UObject/ConstructorHelpers.h"

AMenuPlayerController::AMenuPlayerController()
{
	static ConstructorHelpers::FClassFinder<UMainMenuWidget> Menu(TEXT("/Game/Artillery/UI/WBP_MainMenu"));
	ScreenClass = Menu.Class;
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
	if (!ensure(ScreenClass))
	{
		return;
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
