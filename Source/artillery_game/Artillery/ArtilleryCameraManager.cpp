#include "ArtilleryCameraManager.h"

#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "ProjectileBase.h"

void AArtilleryCameraManager::UpdateViewTarget(FTViewTarget& OutVT, float DeltaTime)
{
	// The controller is the view target until it has a pawn. Following it would start the camera in the wrong place.
	if (!IsValid(OutVT.Target) || OutVT.Target->IsA<AController>())
	{
		Super::UpdateViewTarget(OutVT, DeltaTime);
		return;
	}

	const AActor* Shot = FindOwnShot();
	const FVector TargetLocation = (Shot ? Shot : OutVT.Target.Get())->GetActorLocation();
	FollowLocation = bHasFollowLocation
		? FMath::VInterpTo(FollowLocation, TargetLocation, DeltaTime, FollowSpeed)
		: TargetLocation;
	bHasFollowLocation = true;

	OutVT.POV.Location = FollowLocation + FVector(0.0, Distance, HeightOffset);
	OutVT.POV.Rotation = FRotator(0.0f, -90.0f, 0.0f);
	OutVT.POV.FOV = FieldOfView;
}

const AActor* AArtilleryCameraManager::FindOwnShot() const
{
	for (TActorIterator<AProjectileBase> It(GetWorld()); It; ++It)
	{
		if (It->GetInstigator() && It->GetInstigator() == ViewTarget.Target)
		{
			return *It;
		}
	}
	return nullptr;
}
