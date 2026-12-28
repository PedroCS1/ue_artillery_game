#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ArtilleryHUD.generated.h"

/** Draws the local tank's movement and power bars, the current turn and the wind. */
UCLASS()
class AArtilleryHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawWind(float Scale);

	/** Whose turn it is and how long they have left. */
	void DrawTurn(float Scale);
	void DrawBar(const FString& Label, float Fraction, const FLinearColor& Color, float X, float Y, float Width, float Height, float Scale);
};
