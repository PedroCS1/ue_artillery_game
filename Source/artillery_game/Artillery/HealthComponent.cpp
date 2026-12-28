#include "HealthComponent.h"

#include "GameFramework/Actor.h"
#include "Net/UnrealNetwork.h"

UHealthComponent::UHealthComponent()
{
	bWantsInitializeComponent = true;
	SetIsReplicatedByDefault(true);
}

void UHealthComponent::InitializeComponent()
{
	Super::InitializeComponent();
	if (GetOwner()->HasAuthority())
	{
		Restore();
	}
}

void UHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UHealthComponent, Health);
}

float UHealthComponent::ApplyDamage(float Damage)
{
	const float Lost = FMath::Clamp(Damage, 0.0f, Health);
	Health -= Lost;
	return Lost;
}

void UHealthComponent::Restore()
{
	Health = MaxHealth;
}
