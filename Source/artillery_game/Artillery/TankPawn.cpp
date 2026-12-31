#include "TankPawn.h"

#include "ArtilleryGameMode.h"
#include "ArtilleryHUD.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HealthComponent.h"
#include "InputActionValue.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "TankMovementComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "WeaponComponent.h"

namespace
{
	constexpr double AimSendInterval = 0.05;
	constexpr float RemoteAimInterpSpeed = 15.0f;
	constexpr float HullTiltInterpSpeed = 10.0f;
	/** Time for a tank to fall off the map after the ground below it was shot away. */
	constexpr double FallBlameTime = 6.0;
}

ATankPawn::ATankPawn(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UTankMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bUseControllerRotationYaw = false;

	constexpr float HalfHeight = 55.0f;
	GetCapsuleComponent()->InitCapsuleSize(50.0f, HalfHeight);

	// The character mesh stays empty, but movement smoothing for remote players is applied to it, so visuals attach to it.
	GetMesh()->SetRelativeLocation(FVector(0.0, 0.0, -HalfHeight));
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Hull = CreateDefaultSubobject<USceneComponent>(TEXT("Hull"));
	Hull->SetupAttachment(GetMesh());

	static ConstructorHelpers::FObjectFinder<USoundBase> TurnCue(TEXT("/Game/Artillery/Audio/S_TurnStart.S_TurnStart"));
	TurnStartSound = TurnCue.Object;

	MovementAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("MovementAudio"));
	MovementAudio->SetupAttachment(Hull);
	MovementAudio->bAutoActivate = false;
	MovementAudio->bStopWhenOwnerDestroyed = true;
	static ConstructorHelpers::FObjectFinder<USoundBase> Tracks(TEXT("/Game/Artillery/Audio/S_TankMoving.S_TankMoving"));
	MovementAudio->SetSound(Tracks.Object);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Hull);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BarrelPivot = CreateDefaultSubobject<USceneComponent>(TEXT("BarrelPivot"));
	BarrelPivot->SetupAttachment(Hull);

	BarrelMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BarrelMesh"));
	BarrelMesh->SetupAttachment(BarrelPivot);
	BarrelMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(BarrelPivot);

	Weapon = CreateDefaultSubobject<UWeaponComponent>(TEXT("Weapon"));
	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));
}

void ATankPawn::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (HasAuthority())
	{
		ActiveStats = Stats;
	}
}

void ATankPawn::BeginPlay()
{
	Super::BeginPlay();
	DisplayedAimAngle = AimAngle;
	BarrelPivot->SetRelativeRotation(FRotator(DisplayedAimAngle, 0.0f, 0.0f));
}

float ATankPawn::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Allowed = Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
	if (!HasAuthority() || Health->IsDead())
	{
		return 0.0f;
	}
	const float Lost = Health->ApplyDamage(Allowed / ActiveStats.Armor);
	if (Lost > 0.0f)
	{
		MulticastShowDamage(Lost);
	}
	LastAttacker = EventInstigator;
	LastHurtTime = GetWorld()->GetTimeSeconds();
	if (Health->IsDead())
	{
		ReportDeath(EventInstigator);
		Destroy();
	}
	return Lost;
}

void ATankPawn::MulticastShowDamage_Implementation(float Lost)
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (AArtilleryHUD* HUD = Player ? Player->GetHUD<AArtilleryHUD>() : nullptr)
	{
		HUD->ShowDamage(GetMesh()->GetComponentLocation() + FVector(0.0, 0.0, 65.0), Lost);
	}
}

void ATankPawn::FellOutOfWorld(const UDamageType& DamageType)
{
	if (HasAuthority() && !IsActorBeingDestroyed())
	{
		const bool bPushed = LastAttacker.IsValid() && GetWorld()->GetTimeSeconds() - LastHurtTime < FallBlameTime;
		ReportDeath(bPushed ? LastAttacker.Get() : nullptr);
	}
	Super::FellOutOfWorld(DamageType);
}

void ATankPawn::ReportDeath(const AController* Killer) const
{
	if (AArtilleryGameMode* GameMode = GetWorld()->GetAuthGameMode<AArtilleryGameMode>())
	{
		GameMode->HandleTankDeath(*this, Killer);
	}
}

float ATankPawn::GetDistanceToPoint(const FVector& Point) const
{
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const FVector Center = Capsule->GetComponentLocation();
	const FVector ToEnd = Capsule->GetUpVector() * Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere();
	return FMath::Max(FMath::PointDistToSegment(Point, Center - ToEnd, Center + ToEnd) - Capsule->GetScaledCapsuleRadius(), 0.0);
}

void ATankPawn::StartTurn()
{
	MovementLeft = GetMovementPerTurn();
	Weapon->ResetForTurn();
	++TurnState.TurnId;
	TurnState.MovementLeft = MovementLeft;
	TurnState.bActive = true;

	if (TurnStartSound)
	{
		if (APlayerController* Player = Cast<APlayerController>(GetController()))
		{
			Player->ClientPlaySound(TurnStartSound);
		}
	}
}

void ATankPawn::EndTurn()
{
	Weapon->Lock();
	TurnState.bActive = false;
}

void ATankPawn::OnRep_TurnState()
{
	if (TurnState.TurnId != KnownTurnId)
	{
		KnownTurnId = TurnState.TurnId;
		MovementLeft = TurnState.MovementLeft;
		Weapon->ResetForTurn();
		// The server ignores aim that arrives after a turn has ended, so its angle may be out of date.
		LastSentAimAngle = TNumericLimits<float>::Max();
	}
	else
	{
		// The server's value is slightly old, so within a turn it can only correct ours downwards.
		MovementLeft = FMath::Min(MovementLeft, TurnState.MovementLeft);
	}
	if (!TurnState.bActive)
	{
		Weapon->Lock();
	}
}

bool ATankPawn::CanDrive() const
{
	return GetLocalRole() == ROLE_SimulatedProxy || (MovementLeft > 0.0f && Weapon->GetState() == EWeaponState::Ready);
}

bool ATankPawn::CanTurnAround() const
{
	return GetLocalRole() == ROLE_SimulatedProxy || Weapon->GetState() != EWeaponState::Locked;
}

void ATankPawn::SpendMovement(float Distance)
{
	MovementLeft = FMath::Max(MovementLeft - Distance, 0.0f);
	if (HasAuthority())
	{
		TurnState.MovementLeft = MovementLeft;
	}
}

void ATankPawn::UpdateMovementAudio()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	constexpr float MinimumSpeed = 5.0f;
	const bool bIsDriving = GetCharacterMovement()->IsMovingOnGround() && FMath::Abs(GetVelocity().X) > MinimumSpeed;
	if (bIsDriving == bMovementSoundActive)
	{
		return;
	}
	bMovementSoundActive = bIsDriving;
	if (bIsDriving)
	{
		MovementAudio->FadeIn(0.08f, 1.0f);
	}
	else
	{
		MovementAudio->FadeOut(0.12f, 0.0f);
	}
}

void ATankPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateMovementAudio();

	if (IsLocallyControlled())
	{
		SendAimToServer();
	}

	// Smooth only what other clients see: the owner's view and the server's muzzle must be exact.
	DisplayedAimAngle = GetLocalRole() == ROLE_SimulatedProxy
		? FMath::FInterpTo(DisplayedAimAngle, AimAngle, DeltaSeconds, RemoteAimInterpSpeed)
		: AimAngle;
	BarrelPivot->SetRelativeRotation(FRotator(DisplayedAimAngle, 0.0f, 0.0f));

	UpdateHullTilt(DeltaSeconds);
}

void ATankPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);
	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATankPawn::OnMoveInput);
	Input->BindAction(AimAction, ETriggerEvent::Triggered, this, &ATankPawn::OnAimInput);
	Input->BindAction(FireAction, ETriggerEvent::Started, this, &ATankPawn::OnFirePressed);
	Input->BindAction(FireAction, ETriggerEvent::Completed, this, &ATankPawn::OnFireReleased);
}

void ATankPawn::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATankPawn, ActiveStats, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATankPawn, AimAngle, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(ATankPawn, TurnState, COND_OwnerOnly);
}

void ATankPawn::OnMoveInput(const FInputActionValue& Value)
{
	Drive(Value.Get<float>());
}

void ATankPawn::OnAimInput(const FInputActionValue& Value)
{
	AdjustAim(Value.Get<float>());
}

void ATankPawn::OnFirePressed()
{
	Weapon->StartCharge();
}

void ATankPawn::OnFireReleased()
{
	Weapon->ReleaseCharge();
}

void ATankPawn::Drive(float Direction)
{
	AddMovementInput(FVector::XAxisVector, FMath::Clamp(Direction, -1.0f, 1.0f));
}

void ATankPawn::AdjustAim(float Direction)
{
	// The aim is locked in once charging starts.
	if (Weapon->GetState() != EWeaponState::Ready)
	{
		return;
	}
	const float Step = FMath::Clamp(Direction, -1.0f, 1.0f) * AimSpeed * GetWorld()->GetDeltaSeconds();
	AimAngle = FMath::Clamp(AimAngle + Step, MinAimAngle, MaxAimAngle);
}

bool ATankPawn::AimTowards(float Angle)
{
	if (Weapon->GetState() != EWeaponState::Ready)
	{
		return false;
	}
	const float Goal = FMath::Clamp(Angle, MinAimAngle, MaxAimAngle);
	AimAngle = FMath::FInterpConstantTo(AimAngle, Goal, GetWorld()->GetDeltaSeconds(), AimSpeed);
	return FMath::IsNearlyEqual(AimAngle, Goal, 0.001f);
}

bool ATankPawn::IsSettled() const
{
	return bHullSettled && GetVelocity().IsNearlyZero(1.0) && FMath::Abs(GetActorForwardVector().X) > 0.9999;
}

FTransform ATankPawn::GetLaunchTransformAt(float Angle) const
{
	const FVector Forward = GetActorForwardVector();
	const FRotator Direction(Hull->GetRelativeRotation().Pitch + Angle, Forward.X >= 0.0 ? 0.0 : 180.0, 0.0);

	// Built from the aim angle because the barrel itself only catches up on the next tick.
	const FVector Pivot = Hull->GetComponentTransform().TransformPosition(BarrelPivot->GetRelativeLocation());
	FVector Location = Pivot + Direction.RotateVector(Muzzle->GetRelativeLocation());
	Location.Y = GetActorLocation().Y;
	return FTransform(Direction, Location);
}

void ATankPawn::SendAimToServer()
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now >= NextAimSendTime)
	{
		NextAimSendTime = Now + AimSendInterval;
		FlushAimToServer();
	}
}

void ATankPawn::FlushAimToServer()
{
	if (!HasAuthority() && AimAngle != LastSentAimAngle)
	{
		LastSentAimAngle = AimAngle;
		ServerSetAimAngle(AimAngle);
	}
}

void ATankPawn::ServerSetAimAngle_Implementation(float NewAngle)
{
	if (FMath::IsFinite(NewAngle) && Weapon->GetState() != EWeaponState::Locked)
	{
		AimAngle = FMath::Clamp(NewAngle, MinAimAngle, MaxAimAngle);
	}
}

void ATankPawn::UpdateHullTilt(float DeltaSeconds)
{
	const FVector Start = GetActorLocation();
	const FVector End = Start - FVector(0.0, 0.0, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 60.0);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TankHullTilt), false, this);

	float TargetPitch = 0.0f;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Pawn, Params))
	{
		// Slope along the tank's own forward axis, so it is right whichever way the tank faces.
		const FVector LocalNormal = GetActorTransform().InverseTransformVectorNoScale(Hit.ImpactNormal);
		TargetPitch = FMath::RadiansToDegrees(FMath::Atan2(-LocalNormal.X, LocalNormal.Z));
	}

	const FRotator Tilt = FMath::RInterpTo(Hull->GetRelativeRotation(), FRotator(TargetPitch, 0.0f, 0.0f), DeltaSeconds, HullTiltInterpSpeed);
	Hull->SetRelativeRotation(Tilt);
	bHullSettled = FMath::IsNearlyEqual(Tilt.Pitch, TargetPitch, 0.01);
}
