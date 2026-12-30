#include "ProjectileBase.h"

#include "CascadeFunctionLibrary.h"
#include "Components/AudioComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DestructibleTerrain.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Particles/ParticleSystemComponent.h"
#include "ShellMovementComponent.h"
#include "TankPawn.h"
#include "TimerManager.h"
#include "VehicleStats.h"

AProjectileBase::AProjectileBase()
{
	bReplicates = true;
	bAlwaysRelevant = true;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(12.0f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	SetRootComponent(Collision);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Trail = CreateDefaultSubobject<UParticleSystemComponent>(TEXT("Trail"));
	Trail->SetupAttachment(Collision);

	FlightSound = CreateDefaultSubobject<UAudioComponent>(TEXT("FlightSound"));
	FlightSound->SetupAttachment(Collision);

	Movement = CreateDefaultSubobject<UShellMovementComponent>(TEXT("Movement"));
	Movement->ProjectileGravityScale = 1.0f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bForceSubStepping = true;
	// Launch velocities are given in world space. By default they would be rotated by the shell's own rotation again.
	Movement->bInitialVelocityInLocalSpace = false;
	Movement->SetPlaneConstraintEnabled(true);
	Movement->SetPlaneConstraintNormal(FVector::YAxisVector);
}

void AProjectileBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AProjectileBase, LaunchState, COND_InitialOnly);
	DOREPLIFETIME(AProjectileBase, ImpactLocation);
	DOREPLIFETIME(AProjectileBase, bHasImpacted);
}

void AProjectileBase::Launch(const FProjectileLaunch& NewLaunch)
{
	LaunchState = NewLaunch;
	ApplyLaunch();
}

void AProjectileBase::ApplyStats(const FVehicleStats& Stats)
{
	MaxDamage *= Stats.Attack;
	CraterRadius *= Stats.Digging;
	CraterDepth *= Stats.Digging;
}

float AProjectileBase::GetRadius() const
{
	return Collision->GetUnscaledSphereRadius();
}

float AProjectileBase::GetGravityScale() const
{
	return Movement->ProjectileGravityScale;
}

void AProjectileBase::ApplyLaunch()
{
	Movement->Velocity = LaunchState.Velocity;
	Movement->SetWind(LaunchState.Wind);
}

void AProjectileBase::OnRep_LaunchState()
{
	// The spawn location is not used: the server's shell may have moved for a frame before it was sent.
	SetActorLocation(LaunchState.Location);
	ApplyLaunch();
}

void AProjectileBase::BeginPlay()
{
	Super::BeginPlay();
	Shooter = GetInstigatorController();

	// The shell starts at the shooter's muzzle, inside or beside its collision.
	Collision->IgnoreActorWhenMoving(GetInstigator(), true);

	// Shells pass through each other, including landed ones that are waiting to be removed.
	for (TActorIterator<AProjectileBase> It(GetWorld()); It; ++It)
	{
		Collision->IgnoreActorWhenMoving(*It, true);
		It->Collision->IgnoreActorWhenMoving(this, true);
	}
	Movement->OnProjectileStop.AddDynamic(this, &AProjectileBase::HandleStop);

	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(FlightTimer, FTimerDelegate::CreateWeakLambda(this, [this] { Destroy(); }), MaxFlightTime, false);
	}
}

void AProjectileBase::HandleStop(const FHitResult& Hit)
{
	// On clients the local copy just stops here until the server's result arrives.
	if (!HasAuthority() || bHasImpacted)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(FlightTimer);
	HitActor = Hit.GetActor();
	ImpactLocation = GetActorLocation();
	bHasImpacted = true;
	ADestructibleTerrain::Explode(*GetWorld(), Hit, CraterRadius, CraterDepth);
	DamageTanks();
	OnRep_Impact();
	ForceNetUpdate();
	SetLifeSpan(ImpactViewTime);
	OnFinished.Broadcast();
}

float AProjectileBase::GetDamageAt(float Distance) const
{
	return MaxDamage * FMath::Clamp(1.0f - Distance / BlastRadius, 0.0f, 1.0f);
}

void AProjectileBase::DamageTanks()
{
	for (TActorIterator<ATankPawn> It(GetWorld()); It; ++It)
	{
		const float Damage = GetDamageAt(It->GetDistanceToPoint(ImpactLocation));
		if (Damage > 0.0f)
		{
			UGameplayStatics::ApplyDamage(*It, Damage, Shooter.Get(), this, nullptr);
		}
	}
}

void AProjectileBase::OnRep_Impact()
{
	if (!bHasImpacted)
	{
		return;
	}
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	SetActorLocation(ImpactLocation);
	Mesh->SetVisibility(false);
	Trail->DeactivateSystem();
	FlightSound->Stop();
	if (ImpactEffect)
	{
		UCascadeFunctionLibrary::SpawnEmitterAtLocation(this, ImpactEffect, ImpactLocation);
	}
	if (ImpactSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, ImpactLocation);
	}
}

void AProjectileBase::FellOutOfWorld(const UDamageType& DamageType)
{
	// Only the server may end the shot. The client's copy is removed when the server destroys its own.
	if (HasAuthority())
	{
		Super::FellOutOfWorld(DamageType);
	}
}

void AProjectileBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority() && !bHasImpacted && EndPlayReason == EEndPlayReason::Destroyed)
	{
		OnFinished.Broadcast();
	}
	Super::EndPlay(EndPlayReason);
}
