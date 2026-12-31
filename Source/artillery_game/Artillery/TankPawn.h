#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "VehicleStats.h"
#include "TankPawn.generated.h"

class UAudioComponent;
class UHealthComponent;
class UInputAction;
class USoundBase;
class UStaticMeshComponent;
class UWeaponComponent;
struct FInputActionValue;

/** What the server tells the owner about its turn. */
USTRUCT()
struct FTankTurnState
{
	GENERATED_BODY()

	/** Goes up each turn, so the owner can tell a refill from an out-of-date value. */
	UPROPERTY()
	int32 TurnId = 0;

	UPROPERTY()
	float MovementLeft = 0.0f;

	/** False once the turn is over. */
	UPROPERTY()
	bool bActive = false;
};

/** Player tank: drives left and right along the side-view plane and pitches its barrel. */
UCLASS()
class ATankPawn : public ACharacter
{
	GENERATED_BODY()

public:
	ATankPawn(const FObjectInitializer& ObjectInitializer);

	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;

	/** A fall soon after being hurt counts as a kill for whoever did it. */
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;

	/** Server only. A tank with no health left is destroyed. The game mode decides whether its player returns. */
	virtual float TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Distance from the tank's collision to a point. 0 inside it. */
	float GetDistanceToPoint(const FVector& Point) const;

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Drives the tank. -1 is left on screen, 1 is right. */
	UFUNCTION(BlueprintCallable, Category = "Tank")
	void Drive(float Direction);

	/** Raises (1) or lowers (-1) the barrel. Call every frame while held. */
	UFUNCTION(BlueprintCallable, Category = "Tank")
	void AdjustAim(float Direction);

	/** Barrel angle in degrees above the hull. */
	UFUNCTION(BlueprintPure, Category = "Tank")
	float GetAimAngle() const { return AimAngle; }

	/** The angle the barrel is drawn at. For remote tanks it follows the real one smoothly. */
	float GetDisplayedAimAngle() const { return DisplayedAimAngle; }

	float GetMinAimAngle() const { return MinAimAngle; }
	float GetMaxAimAngle() const { return MaxAimAngle; }

	/** Moves the barrel towards an angle at its normal speed. Call every frame. True once it is exactly there. */
	bool AimTowards(float Angle);

	/** Where a shot leaves the barrel, and its direction. Always inside the side-view plane, even while turning around. */
	FTransform GetLaunchTransform() const { return GetLaunchTransformAt(AimAngle); }

	/** The same, as if the barrel were at another angle. */
	FTransform GetLaunchTransformAt(float Angle) const;

	/** Stopped, fully turned and resting on the slope, so a planned shot will still be right when it is fired. */
	bool IsSettled() const;

	/** Server only: refills movement and allows another shot. */
	void StartTurn();

	/** Server only: the tank can no longer drive, aim or shoot. Cancels a charge. */
	void EndTurn();

	/** Whether the tank may drive now. Out of movement, charging, having fired or waiting for its turn all prevent it. */
	bool CanDrive() const;

	/** Whether the tank may turn to face the other way. Unlike driving, this needs no movement left. */
	bool CanTurnAround() const;

	/** Called by the movement component for each distance driven. */
	void SpendMovement(float Distance);

	/** Movement left this turn, from 0 to 1. */
	float GetMoveFraction() const { return MovementLeft / GetMovementPerTurn(); }

	/** How far this vehicle can drive each turn, its speed included. */
	float GetMovementPerTurn() const { return MovementPerTurn * ActiveStats.Speed; }

	/** The stats in use. They always come from the server, whatever this computer's own files say. */
	const FVehicleStats& GetStats() const { return ActiveStats; }

	/** What this computer's Blueprint says. Only for showing a vehicle that is not in play. */
	const FVehicleStats& GetBlueprintStats() const { return Stats; }

	UWeaponComponent* GetWeapon() const { return Weapon; }
	UHealthComponent* GetHealth() const { return Health; }

	/** Sends the current aim now instead of waiting for the next scheduled update. */
	void FlushAimToServer();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> TurnStartSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<UAudioComponent> MovementAudio;

	/** Tilts with the ground. Holds every visible part. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<USceneComponent> Hull;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	/** Barrel hinge. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<USceneComponent> BarrelPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<UStaticMeshComponent> BarrelMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<USceneComponent> Muzzle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<UWeaponComponent> Weapon;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Tank")
	TObjectPtr<UHealthComponent> Health;

	/** Set on each vehicle's Blueprint. In play only the server reads it, and sends it to everyone as ActiveStats. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Tank")
	FVehicleStats Stats;

	/** Never copied from the local Blueprint on a client, so changing the game's files there has no effect. */
	UPROPERTY(Replicated, VisibleInstanceOnly, Category = "Tank")
	FVehicleStats ActiveStats;

	/** How far a standard tank can drive each turn. */
	UPROPERTY(EditDefaultsOnly, Category = "Tank|Movement", meta = (ClampMin = 1, Units = "cm"))
	float MovementPerTurn = 800.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Tank|Input")
	TObjectPtr<UInputAction> MoveAction;

	/** Hold to charge, release to fire. */
	UPROPERTY(EditDefaultsOnly, Category = "Tank|Input")
	TObjectPtr<UInputAction> FireAction;

	UPROPERTY(EditDefaultsOnly, Category = "Tank|Input")
	TObjectPtr<UInputAction> AimAction;

	UPROPERTY(EditDefaultsOnly, Category = "Tank|Aim", meta = (Units = "deg"))
	float MinAimAngle = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Tank|Aim", meta = (Units = "deg"))
	float MaxAimAngle = 80.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Tank|Aim", meta = (ClampMin = 0, Units = "DegreesPerSecond"))
	float AimSpeed = 35.0f;

private:
	/** Server only: tells the game mode that the tank is about to be destroyed. */
	void ReportDeath(const AController* Killer) const;

	/** Shows everyone the health this tank just lost. Reliable, as the tank may be destroyed right after. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastShowDamage(float Lost);

	void OnMoveInput(const FInputActionValue& Value);
	void OnAimInput(const FInputActionValue& Value);
	void OnFirePressed();
	void OnFireReleased();

	UFUNCTION()
	void OnRep_TurnState();

	UFUNCTION(Server, Reliable)
	void ServerSetAimAngle(float NewAngle);

	void SendAimToServer();
	void UpdateHullTilt(float DeltaSeconds);
	void UpdateMovementAudio();

	bool bMovementSoundActive = false;

	/** The owner predicts this locally, so it is replicated to everyone else. */
	UPROPERTY(Replicated)
	float AimAngle = 20.0f;

	UPROPERTY(ReplicatedUsing = OnRep_TurnState)
	FTankTurnState TurnState;

	/** Exact on the server, predicted by the owner. */
	float MovementLeft = 0.0f;

	/** The turn the owner last refilled for. */
	int32 KnownTurnId = 0;

	/** Server only: who hurt the tank last, and when. */
	TWeakObjectPtr<AController> LastAttacker;
	double LastHurtTime = 0.0;

	float LastSentAimAngle = 20.0f;
	double NextAimSendTime = 0.0;
	float DisplayedAimAngle = 20.0f;
	bool bHullSettled = false;
};
