#include "DamageTextWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"

void UDamageTextWidget::Play(const FVector& InWorldLocation, float InDamage)
{
	WorldLocation = InWorldLocation;
	Damage = InDamage;
	Elapsed = 0.0f;
	UpdateNumber();
	UpdatePosition();
	PlayAnimation(ShowAnimation);
}

void UDamageTextWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	Elapsed += DeltaTime;
	UpdateNumber();
	UpdatePosition();
}

void UDamageTextWidget::OnAnimationFinished_Implementation(const UWidgetAnimation* Animation)
{
	Super::OnAnimationFinished_Implementation(Animation);
	if (Animation == ShowAnimation)
	{
		RemoveFromParent();
	}
}

void UDamageTextWidget::UpdateNumber()
{
	const float Alpha = FMath::Clamp(Elapsed / CountTime, 0.0f, 1.0f);
	DamageText->SetText(FText::AsNumber(FMath::CeilToInt(FMath::Lerp(0.0f, Damage, Alpha))));
}

void UDamageTextWidget::UpdatePosition()
{
	FVector2D Position;
	if (UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(), WorldLocation, Position, true))
	{
		CastChecked<UCanvasPanelSlot>(Slot)->SetPosition(Position);
	}
}
