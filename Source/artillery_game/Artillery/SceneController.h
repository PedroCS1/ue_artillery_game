#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SceneController.generated.h"

/** One per gameplay level. Holds the level's actor references for runtime systems. */
UCLASS()
class ASceneController : public AActor
{
	GENERATED_BODY()

public:
	/** Terrain is sliced at the play plane. Other entries are hidden entirely. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Terrain Cutaway")
	TArray<TObjectPtr<AActor>> ActorsToHide;

protected:
	virtual void BeginPlay() override;
};
