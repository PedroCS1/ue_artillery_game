#include "WindComponent.h"

#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UWindComponent::UWindComponent()
{
	SetIsReplicatedByDefault(true);
	static ConstructorHelpers::FObjectFinder<USoundBase> Gust(TEXT("/Game/Artillery/Audio/S_WindChange.S_WindChange"));
	WindChangeSound = Gust.Object;
}

void UWindComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UWindComponent, Wind);
}

void UWindComponent::UpdateWindForTurn()
{
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	if (bHasInitialWind && FMath::RandRange(1, 100) > ChangeChancePercent)
	{
		return;
	}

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

	bHasInitialWind = true;
}

void UWindComponent::SetWind(const FVector& NewWind)
{
	const FVector Allowed(NewWind.X, bAllowDepthWind ? NewWind.Y : 0.0, NewWind.Z);
	const FVector PreviousWind = Wind;
	Wind = Allowed.GetClampedToMaxSize(MaxStrength);
	if (Wind != PreviousWind)
	{
		OnRep_Wind();
	}
}

void UWindComponent::OnRep_Wind()
{
	// Skip the initial replicated state on joining clients.
	if (WindChangeSound && GetOwner()->HasActorBegunPlay() && GetNetMode() != NM_DedicatedServer)
	{
		UGameplayStatics::PlaySound2D(this, WindChangeSound);
	}
}
