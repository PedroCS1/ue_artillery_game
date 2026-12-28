#include "BallisticSolver.h"

#include "ArtilleryGameState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "ProjectileBase.h"
#include "TankPawn.h"
#include "WeaponComponent.h"
#include "WindComponent.h"

namespace
{
	constexpr float AngleStep = 0.5f;
	constexpr float PathTimeStep = 0.05f;
	constexpr float MaxPathTime = 20.0f;

	struct FImpact
	{
		FVector Location = FVector::ZeroVector;
		const AActor* Actor = nullptr;
	};

	FVector GetShellAcceleration(const ATankPawn& Shooter)
	{
		const UWorld* World = Shooter.GetWorld();
		const FVector Gravity(0.0, 0.0, World->GetGravityZ() * Shooter.GetWeapon()->GetShellGravityScale());
		return Gravity + World->GetGameStateChecked<AArtilleryGameState>()->GetWind()->GetWind();
	}

	/** Follows the shell's path to the first thing it would hit. */
	FImpact Simulate(const ATankPawn& Shooter, const FBallisticShot& Shot)
	{
		const UWorld* World = Shooter.GetWorld();
		const UWeaponComponent* Weapon = Shooter.GetWeapon();
		const FTransform Muzzle = Shooter.GetLaunchTransformAt(Shot.Angle);
		const FVector Start = Muzzle.GetLocation();
		const FVector Velocity = Muzzle.GetRotation().GetForwardVector() * Weapon->GetLaunchSpeed(Shot.Power);
		const FVector Acceleration = GetShellAcceleration(Shooter);
		const double KillZ = World->GetWorldSettings()->KillZ;

		// The same collision as the shell itself.
		FCollisionResponseContainer Responses(ECR_Ignore);
		Responses.SetResponse(ECC_WorldStatic, ECR_Block);
		Responses.SetResponse(ECC_WorldDynamic, ECR_Block);
		Responses.SetResponse(ECC_Pawn, ECR_Block);
		const FCollisionResponseParams ResponseParams(Responses);
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BallisticSolver), false, &Shooter);
		for (TActorIterator<AProjectileBase> It(World); It; ++It)
		{
			QueryParams.AddIgnoredActor(*It);
		}
		const FCollisionShape Shell = FCollisionShape::MakeSphere(Weapon->GetShellRadius());

		FVector From = Start;
		for (float Time = PathTimeStep; Time <= MaxPathTime && From.Z > KillZ; Time += PathTimeStep)
		{
			const FVector To = Start + Velocity * Time + 0.5 * Acceleration * Time * Time;
			FHitResult Hit;
			if (World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_WorldDynamic, Shell, QueryParams, ResponseParams))
			{
				return { Hit.Location, Hit.GetActor() };
			}
			From = To;
		}
		return { From, nullptr };
	}

	/** Tries the steepest angle first, because high arcs look best. Each angle has at most one power that passes through the point. */
	TOptional<FBallisticShot> FindSteepestThrough(const ATankPawn& Shooter, const FVector& Point, TFunctionRef<bool(const FImpact&)> IsAccepted)
	{
		const FVector Acceleration = GetShellAcceleration(Shooter);

		for (float Angle = Shooter.GetMaxAimAngle(); Angle >= Shooter.GetMinAimAngle(); Angle -= AngleStep)
		{
			const FTransform Muzzle = Shooter.GetLaunchTransformAt(Angle);
			const FVector Direction = Muzzle.GetRotation().GetForwardVector();
			const FVector Normal(-Direction.Z, 0.0, Direction.X);
			const FVector Offset = Point - Muzzle.GetLocation();

			// Launch speed has no effect along the normal, so that axis alone gives the flight time.
			const double NormalAcceleration = Acceleration | Normal;
			if (FMath::IsNearlyZero(NormalAcceleration))
			{
				continue;
			}
			const double TimeSquared = 2.0 * (Offset | Normal) / NormalAcceleration;
			if (TimeSquared <= UE_KINDA_SMALL_NUMBER)
			{
				continue;
			}
			const double Speed = ((Offset | Direction) - 0.5 * (Acceleration | Direction) * TimeSquared) / FMath::Sqrt(TimeSquared);

			const FBallisticShot Shot{ Angle, Shooter.GetWeapon()->GetPowerForSpeed(Speed) };
			if (Shot.Power >= 0.0f && Shot.Power <= 1.0f && IsAccepted(Simulate(Shooter, Shot)))
			{
				return Shot;
			}
		}
		return {};
	}
}

TOptional<FBallisticShot> BallisticSolver::FindHit(const ATankPawn& Shooter, const ATankPawn& Target)
{
	return FindSteepestThrough(Shooter, Target.GetActorLocation(),
		[&Target](const FImpact& Impact) { return Impact.Actor == &Target; });
}

TOptional<FBallisticShot> BallisticSolver::FindMiss(const ATankPawn& Shooter, const FVector& Point)
{
	return FindSteepestThrough(Shooter, Point,
		[](const FImpact& Impact) { return !Cast<ATankPawn>(Impact.Actor); });
}

TOptional<FBallisticShot> BallisticSolver::FindNearest(const ATankPawn& Shooter, const ATankPawn& Target)
{
	// Only a fallback, so a coarse search is enough.
	TOptional<FBallisticShot> Best;
	double BestDistance = TNumericLimits<double>::Max();
	for (float Angle = Shooter.GetMaxAimAngle(); Angle >= Shooter.GetMinAimAngle(); Angle -= 5.0f)
	{
		for (const float Power : { 0.5f, 0.75f, 1.0f })
		{
			const FBallisticShot Shot{ Angle, Power };
			const FImpact Impact = Simulate(Shooter, Shot);
			const bool bHitsOtherTank = Impact.Actor != &Target && Cast<ATankPawn>(Impact.Actor);
			const double Distance = FVector::Dist(Impact.Location, Target.GetActorLocation());
			if (!bHitsOtherTank && Distance < BestDistance)
			{
				BestDistance = Distance;
				Best = Shot;
			}
		}
	}
	return Best;
}
