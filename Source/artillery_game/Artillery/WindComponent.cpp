#include "WindComponent.h"

#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

UWindComponent::UWindComponent()
{
	SetIsReplicatedByDefault(true);
}

void UWindComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UWindComponent, Wind);
}

void UWindComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
	{
		ChangeWind();
	}
}

void UWindComponent::ChangeWind()
{
	FVector Direction;
	if (bAllowDepthWind)
	{
		Direction = FMath::VRand();
	}
	else
	{
		const float Angle = FMath::FRandRange(0.0f, UE_TWO_PI);
		Direction = FVector(FMath::Cos(Angle), 0.0, FMath::Sin(Angle));
	}
	SetWind(Direction * FMath::FRandRange(0.0f, MaxStrength));

	GetWorld()->GetTimerManager().SetTimer(ChangeTimer, this, &UWindComponent::ChangeWind,
		FMath::FRandRange(ChangeInterval.X, ChangeInterval.Y), false);
}

float UWindComponent::GetTimeUntilChange() const
{
	return GetWorld()->GetTimerManager().GetTimerRemaining(ChangeTimer);
}

void UWindComponent::SetWind(const FVector& NewWind)
{
	const FVector Allowed(NewWind.X, bAllowDepthWind ? NewWind.Y : 0.0, NewWind.Z);
	Wind = Allowed.GetClampedToMaxSize(MaxStrength);
}
