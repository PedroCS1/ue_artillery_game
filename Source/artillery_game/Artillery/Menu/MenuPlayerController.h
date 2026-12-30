#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "MenuPlayerController.generated.h"

/** Shows one full-screen widget with the mouse, in front of the level's camera. */
UCLASS()
class AMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMenuPlayerController();

	UUserWidget* GetScreen() const { return Screen; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	TSubclassOf<UUserWidget> ScreenClass;

private:
	UPROPERTY()
	TObjectPtr<UUserWidget> Screen;
};
