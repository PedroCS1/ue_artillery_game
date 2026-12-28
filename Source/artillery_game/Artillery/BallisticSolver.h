#pragma once

#include "CoreMinimal.h"

class ATankPawn;

struct FBallisticShot
{
	/** Barrel angle above the hull, in degrees. */
	float Angle = 0.0f;

	/** Power bar, from 0 to 1. */
	float Power = 0.0f;
};

/** Works out shots for a tank where it stands, in the current wind. Server only. */
namespace BallisticSolver
{
	/** The steepest shot whose first impact is the target. */
	TOptional<FBallisticShot> FindHit(const ATankPawn& Shooter, const ATankPawn& Target);

	/** The steepest shot through a point that does not hit any tank. */
	TOptional<FBallisticShot> FindMiss(const ATankPawn& Shooter, const FVector& Point);

	/** For when nothing can hit: lands as near as possible, without hitting another tank. */
	TOptional<FBallisticShot> FindNearest(const ATankPawn& Shooter, const ATankPawn& Target);
}
