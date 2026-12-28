#include "ArtilleryHUD.h"

#include "ArtilleryGameState.h"
#include "ArtilleryPlayerController.h"
#include "ArtilleryPlayerState.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HealthComponent.h"
#include "TankPawn.h"
#include "WeaponComponent.h"
#include "WindComponent.h"

void AArtilleryHUD::DrawHUD()
{
	Super::DrawHUD();

	// Sizes are for a 1080p screen.
	const float Scale = Canvas->ClipY / 1080.0f;
	DrawTanks(Scale);
	DrawWind(Scale);
	DrawMatch(Scale);
	const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>();
	if (GameState && GameState->GetMatch().bEnded)
	{
		DrawResult(Scale);
		return;
	}
	DrawTurn(Scale);

	const ATankPawn* Tank = Cast<ATankPawn>(GetOwningPawn());
	if (!Tank)
	{
		return;
	}

	const float Width = 700.0f * Scale;
	const float X = (Canvas->ClipX - Width) * 0.5f;

	const float HealthLeft = Tank->GetHealth()->GetFraction();
	DrawBar(TEXT("HEALTH"), HealthLeft, GetHealthColor(HealthLeft), X, Canvas->ClipY - 155.0f * Scale, Width, 18.0f * Scale, Scale);
	DrawText(FString::FromInt(FMath::CeilToInt(Tank->GetHealth()->GetHealth())), FLinearColor::White,
		X + Width + 20.0f * Scale, Canvas->ClipY - 155.0f * Scale, GEngine->GetMediumFont(), 1.5f * Scale);

	DrawBar(TEXT("MOVE"), Tank->GetMoveFraction(), FLinearColor(0.1f, 0.6f, 1.0f), X, Canvas->ClipY - 125.0f * Scale, Width, 18.0f * Scale, Scale);

	const float Power = Tank->GetWeapon()->GetPower();
	const FLinearColor PowerColor = FMath::Lerp(FLinearColor(1.0f, 0.8f, 0.1f), FLinearColor(1.0f, 0.1f, 0.05f), Power);
	DrawBar(TEXT("POWER"), Power, PowerColor, X, Canvas->ClipY - 85.0f * Scale, Width, 34.0f * Scale, Scale);
}

void AArtilleryHUD::DrawTanks(float Scale)
{
	const APlayerState* Acting = nullptr;
	if (const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>())
	{
		Acting = GameState->GetTurn().Phase == ETurnPhase::Acting ? GameState->GetTurn().Player.Get() : nullptr;
	}
	for (TActorIterator<ATankPawn> It(GetWorld()); It; ++It)
	{
		// The mesh is where remote tanks are smoothed. Their actor location moves in steps.
		const FVector Center = Canvas->Project(It->GetMesh()->GetComponentLocation() + FVector(0.0, 0.0, 65.0));
		if (Center.Z <= 0.0)
		{
			continue;
		}
		if (*It == GetOwningPawn() || (Acting && It->GetPlayerState() == Acting))
		{
			DrawAim(**It, FVector2D(Center), Scale);
		}
		DrawTankStatus(**It, FVector2D(Center), Scale);
	}
}

void AArtilleryHUD::DrawAim(const ATankPawn& Tank, const FVector2D& Center, float Scale)
{
	constexpr int32 CircleSteps = 48;
	constexpr int32 RangeSteps = 16;
	const float Radius = 105.0f * Scale;

	// Where a barrel angle points on screen. Goes through the camera, so the needle lines up with the barrel.
	const auto GetDirection = [this, &Tank](float Angle)
	{
		const FTransform Launch = Tank.GetLaunchTransformAt(Angle);
		const FVector Start = Launch.GetLocation();
		const FVector End = Start + Launch.GetRotation().GetForwardVector() * 100.0;
		return FVector2D(Canvas->Project(End) - Canvas->Project(Start)).GetSafeNormal();
	};
	const auto DrawArc = [this, &Center](const TArray<FVector2D>& Directions, float Inner, float Outer, const FLinearColor& Color)
	{
		TArray<FCanvasUVTri> Triangles;
		const auto AddTriangle = [&Triangles, &Color](const FVector2D& A, const FVector2D& B, const FVector2D& C)
		{
			FCanvasUVTri& Triangle = Triangles.AddDefaulted_GetRef();
			Triangle.V0_Pos = A;
			Triangle.V1_Pos = B;
			Triangle.V2_Pos = C;
			Triangle.V0_Color = Triangle.V1_Color = Triangle.V2_Color = Color;
		};
		for (int32 Index = 1; Index < Directions.Num(); ++Index)
		{
			const FVector2D& From = Directions[Index - 1];
			const FVector2D& To = Directions[Index];
			AddTriangle(Center + From * Inner, Center + From * Outer, Center + To * Outer);
			AddTriangle(Center + From * Inner, Center + To * Outer, Center + To * Inner);
		}
		FCanvasTriangleItem Arc(Triangles, GWhiteTexture);
		Arc.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Arc);
	};

	TArray<FVector2D> Circle;
	for (int32 Step = 0; Step <= CircleSteps; ++Step)
	{
		const double Angle = UE_DOUBLE_TWO_PI * Step / CircleSteps;
		Circle.Emplace(FMath::Cos(Angle), FMath::Sin(Angle));
	}
	DrawArc(Circle, 0.0f, Radius, FLinearColor(1.0f, 1.0f, 1.0f, 0.18f));
	DrawArc(Circle, Radius, Radius + 2.0f * Scale, FLinearColor(1.0f, 1.0f, 1.0f, 0.6f));

	TArray<FVector2D> Range;
	for (int32 Step = 0; Step <= RangeSteps; ++Step)
	{
		Range.Add(GetDirection(FMath::Lerp(Tank.GetMinAimAngle(), Tank.GetMaxAimAngle(), static_cast<float>(Step) / RangeSteps)));
	}
	DrawArc(Range, Radius * 0.55f, Radius, FLinearColor(0.05f, 0.9f, 0.15f, 0.55f));

	const FVector2D Aim = GetDirection(Tank.GetDisplayedAimAngle());
	const FVector2D Side = FVector2D(-Aim.Y, Aim.X) * 4.0 * Scale;
	const FVector2D Base = Center + Aim * Radius * 0.45;
	FCanvasTriangleItem Needle(Base + Side, Base - Side, Center + Aim * Radius, GWhiteTexture);
	Needle.SetColor(FLinearColor(1.0f, 0.02f, 0.02f));
	Canvas->DrawItem(Needle);

	// The angle above the horizon, which is what decides the shot. On a slope it differs from the barrel's own angle.
	const float ShotAngle = Tank.GetLaunchTransformAt(Tank.GetDisplayedAimAngle()).Rotator().Pitch;
	DrawOutlinedText(FString::FromInt(FMath::RoundToInt(ShotAngle)), FLinearColor::White,
		Center + FVector2D(0.78, 0.5) * Radius, GEngine->GetLargeFont(), 2.0f * Scale);
}

void AArtilleryHUD::DrawTankStatus(const ATankPawn& Tank, const FVector2D& Center, float Scale)
{
	constexpr int32 LongestName = 16;
	const float Width = 130.0f * Scale;
	const float Height = 10.0f * Scale;
	const float Border = 2.0f * Scale;
	const float X = Center.X - Width * 0.5f;
	const float Y = Center.Y + 78.0f * Scale;

	const float HealthLeft = Tank.GetHealth()->GetFraction();
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f), X - Border, Y - Border, Width + 2.0f * Border, Height + 2.0f * Border);
	DrawRect(GetHealthColor(HealthLeft), X, Y, Width * HealthLeft, Height);

	const AArtilleryPlayerState* Player = Tank.GetPlayerState<AArtilleryPlayerState>();
	if (!Player)
	{
		return;
	}
	FString Name = Player->GetPlayerName();
	if (Name.Len() > LongestName)
	{
		Name = Name.Left(LongestName - 2) + TEXT("..");
	}
	UFont* Font = GEngine->GetMediumFont();
	const float TextScale = 1.5f * Scale;
	float TextWidth = 0.0f;
	float TextHeight = 0.0f;
	GetTextSize(Name, TextWidth, TextHeight, Font, TextScale);

	// A block in the team's color, then the name.
	const float Margin = 5.0f * Scale;
	const float Total = TextHeight + 2.0f * Margin + TextWidth;
	const float Left = Center.X - Total * 0.5f;
	const float Top = Y + Height + 5.0f * Scale;
	const FLinearColor TeamColor = Player->Team == ETeam::Red ? FLinearColor(1.0f, 0.1f, 0.05f) : FLinearColor(0.1f, 0.6f, 1.0f);
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.7f), Left, Top, Total, TextHeight);
	DrawRect(TeamColor, Left, Top, TextHeight, TextHeight);
	DrawText(Name, FLinearColor::White, Left + TextHeight + Margin, Top, Font, TextScale);
}

void AArtilleryHUD::DrawOutlinedText(const FString& Text, const FLinearColor& Color, const FVector2D& Position, UFont* Font, float TextScale)
{
	FCanvasTextItem Item(Position, FText::FromString(Text), Font, Color);
	Item.Scale = FVector2D(TextScale);
	Item.bOutlined = true;
	Item.OutlineColor = FLinearColor::Black;
	Canvas->DrawItem(Item);
}

FLinearColor AArtilleryHUD::GetHealthColor(float Fraction)
{
	return FMath::Lerp(FLinearColor(1.0f, 0.1f, 0.05f), FLinearColor(0.1f, 0.8f, 0.15f), Fraction);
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

	DrawCenteredText(FString::FromInt(Force), FLinearColor::White, Center, GEngine->GetLargeFont(), 4.0f * Scale);

	FString Label = TEXT("WIND");
	if (!FMath::IsNearlyZero(Wind.Y))
	{
		Label += Wind.Y > 0.0 ? TEXT(" NEAR") : TEXT(" FAR");
	}
	// Below the longest arrow, so the two never overlap.
	DrawCenteredText(Label, FLinearColor::White, Center + FVector2D(0.0, Radius + 72.0f * Scale), GEngine->GetMediumFont(), 1.5f * Scale);
}

void AArtilleryHUD::DrawMatch(float Scale)
{
	const AArtilleryGameState* GameState = GetWorld()->GetGameState<AArtilleryGameState>();
	if (!GameState)
	{
		return;
	}
	const FMatchInfo& Match = GameState->GetMatch();
	const bool bScore = Match.Mode == EMatchMode::Score;
	const auto DrawTeam = [this, Scale](float X, const TCHAR* Name, int32 Number, const FLinearColor& Color)
	{
		const FVector2D Size(150.0 * Scale, 96.0 * Scale);
		const FVector2D Center(Canvas->ClipX * 0.5 + X * Scale, 120.0 * Scale);
		DrawRect(Color, Center.X - Size.X * 0.5, Center.Y - Size.Y * 0.5, Size.X, Size.Y);
		DrawCenteredText(Name, FLinearColor::White, Center - FVector2D(0.0, 30.0 * Scale), GEngine->GetMediumFont(), 1.5f * Scale);
		DrawCenteredText(FString::FromInt(Number), FLinearColor::White, Center + FVector2D(0.0, 14.0 * Scale), GEngine->GetLargeFont(), 3.5f * Scale);
	};
	DrawTeam(-230.0f, TEXT("BLUE"), bScore ? Match.BlueScore : GameState->CountPlayersLeft(ETeam::Blue), FLinearColor(0.04f, 0.25f, 0.85f, 0.8f));
	DrawTeam(230.0f, TEXT("RED"), bScore ? Match.RedScore : GameState->CountPlayersLeft(ETeam::Red), FLinearColor(0.75f, 0.06f, 0.05f, 0.8f));

	FString Label = TEXT("TANKS LEFT");
	if (bScore)
	{
		Label = Match.Rounds > 0 ? FString::Printf(TEXT("ROUND %d / %d"), Match.Round, Match.Rounds) : FString::Printf(TEXT("ROUND %d"), Match.Round);
	}
	DrawCenteredText(Label, FLinearColor::White, FVector2D(Canvas->ClipX * 0.5, 285.0 * Scale), GEngine->GetMediumFont(), 1.8f * Scale);
}

void AArtilleryHUD::DrawResult(float Scale)
{
	const FMatchInfo& Match = GetWorld()->GetGameState<AArtilleryGameState>()->GetMatch();
	FString Text = TEXT("DRAW");
	FLinearColor Color = FLinearColor::White;
	if (Match.Winner != ETeam::None)
	{
		const bool bBlue = Match.Winner == ETeam::Blue;
		Text = bBlue ? TEXT("BLUE TEAM WINS") : TEXT("RED TEAM WINS");
		Color = bBlue ? FLinearColor(0.1f, 0.6f, 1.0f) : FLinearColor(1.0f, 0.1f, 0.05f);
	}
	const FVector2D Center(Canvas->ClipX * 0.5, Canvas->ClipY * 0.45);
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.75f), 0.0f, Center.Y - 100.0f * Scale, Canvas->ClipX, 200.0f * Scale);
	DrawCenteredText(Text, Color, Center - FVector2D(0.0, 20.0 * Scale), GEngine->GetLargeFont(), 6.0f * Scale);
	if (const AArtilleryPlayerController* Controller = Cast<AArtilleryPlayerController>(GetOwningPlayerController()))
	{
		DrawCenteredText(FString::Printf(TEXT("Back to the menu in %d"), FMath::CeilToInt(Controller->GetTimeUntilMenu())), FLinearColor::White,
			Center + FVector2D(0.0, 65.0 * Scale), GEngine->GetMediumFont(), 1.8f * Scale);
	}
}

void AArtilleryHUD::DrawCenteredText(const FString& Text, const FLinearColor& Color, const FVector2D& Center, UFont* Font, float TextScale)
{
	float Width = 0.0f;
	float Height = 0.0f;
	GetTextSize(Text, Width, Height, Font, TextScale);
	DrawText(Text, Color, Center.X - Width * 0.5f, Center.Y - Height * 0.5f, Font, TextScale);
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
	const float Y = Canvas->ClipY - 180.0f * Scale - Height;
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
