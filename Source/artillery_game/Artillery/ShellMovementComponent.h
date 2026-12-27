#pragma once

#include "CoreMinimal.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "ShellMovementComponent.generated.h"

/** Projectile movement with wind added to gravity. */
UCLASS()
class UShellMovementComponent : public UProjectileMovementComponent
{
	GENERATED_BODY()

public:
	void SetWind(const FVector& NewWind);

protected:
	virtual FVector ComputeAcceleration(const FVector& InVelocity, float DeltaTime) const override;

private:
	FVector Wind = FVector::ZeroVector;
};
