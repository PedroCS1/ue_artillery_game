#include "ArtilleryCameraManager.h"

#include "ArtilleryGameState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "ProjectileBase.h"

void AArtilleryCameraManager::SetFocusingPlayer(bool bFocus)
{
	if (bFocusingPlayer && !bFocus)
	{
		ResumeFollowTime = GetWorld()->GetTimeSeconds() + ReturnDelay;
	}

	bFocusingPlayer = bFocus;
}

void AArtilleryCameraManager::SetDragging(bool bDrag)
{
	if (bDragging && !bDrag)
	{
		ResumeFollowTime = GetWorld()->GetTimeSeconds() + ReturnDelay;
	}

	bDragging = bDrag;
}

void AArtilleryCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	// The controller is the view target until it has a pawn. Following it would start the camera in the wrong place.
	// It is again after the player's tank is destroyed, but by then the camera knows where to be.
	if (!bHasFollowLocation && (!IsValid(OutVT.Target) || OutVT.Target->IsA<AController>()))
	{
		Super::UpdateViewTarget(OutVT, DeltaTime);
		return;
	}

	const AActor* Subject = FindSubject();
	if (Subject || !bHasFollowLocation)
	{
		// Before the first turn there is only the player's own tank to show.
		TargetLocation = (Subject ? Subject : OutVT.Target.Get())->GetActorLocation();
	}
	const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>();
	const bool bActing = GameState && GameState->GetTurn().Phase == ETurnPhase::Acting;
	const APawn* FocusedPawn = bFocusingPlayer ? GetOwningPlayerController()->GetPawn() : nullptr;
	if (!bHasFollowLocation)
	{
		FollowLocation = TargetLocation;
	}
	else if (FocusedPawn)
	{
		FollowLocation = FMath::VInterpTo(FollowLocation, FocusedPawn->GetActorLocation(), DeltaTime, FollowSpeed);
	}
	else if (!bDragging && GetWorld()->GetTimeSeconds() >= ResumeFollowTime)
	{
		FollowLocation = FMath::VInterpTo(FollowLocation, TargetLocation, DeltaTime, bActing ? FollowSpeed : ShotFollowSpeed);
	}
	bHasFollowLocation = true;
	Zoom = FMath::FInterpTo(Zoom, TargetZoom, DeltaTime, ZoomSpeed);

	OutVT.POV.Rotation = FRotator(-DownwardTilt, -90.0f, 0.0f);
	OutVT.POV.Location = FollowLocation + (FVector(0.0, 0.0, HeightOffset) - OutVT.POV.Rotation.Vector() * Distance) * Zoom;
	OutVT.POV.FOV = FieldOfView;
}

void AArtilleryCameraManager::Drag(const FVector2D& From, const FVector2D& To)
{
	if (bFocusingPlayer)
	{
		return;
	}
	const APlayerController* Controller = GetOwningPlayerController();
	const FPlane GameplayPlane(FollowLocation, FVector::YAxisVector);
	FVector FromStart, FromDirection, ToStart, ToDirection;
	if (Controller->DeprojectScreenPositionToWorld(From.X, From.Y, FromStart, FromDirection)
		&& Controller->DeprojectScreenPositionToWorld(To.X, To.Y, ToStart, ToDirection))
	{
		FollowLocation += FMath::RayPlaneIntersection(FromStart, FromDirection, GameplayPlane)
			- FMath::RayPlaneIntersection(ToStart, ToDirection, GameplayPlane);
	}
}

void AArtilleryCameraManager::AddZoom(float Notches)
{
	TargetZoom = FMath::Clamp(TargetZoom * FMath::Pow(ZoomStep, -Notches), MinZoom, MaxZoom);
}

const AActor* AArtilleryCameraManager::FindSubject() const
{
	const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>();
	if (!GameState)
	{
		return nullptr;
	}
	const FTurnInfo& Turn = GameState->GetTurn();
	if (Turn.Phase == ETurnPhase::Acting)
	{
		return Turn.Player ? Turn.Player->GetPawn() : nullptr;
	}
	if (Turn.Phase == ETurnPhase::ShotFlying)
	{
		// A shell that has landed may still be waiting to be removed.
		for (TActorIterator<AProjectileBase> It(GetWorld()); It; ++It)
		{
			if (!It->HasImpacted())
			{
				return *It;
			}
		}
	}
	return nullptr;
}
