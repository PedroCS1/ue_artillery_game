#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ArtilleryHUD.generated.h"

class UGameHUDWidget;

/** Owns the local player's HUD across match travel. */
UCLASS()
class AArtilleryHUD : public AHUD
{
	GENERATED_BODY()

public:
	AArtilleryHUD();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UGameHUDWidget> ScreenClass;

	UPROPERTY(Transient)
	TObjectPtr<UGameHUDWidget> Screen;
};
