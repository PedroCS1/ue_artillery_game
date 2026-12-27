#include "ShellMovementComponent.h"

void UShellMovementComponent::SetWind(const FVector& NewWind)
{
	Wind = NewWind;

	// Shells are held in the side-view plane, unless the wind is meant to push them out of it.
	SetPlaneConstraintEnabled(FMath::IsNearlyZero(Wind.Y));
}

FVector UShellMovementComponent::ComputeAcceleration(const FVector& InVelocity, float DeltaTime) const
{
	return Super::ComputeAcceleration(InVelocity, DeltaTime) + Wind;
}
