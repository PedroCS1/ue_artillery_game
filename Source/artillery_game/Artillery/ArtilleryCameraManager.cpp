#include "ArtilleryCameraManager.h"

#include "ArtilleryGameState.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerState.h"
#include "ProjectileBase.h"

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
	FollowLocation = bHasFollowLocation
		? FMath::VInterpTo(FollowLocation, TargetLocation, DeltaTime, bActing ? FollowSpeed : ShotFollowSpeed)
		: TargetLocation;
	bHasFollowLocation = true;

	OutVT.POV.Rotation = FRotator(-DownwardTilt, -90.0f, 0.0f);
	OutVT.POV.Location = FollowLocation + FVector(0.0, 0.0, HeightOffset) - OutVT.POV.Rotation.Vector() * Distance;
	OutVT.POV.FOV = FieldOfView;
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
