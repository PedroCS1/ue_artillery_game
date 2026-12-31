#include "BotController.h"

#include "ArtilleryGameState.h"
#include "ArtilleryPlayerState.h"
#include "Engine/World.h"
#include "TankPawn.h"
#include "WeaponComponent.h"
#include "WindComponent.h"

namespace
{
	/** Limits driving, so a bot stuck against a wall still takes its shot. */
	constexpr int32 MaxDriveSteps = 10;
	constexpr double DriveStepTime = 0.5;
	constexpr int32 MaxMissTries = 8;
	constexpr double TargetMoveTolerance = 5.0;
}

ABotController::ABotController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = true;
}

void ABotController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ATankPawn* Tank = Cast<ATankPawn>(GetPawn());
	if (!Tank)
	{
		return;
	}
	UWeaponComponent* Weapon = Tank->GetWeapon();
	if (Weapon->GetState() != EWeaponState::Ready)
	{
		bTurnStarted = false;
		return;
	}
	if (!bTurnStarted)
	{
		BeginTurn();
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const ATankPawn* Target = Now >= ThinkUntil ? FindClosestEnemy(*Tank) : nullptr;
	if (!Target)
	{
		return;
	}

	// Turn to face the target, or keep driving towards it.
	const float Side = Target->GetActorLocation().X >= Tank->GetActorLocation().X ? 1.0f : -1.0f;
	if (Tank->GetActorForwardVector().X * Side <= 0.0 || Now < DriveUntil)
	{
		Plan.Reset();
		Tank->Drive(Side);
		return;
	}
	if (!Tank->IsSettled())
	{
		return;
	}

	const UWindComponent* Wind = GetWorld()->GetGameStateChecked<AArtilleryGameState>()->GetWind();
	if (Plan && (PlannedWind != Wind->GetWind() || !PlannedTarget.Equals(Target->GetActorLocation(), TargetMoveTolerance)))
	{
		Plan.Reset();
	}
	if (!Plan)
	{
		PlannedWind = Wind->GetWind();
		PlannedTarget = Target->GetActorLocation();
		if (!MakePlan(*Tank, *Target))
		{
			--DriveStepsLeft;
			DriveUntil = Now + DriveStepTime;
			return;
		}
	}

	if (Plan && Tank->AimTowards(Plan->Angle))
	{
		// Roll once when aim is settled. The weapon spends the entry only on fire.
		const auto* Player = GetPlayerState<AArtilleryPlayerState>();
		if (Player && !Player->Inventory.IsEmpty() && Weapon->GetSelectedItem() == EShotItem::None
			&& (Settings.ItemUseChance >= 1.0f || FMath::FRand() < Settings.ItemUseChance))
		{
			const int32 Index = FMath::RandHelper(Player->Inventory.Num());
			Weapon->ToggleItem(Player->Inventory[Index]);
		}
		Weapon->StartCharge(Plan->Power);
	}
}

void ABotController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	bTurnStarted = false;
}

void ABotController::BeginTurn()
{
	bTurnStarted = true;
	bWillMiss = FMath::FRand() < Settings.MissChance;
	ThinkUntil = GetWorld()->GetTimeSeconds() + FMath::FRandRange(Settings.ThinkTime.X, Settings.ThinkTime.Y);
	DriveUntil = 0.0;
	DriveStepsLeft = MaxDriveSteps;
	Plan.Reset();
}

bool ABotController::MakePlan(const ATankPawn& Tank, const ATankPawn& Target)
{
	Plan = BallisticSolver::FindHit(Tank, Target);
	bHasShotAtTarget = Plan.IsSet();
	if (!Plan)
	{
		if (DriveStepsLeft > 0 && Tank.CanDrive())
		{
			return false;
		}
		Plan = BallisticSolver::FindNearest(Tank, Target);
		return true;
	}

	// If every try would hit a tank, the bot takes the real shot.
	for (int32 Try = 0; bWillMiss && Try < MaxMissTries; ++Try)
	{
		const double Distance = FMath::FRandRange(Settings.MissDistance.X, Settings.MissDistance.Y);
		const FVector Point = Target.GetActorLocation() + FVector(FMath::RandBool() ? Distance : -Distance, 0.0, 0.0);
		if (const TOptional<FBallisticShot> Miss = BallisticSolver::FindMiss(Tank, Point))
		{
			Plan = Miss;
			break;
		}
	}
	return true;
}

ATankPawn* ABotController::FindClosestEnemy(const ATankPawn& Tank) const
{
	const AArtilleryPlayerState* Mine = GetPlayerState<AArtilleryPlayerState>();
	ATankPawn* Closest = nullptr;
	double ClosestDistance = TNumericLimits<double>::Max();
	for (const APlayerState* Player : GetWorld()->GetGameStateChecked<AArtilleryGameState>()->PlayerArray)
	{
		const AArtilleryPlayerState* Other = Cast<AArtilleryPlayerState>(Player);
		ATankPawn* Enemy = Other ? Cast<ATankPawn>(Other->GetPawn()) : nullptr;
		if (!Mine || !Enemy || Other->Team == Mine->Team)
		{
			continue;
		}
		const double Distance = FVector::DistSquared(Tank.GetActorLocation(), Enemy->GetActorLocation());
		if (Distance < ClosestDistance)
		{
			ClosestDistance = Distance;
			Closest = Enemy;
		}
	}
	return Closest;
}
