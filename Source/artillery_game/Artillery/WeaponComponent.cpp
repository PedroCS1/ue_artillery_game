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
	const EShotItem Item = SelectedItem;
	SelectedItem = EShotItem::None;
	ServerFire(Power, Item);
}

void UWeaponComponent::ToggleItem(EShotItem Item)
{
	const auto* Tank = CastChecked<ATankPawn>(GetOwner());
	const auto* Player = Tank->GetPlayerState<AArtilleryPlayerState>();
	if (State == EWeaponState::Ready && Tank->IsLocallyControlled()
		&& Player && Player->HasItem(Item))
	{
		SelectedItem = SelectedItem == Item ? EShotItem::None : Item;
	}
}

void UWeaponComponent::ResetForTurn()
{
	SelectedItem = EShotItem::None;
	State = EWeaponState::Ready;
	Power = 0.0f;
}

void UWeaponComponent::Lock()
{
	SelectedItem = EShotItem::None;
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

float UWeaponComponent::GetShellRadius() const
{
	return ProjectileClass.GetDefaultObject()->GetRadius();
}

float UWeaponComponent::GetShellGravityScale() const
{
	return ProjectileClass.GetDefaultObject()->GetGravityScale();
}

void UWeaponComponent::ServerFire_Implementation(float FiredPower, EShotItem RequestedItem)
{
	if (State != EWeaponState::Charging || !FMath::IsFinite(FiredPower))
	{
		return;
	}
	State = EWeaponState::Locked;
	Power = FMath::Clamp(FiredPower, 0.0f, 1.0f);

	ATankPawn* Tank = CastChecked<ATankPawn>(GetOwner());
	auto* Player = Tank->GetPlayerState<AArtilleryPlayerState>();
	const EShotItem Item = Player && Player->HasItem(RequestedItem)
		? RequestedItem : EShotItem::None;
	const FTransform Muzzle = Tank->GetLaunchTransform();
	AProjectileBase* First = GetWorld()->SpawnActorDeferred<AProjectileBase>(
		ProjectileClass, Muzzle, Tank, Tank, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!First)
	{
		// The existing turn timer will advance play. Keep the item.
		return;
	}
	const bool bSpade = Item == EShotItem::Spade;
	const float RadiusScale = bSpade ? FMath::Sqrt(FMath::Max(1.0f, SpadeAreaMultiplier)) : 1.0f;
	const float DepthScale = bSpade ? FMath::Max(1.0f, SpadeDepthMultiplier) : 1.0f;

	FProjectileLaunch Launch;
	Launch.Location = Muzzle.GetLocation();
	Launch.Wind = GetWorld()->GetGameStateChecked<AArtilleryGameState>()->GetWind()->GetWind();
	Launch.Velocity = Muzzle.GetRotation().GetForwardVector() * GetLaunchSpeed(Power);
	First->Launch(Launch);
	First->ApplyStats(Tank->GetStats(), RadiusScale, DepthScale);

	FOnProjectileFinished* FollowUp = nullptr;
	if (Item == EShotItem::Dual)
	{
		FollowUp = &First->QueueFollowUp(Muzzle, DualShotInterval,
			FSimpleDelegate::CreateWeakLambda(this, [this, Location = Muzzle.GetLocation()]
			{
				MulticastPlayShotSound(Location);
			}));
	}
	if (Player && Item != EShotItem::None)
	{
		Player->ConsumeItem(Item);
	}

	OnShotFired.Broadcast(*First, FollowUp);
	First->FinishSpawning(Muzzle);
	MulticastPlayShotSound(Muzzle.GetLocation());
}

void UWeaponComponent::MulticastPlayShotSound_Implementation(FVector_NetQuantize Location)
{
	if (ShotSound && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ShotSound, Location);
	}
}
