#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TankMovementComponent.generated.h"

/**
 * Character movement locked to the side-view (XZ) plane, always settling on facing left or right.
 * Spends the tank's movement allowance, on the server and in the owner's prediction alike.
 */
UCLASS()
class UTankMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UTankMovementComponent();

	virtual float GetMaxSpeed() const override;

protected:
	virtual FRotator ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const override;
	virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;
};
