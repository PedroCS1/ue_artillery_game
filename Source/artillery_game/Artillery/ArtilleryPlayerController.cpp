#include "ArtilleryPlayerController.h"

#include "ArtilleryCameraManager.h"
#include "ArtilleryGameState.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "RoomSubsystem.h"

namespace
{
	/** The host closes the match for everyone, so it leaves after the others. */
	constexpr double HostExtraTime = 2.0;
}

AArtilleryPlayerController::AArtilleryPlayerController()
{
	PlayerCameraManagerClass = AArtilleryCameraManager::StaticClass();
}

void AArtilleryPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		// The menus leave the keyboard and mouse with their widgets.
		SetInputMode(FInputModeGameOnly());
	}
}

void AArtilleryPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>();
	if (!GameState || !GameState->GetMatch().bEnded || bLeaving)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (MenuTime == 0.0)
	{
		MenuTime = Now + ResultTime + (HasAuthority() ? HostExtraTime : 0.0);
	}
	else if (Now >= MenuTime)
	{
		bLeaving = true;
		GetGameInstance()->GetSubsystem<URoomSubsystem>()->LeaveRoom();
	}
}

float AArtilleryPlayerController::GetTimeUntilMenu() const
{
	return FMath::Max(MenuTime - GetWorld()->GetTimeSeconds(), 0.0);
}

void AArtilleryPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(TankMappingContext, 0);
	}
}
