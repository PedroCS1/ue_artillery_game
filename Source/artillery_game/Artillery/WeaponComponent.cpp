#include "WeaponComponent.h"

#include "ArtilleryGameState.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "ProjectileBase.h"
#include "Sound/SoundBase.h"
#include "TankPawn.h"
#include "UObject/ConstructorHelpers.h"
#include "WindComponent.h"

UWeaponComponent::UWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
	static ConstructorHelpers::FObjectFinder<USoundBase> Shot(TEXT("/Game/Artillery/Audio/S_TankShot.S_TankShot"));
	ShotSound = Shot.Object;
}

void UWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (State == EWeaponState::Charging && CastChecked<APawn>(GetOwner())->IsLocallyControlled())
	{
		Power = FMath::Min(Power + DeltaTime / ChargeTime, ChargeLimit);
		if (Power >= ChargeLimit)
		{
			ReleaseCharge();
		}
	}
}

void UWeaponComponent::StartCharge(float FireAtPower)
{
	if (State == EWeaponState::Ready)
	{
		State = EWeaponState::Charging;
		Power = 0.0f;
		ChargeLimit = FMath::Clamp(FireAtPower, 0.0f, 1.0f);
		if (!GetOwner()->HasAuthority())
		{
			ServerStartCharge();
		}
	}
}

void UWeaponComponent::ReleaseCharge()
{
	if (State != EWeaponState::Charging)
	{
		return;
	}
	// The latest aim may still be waiting to be sent. It has to arrive before the shot.
	CastChecked<ATankPawn>(GetOwner())->FlushAimToServer();

	if (!GetOwner()->HasAuthority())
	{
		State = EWeaponState::Locked;
	}
	ServerFire(Power);
}

void UWeaponComponent::ResetForTurn()
{
	State = EWeaponState::Ready;
	Power = 0.0f;
}

void UWeaponComponent::Lock()
{
	if (State != EWeaponState::Locked)
	{
		State = EWeaponState::Locked;
		Power = 0.0f;
	}
}

void UWeaponComponent::ServerStartCharge_Implementation()
{
	if (State == EWeaponState::Ready)
	{
		State = EWeaponState::Charging;
	}
}

void UWeaponComponent::ServerFire_Implementation(float FiredPower)
{
	if (State != EWeaponState::Charging || !FMath::IsFinite(FiredPower))
	{
		return;
	}
	State = EWeaponState::Locked;
	Power = FMath::Clamp(FiredPower, 0.0f, 1.0f);
	SpawnProjectile();
}

float UWeaponComponent::GetShellRadius() const
{
	return ProjectileClass.GetDefaultObject()->GetRadius();
}

float UWeaponComponent::GetShellGravityScale() const
{
	return ProjectileClass.GetDefaultObject()->GetGravityScale();
}

void UWeaponComponent::SpawnProjectile()
{
	ATankPawn* Tank = CastChecked<ATankPawn>(GetOwner());
	const FTransform Muzzle = Tank->GetLaunchTransform();
	const float Speed = GetLaunchSpeed(Power);

	AProjectileBase* Projectile = GetWorld()->SpawnActorDeferred<AProjectileBase>(
		ProjectileClass, Muzzle, Tank, Tank, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);

	FProjectileLaunch Launch;
	Launch.Location = Muzzle.GetLocation();
	Launch.Velocity = Muzzle.GetRotation().GetForwardVector() * Speed;
	Launch.Wind = GetWorld()->GetGameStateChecked<AArtilleryGameState>()->GetWind()->GetWind();
	Projectile->Launch(Launch);
	Projectile->ApplyStats(Tank->GetStats());
	OnShotFired.Broadcast(*Projectile);
	Projectile->FinishSpawning(Muzzle);
	MulticastPlayShotSound(Muzzle.GetLocation());
}

void UWeaponComponent::MulticastPlayShotSound_Implementation(FVector_NetQuantize Location)
{
	if (ShotSound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ShotSound, Location);
	}
}
