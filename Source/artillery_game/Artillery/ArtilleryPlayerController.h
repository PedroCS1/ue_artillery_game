#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ArtilleryPlayerController.generated.h"

class UInputMappingContext;

UCLASS()
class AArtilleryPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AArtilleryPlayerController();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> TankMappingContext;
};
