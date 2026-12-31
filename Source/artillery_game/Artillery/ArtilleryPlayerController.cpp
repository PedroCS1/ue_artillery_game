#include "ArtilleryPlayerController.h"

#include "ArtilleryCameraManager.h"
#include "ArtilleryGameState.h"
#include "DestructibleTerrain.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "InputActionValue.h"
#include "RoomSubsystem.h"
#include "SceneController.h"
#include "Widgets/SViewport.h"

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
		// Dragging needs a cursor that is visible and moves. Game-only input hides and freezes it.
		SetShowMouseCursor(true);
		FInputModeGameAndUI InputMode;
		// The menus leave the keyboard and mouse with their widgets.
		InputMode.SetWidgetToFocus(GetWorld()->GetGameViewport()->GetGameViewportWidget());
		InputMode.SetHideCursorDuringCapture(false);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::LockOnCapture);
		SetInputMode(InputMode);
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

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(InputComponent);
	InputComponent->BindKey(EKeys::T, IE_Pressed, this, &ThisClass::ToggleTerrainView);
	Input->BindAction(CameraFocusAction, ETriggerEvent::Started, this, &ThisClass::OnFocusPressed);
	Input->BindAction(CameraFocusAction, ETriggerEvent::Completed, this, &ThisClass::OnFocusReleased);
	Input->BindAction(CameraDragAction, ETriggerEvent::Started, this, &ThisClass::OnDragStarted);
	Input->BindAction(CameraDragAction, ETriggerEvent::Triggered, this, &ThisClass::OnDragged);
	Input->BindAction(CameraDragAction, ETriggerEvent::Completed, this, &ThisClass::OnDragEnded);
	Input->BindAction(CameraZoomAction, ETriggerEvent::Triggered, this, &ThisClass::OnZoom);
}

void AArtilleryPlayerController::ToggleTerrainView()
{
	const AArtilleryGameState* State = GetWorld()->GetGameState<AArtilleryGameState>();
	const ASceneController* Scene = State ? State->SceneController.Get() : nullptr;
	if (!Scene)
	{
		return;
	}

	bTerrainCutaway = !bTerrainCutaway;
	TOptional<double> PlaneY;
	if (bTerrainCutaway)
	{
		PlaneY = GetPawn() ? GetPawn()->GetActorLocation().Y : 0.0;
	}
	else
	{
		for (const TWeakObjectPtr<AActor>& Entry : CutawayHiddenActors)
		{
			if (AActor* Actor = Entry.Get())
			{
				HiddenActors.RemoveSingleSwap(Actor);
			}
		}
		CutawayHiddenActors.Reset();
	}

	for (AActor* Actor : Scene->ActorsToHide)
	{
		if (!IsValid(Actor))
		{
			continue;
		}
		if (ADestructibleTerrain* Terrain = Cast<ADestructibleTerrain>(Actor))
		{
			Terrain->SetCutaway(PlaneY);
		}
		else if (bTerrainCutaway && !HiddenActors.Contains(Actor))
		{
			HiddenActors.Add(Actor);
			CutawayHiddenActors.Add(Actor);
		}
	}
}

void AArtilleryPlayerController::OnFocusPressed()
{
	// During the player's own turn the same key charges the shot, and the camera must follow the shell after it.
	const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>();
	const bool bMyTurn = GameState && GameState->GetTurn().Phase == ETurnPhase::Acting
		&& GameState->GetTurn().Player == PlayerState;
	if (!bMyTurn)
	{
		GetSideCamera()->SetFocusingPlayer(true);
	}
}

void AArtilleryPlayerController::OnFocusReleased()
{
	GetSideCamera()->SetFocusingPlayer(false);
}

void AArtilleryPlayerController::OnDragStarted()
{
	if (GetMousePosition(DragPosition.X, DragPosition.Y))
	{
		GetSideCamera()->SetDragging(true);
	}
}

void AArtilleryPlayerController::OnDragged()
{
	FVector2D Position;
	if (GetMousePosition(Position.X, Position.Y))
	{
		GetSideCamera()->Drag(DragPosition, Position);
		DragPosition = Position;
	}
}

void AArtilleryPlayerController::OnDragEnded()
{
	GetSideCamera()->SetDragging(false);
}

void AArtilleryPlayerController::OnZoom(const FInputActionValue& Value)
{
	GetSideCamera()->AddZoom(Value.Get<float>());
}

AArtilleryCameraManager* AArtilleryPlayerController::GetSideCamera() const
{
	return CastChecked<AArtilleryCameraManager>(PlayerCameraManager);
}
