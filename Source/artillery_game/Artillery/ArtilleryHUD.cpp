#include "ArtilleryHUD.h"

#include "ArtilleryGameState.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TankPawn.h"
#include "WeaponComponent.h"
#include "WindComponent.h"

void AArtilleryHUD::DrawHUD()
{
	Super::DrawHUD();

	// Sizes are for a 1080p screen.
	const float Scale = Canvas->ClipY / 1080.0f;
	DrawWind(Scale);
	DrawTurn(Scale);

	const ATankPawn* Tank = Cast<ATankPawn>(GetOwningPawn());
	if (!Tank)
	{
		return;
	}

	const float Width = 700.0f * Scale;
	const float X = (Canvas->ClipX - Width) * 0.5f;

	DrawBar(TEXT("MOVE"), Tank->GetMoveFraction(), FLinearColor(0.1f, 0.6f, 1.0f), X, Canvas->ClipY - 125.0f * Scale, Width, 18.0f * Scale, Scale);

	const float Power = Tank->GetWeapon()->GetPower();
	const FLinearColor PowerColor = FMath::Lerp(FLinearColor(1.0f, 0.8f, 0.1f), FLinearColor(1.0f, 0.1f, 0.05f), Power);
	DrawBar(TEXT("POWER"), Power, PowerColor, X, Canvas->ClipY - 85.0f * Scale, Width, 34.0f * Scale, Scale);

	DrawText(FString::Printf(TEXT("ANGLE %d"), FMath::RoundToInt(Tank->GetAimAngle())), FLinearColor::White,
		X + Width + 20.0f * Scale, Canvas->ClipY - 85.0f * Scale, GEngine->GetMediumFont(), 1.5f * Scale);
}

void AArtilleryHUD::DrawWind(float Scale)
{
	const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>();
	if (!GameState)
	{
		return;
	}
	const FVector Wind = GameState->GetWind()->GetWind();
	const float Strength = GameState->GetWind()->GetStrengthFraction();
	const int32 Force = FMath::RoundToInt(Strength * 10.0f);
	const FLinearColor Color = FMath::Lerp(FLinearColor(1.0f, 0.8f, 0.1f), FLinearColor(1.0f, 0.1f, 0.05f), Strength);
	const FVector2D Center(Canvas->ClipX * 0.5, 120.0 * Scale);
	const float Radius = 58.0f * Scale;

	const auto DrawDisc = [this, &Center](float DiscRadius, const FLinearColor& DiscColor)
	{
		FCanvasNGonItem Disc(Center, FVector2D(DiscRadius), 48, DiscColor);
		Disc.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Disc);
	};
	const auto DrawCentered = [this, &Center](const FString& Text, UFont* Font, float Y, float TextScale)
	{
		float Width = 0.0f;
		float Height = 0.0f;
		GetTextSize(Text, Width, Height, Font, TextScale);
		DrawText(Text, FLinearColor::White, Center.X - Width * 0.5f, Y - Height * 0.5f, Font, TextScale);
	};

	DrawDisc(Radius + 6.0f * Scale, FLinearColor::White);
	DrawDisc(Radius, FLinearColor(0.01f, 0.02f, 0.05f));

	// World right is screen right and world up is screen up, but screen Y grows downwards.
	const FVector2D OnScreen(Wind.X, -Wind.Z);
	if (Force > 0 && !OnScreen.IsNearlyZero())
	{
		// The arrow sits on the rim, on the side the wind blows towards, and grows with its force.
		const FVector2D Direction = OnScreen.GetSafeNormal();
		const FVector2D Side(-Direction.Y, Direction.X);
		const auto DrawArrow = [this, &Center, &Direction, &Side, Radius, Scale, Strength](float Outline, const FLinearColor& ArrowColor)
		{
			const FVector2D Base = Center + Direction * (Radius - 14.0f * Scale - Outline);
			const FVector2D Tip = Center + Direction * (Radius + FMath::Lerp(22.0f, 48.0f, Strength) * Scale + Outline * 1.8f);
			const FVector2D HalfWidth = Side * (FMath::Lerp(20.0f, 32.0f, Strength) * Scale + Outline * 1.5f);
			FCanvasTriangleItem Arrow(Tip, Base + HalfWidth, Base - HalfWidth, GWhiteTexture);
			Arrow.SetColor(ArrowColor);
			Canvas->DrawItem(Arrow);
		};
		DrawArrow(5.0f * Scale, FLinearColor::White);
		DrawArrow(0.0f, Color);
	}

	DrawCentered(FString::FromInt(Force), GEngine->GetLargeFont(), Center.Y, 4.0f * Scale);

	FString Label = TEXT("WIND");
	if (!FMath::IsNearlyZero(Wind.Y))
	{
		Label += Wind.Y > 0.0 ? TEXT(" NEAR") : TEXT(" FAR");
	}
	// Below the longest arrow, so the two never overlap.
	DrawCentered(Label, GEngine->GetMediumFont(), Center.Y + Radius + 72.0f * Scale, 1.5f * Scale);
}

void AArtilleryHUD::DrawTurn(float Scale)
{
	const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>();
	if (!GameState || !GameState->GetTurn().Player)
	{
		return;
	}
	const FTurnInfo& Turn = GameState->GetTurn();
	const bool bMine = Turn.Player == GetOwningPlayerController()->PlayerState;
	FString Text = bMine ? FString(TEXT("YOUR TURN")) : Turn.Player->GetPlayerName().ToUpper() + TEXT("'S TURN");
	FLinearColor Color = bMine ? FLinearColor(1.0f, 0.8f, 0.1f) : FLinearColor::White;
	if (Turn.Phase == ETurnPhase::Acting)
	{
		const int32 SecondsLeft = FMath::CeilToInt(GameState->GetTurnTimeLeft());
		Text += FString::Printf(TEXT("  %d"), SecondsLeft);
		if (SecondsLeft <= 5)
		{
			Color = FLinearColor(1.0f, 0.1f, 0.05f);
		}
	}

	UFont* Font = GEngine->GetLargeFont();
	const float TextScale = 3.0f * Scale;
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(Text, Width, Height, Font, TextScale);
	const float X = (Canvas->ClipX - Width) * 0.5f;
	const float Y = Canvas->ClipY - 150.0f * Scale - Height;
	const float Margin = 14.0f * Scale;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f), X - Margin, Y, Width + 2.0f * Margin, Height);
	DrawText(Text, Color, X, Y, Font, TextScale);
}

void AArtilleryHUD::DrawBar(const FString& Label, float Fraction, const FLinearColor& Color, float X, float Y, float Width, float Height, float Scale)
{
	const float Border = 3.0f * Scale;
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f), X - Border, Y - Border, Width + 2.0f * Border, Height + 2.0f * Border);
	DrawRect(Color, X, Y, Width * FMath::Clamp(Fraction, 0.0f, 1.0f), Height);
	DrawText(Label, FLinearColor::White, X - 110.0f * Scale, Y, GEngine->GetMediumFont(), 1.5f * Scale);
}
