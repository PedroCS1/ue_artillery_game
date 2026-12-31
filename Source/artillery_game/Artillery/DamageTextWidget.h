#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "DamageTextWidget.generated.h"

class UTextBlock;
class UWidgetAnimation;

/** Counts up to the damage a tank took. WBP_DamageText sets the style, scaling and rise. */
UCLASS(Abstract)
class UDamageTextWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Call once it is in a canvas. It removes itself when ShowAnimation ends. */
	void Play(const FVector& InWorldLocation, float InDamage);

protected:
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual void OnAnimationFinished_Implementation(const UWidgetAnimation* Animation) override;

	/** Time to count from zero to the damage. Keep it shorter than ShowAnimation. */
	UPROPERTY(EditDefaultsOnly, Category = "Damage", meta = (ClampMin = "0.01", Units = "s"))
	float CountTime = 0.5f;

private:
	void UpdateNumber();
	void UpdatePosition();

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> DamageText;

	UPROPERTY(Transient, meta = (BindWidgetAnim))
	TObjectPtr<UWidgetAnimation> ShowAnimation;

	FVector WorldLocation = FVector::ZeroVector;
	float Damage = 0.0f;
	float Elapsed = 0.0f;
};
