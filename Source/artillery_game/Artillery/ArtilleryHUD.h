#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ArtilleryHUD.generated.h"

class ATankPawn;

/** Draws every tank's name and health, the aim of the local and the acting tank, the local tank's health, movement and power bars, the current turn and the wind. */
UCLASS()
class AArtilleryHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawWind(float Scale);

	void DrawTanks(float Scale);

	/** A dial around the tank: the angles its cannon can reach, a needle for its aim, and the angle of the shot. */
	void DrawAim(const ATankPawn& Tank, const FVector2D& Center, float Scale);

	/** The health bar and the player's name below a tank. */
	void DrawTankStatus(const ATankPawn& Tank, const FVector2D& Center, float Scale);

	void DrawOutlinedText(const FString& Text, const FLinearColor& Color, const FVector2D& Position, UFont* Font, float TextScale);

	static FLinearColor GetHealthColor(float Fraction);

	/** Whose turn it is and how long they have left. */
	void DrawTurn(float Scale);
	void DrawBar(const FString& Label, float Fraction, const FLinearColor& Color, float X, float Y, float Width, float Height, float Scale);
};
