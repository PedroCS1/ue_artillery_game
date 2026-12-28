#include "ArtilleryCameraManager.h"

#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "ProjectileBase.h"
#include "TankPawn.h"
#include "WeaponComponent.h"

void AArtilleryCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	// The controller is the view target until it has a pawn. Following it would start the camera in the wrong place.
	if (!IsValid(OutVT.Target) || OutVT.Target->IsA<AController>())
	{
		Super::UpdateViewTarget(OutVT, DeltaTime);
		return;
	}

	const AActor* Shot = FindShotToFollow(DeltaTime);
	const FVector TargetLocation = (Shot ? Shot : OutVT.Target.Get())->GetActorLocation();
	FollowLocation = bHasFollowLocation
		? FMath::VInterpTo(FollowLocation, TargetLocation, DeltaTime, Shot ? ShotFollowSpeed : FollowSpeed)
		: TargetLocation;
	bHasFollowLocation = true;

	OutVT.POV.Rotation = FRotator(-DownwardTilt, -90.0f, 0.0f);
	OutVT.POV.Location = FollowLocation + FVector(0.0, 0.0, HeightOffset) - OutVT.POV.Rotation.Vector() * Distance;
	OutVT.POV.FOV = FieldOfView;
}

const AActor* AArtilleryCameraManager::FindShotToFollow(float DeltaTime)
{
	IdleTime = IsPlayerActing() ? 0.0f : IdleTime + DeltaTime;

	const AActor* OtherShot = nullptr;
	for (TActorIterator<AProjectileBase> It(GetWorld()); It; ++It)
	{
		if (It->GetInstigator() && It->GetInstigator() == ViewTarget.Target)
		{
			return *It;
		}
		if (!It->HasImpacted())
		{
			OtherShot = *It;
		}
	}

	if (IdleTime < IdleTimeToWatchOthers)
	{
		WatchedShot = nullptr;
	}
	else if (!WatchedShot.IsValid())
	{
		WatchedShot = OtherShot;
	}
	return WatchedShot.Get();
}

bool AArtilleryCameraManager::IsPlayerActing()
{
	const ATankPawn* Tank = Cast<ATankPawn>(ViewTarget.Target);
	if (!Tank)
	{
		return false;
	}
	const bool bAimed = Tank->GetAimAngle() != LastAimAngle;
	LastAimAngle = Tank->GetAimAngle();
	return bAimed || !Tank->GetVelocity().IsNearlyZero(1.0) || Tank->GetWeapon()->GetState() == EWeaponState::Charging;
}
