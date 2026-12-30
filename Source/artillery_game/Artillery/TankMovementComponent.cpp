#include "TankMovementComponent.h"

#include "TankPawn.h"

UTankMovementComponent::UTankMovementComponent()
{
	SetPlaneConstraintEnabled(true);
	SetPlaneConstraintNormal(FVector::YAxisVector);

	MaxWalkSpeed = 200.0f;
	MaxAcceleration = 800.0f;
	BrakingDecelerationWalking = 1200.0f;
	AirControl = 0.0f;
	SetWalkableFloorAngle(55.0f);
	// Without this, horizontal speed is kept on slopes and tanks climb faster than they drive.
	bMaintainHorizontalGroundVelocity = false;

	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.0f, 720.0f, 0.0f);
}

FRotator UTankMovementComponent::ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const
{
	// With no input, finish turning to the nearest side. The default stops part-way, leaving the tank facing the camera.
	// Input is ignored in the same way outside of the tank's turn.
	const ATankPawn* Tank = Cast<ATankPawn>(CharacterOwner);
	const bool bUseInput = !FMath::IsNearlyZero(Acceleration.X) && (!Tank || Tank->CanTurnAround());
	const double DirectionX = !bUseInput ? CurrentRotation.Vector().X : Acceleration.X;
	return FRotator(0.0, DirectionX >= 0.0 ? 0.0 : 180.0, 0.0);
}

float UTankMovementComponent::GetMaxSpeed() const
{
	// Limiting speed rather than input means a tank that cannot drive can still turn around to aim.
	const ATankPawn* Tank = Cast<ATankPawn>(CharacterOwner);
	if (!Tank)
	{
		return Super::GetMaxSpeed();
	}
	return Tank->CanDrive() ? Super::GetMaxSpeed() * Tank->GetStats().Speed : 0.0f;
}

void UTankMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);

	// Falling is free. Moves replayed after a server correction were already paid for.
	ATankPawn* Tank = Cast<ATankPawn>(CharacterOwner);
	if (Tank && Tank->GetLocalRole() != ROLE_SimulatedProxy && !Tank->bClientUpdating && IsMovingOnGround())
	{
		Tank->SpendMovement(FVector::Dist(OldLocation, UpdatedComponent->GetComponentLocation()));
	}
}
