#include "GameHUDWidget.h"

#include "Algo/Count.h"
#include "ArtilleryGameState.h"
#include "ArtilleryPlayerController.h"
#include "ArtilleryPlayerState.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "DamageTextWidget.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HealthComponent.h"
#include "InventoryButton.h"
#include "Rendering/DrawElements.h"
#include "TankPawn.h"
#include "WeaponComponent.h"
#include "WindComponent.h"

namespace
{
	void Show(UWidget* Widget, bool bVisible)
	{
		Widget->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	void SetNumber(UTextBlock* Block, int32 Value)
	{
		Block->SetText(FText::AsNumber(Value));
	}
}

void UAimDialWidget::UpdateAim(const ATankPawn& Tank)
{
	const auto Direction = [this, &Tank](float Angle)
	{
		const FTransform Launch = Tank.GetLaunchTransformAt(Angle);
		const FVector Start = Launch.GetLocation();
		const FVector End = Start + Launch.GetRotation().GetForwardVector() * 100.0;
		FVector2D A, B;
		if (GetOwningPlayer()->ProjectWorldLocationToScreen(Start, A) && GetOwningPlayer()->ProjectWorldLocationToScreen(End, B))
		{
			return (B - A).GetSafeNormal();
		}
		return FVector2D::ZeroVector;
	};

	constexpr int32 Steps = 24;
	Range.Reset(Steps + 1);
	for (int32 Index = 0; Index <= Steps; ++Index)
	{
		Range.Add(Direction(FMath::Lerp(Tank.GetMinAimAngle(), Tank.GetMaxAimAngle(), float(Index) / Steps)));
	}
	const FVector2D Aim = Direction(Tank.GetDisplayedAimAngle());
	NeedlePivot->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Aim.Y, Aim.X)));
	SetNumber(AngleText, FMath::RoundToInt(Tank.GetLaunchTransformAt(Tank.GetDisplayedAimAngle()).Rotator().Pitch));
}

int32 UAimDialWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
	FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
	// Draw only the variable sector in code. Its bounds, color and thickness come from WBP_AimDial.
	const FVector2D Center = Geometry.GetLocalSize() * 0.5;
	const float Radius = FMath::Min(Center.X, Center.Y);
	TArray<FVector2D> Points;
	for (const FVector2D& Direction : Range)
	{
		Points.Add(Center + Direction * Radius * (1.0f - RangeThickness * 0.5f));
	}
	if (Points.Num() > 1)
	{
		FSlateDrawElement::MakeLines(Out, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
			RangeColor * Style.GetColorAndOpacityTint(), true, Radius * RangeThickness);
	}
	return Super::NativePaint(Args, Geometry, Cull, Out, Layer + 1, Style, bEnabled);
}

void UTankMarkerWidget::UpdateTank(const ATankPawn& Tank, bool bShowAim)
{
	Show(AimDial, bShowAim);
	if (bShowAim)
	{
		AimDial->UpdateAim(Tank);
	}
	TankHealth->SetPercent(Tank.GetHealth()->GetFraction());
	TankHealth->SetFillColorAndOpacity(FMath::Lerp(LowHealthColor, FullHealthColor, Tank.GetHealth()->GetFraction()));
	const AArtilleryPlayerState* Player = Tank.GetPlayerState<AArtilleryPlayerState>();
	Show(NamePlate, Player != nullptr);
	if (Player)
	{
		const FString Name = Player->GetPlayerName();
		PlayerName->SetText(FText::FromString(Name.Len() > 16 ? Name.Left(14) + TEXT("..") : Name));
		TeamSwatch->SetBrushColor(Player->Team == ETeam::Red ? RedColor : BlueColor);
	}
}

void UGameHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	TerrainViewLabel = TerrainLabel->GetText();
	if (auto* Controller = GetOwningPlayer<AArtilleryPlayerController>())
	{
		TerrainButton->OnClicked.AddDynamic(Controller, &AArtilleryPlayerController::ToggleTerrainView);
	}
	Markers.Add(MarkerPreview);
	NormalTurnColor = LocalTurn->GetColorAndOpacity().GetSpecifiedColor();
	NormalResultColor = ResultText->GetColorAndOpacity().GetSpecifiedColor();
	BasePowerColor = PowerBar->GetFillColorAndOpacity();
	BuildInventory();
	Show(ResultPanel, false);
	Show(TurnPanel, false);
}

void UGameHUDWidget::BuildInventory()
{
	InventoryPanel = WidgetTree->ConstructWidget<UBorder>();
	InventoryPanel->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.012f, 0.018f, 0.88f),
		12.0f, FLinearColor(0.65f, 0.52f, 0.28f, 0.85f), 1.5f));
	InventoryPanel->SetPadding(FMargin(6, 10));
	auto* InventoryRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("InventoryRow"));
	InventoryRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	InventoryPanel->SetContent(InventoryRow);
	auto* Cell = TankLayer->AddChildToCanvas(InventoryPanel);
	Cell->SetAnchors(FAnchors(0, 1));
	Cell->SetAlignment(FVector2D(0, 1));
	Cell->SetAutoSize(true);
	Cell->SetPosition(FVector2D(32, -32));
	Cell->SetZOrder(2);
	Show(InventoryPanel, false);

	// Decorative HUD containers must let Slate hit-test the buttons beneath them.
	for (UWidget* Parent = TankLayer; Parent; Parent = Parent->GetParent())
	{
		if (Parent->GetVisibility() == ESlateVisibility::HitTestInvisible)
		{
			Parent->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		}
	}

	for (EShotItem Item : { EShotItem::Dual, EShotItem::Spade })
	{
		auto* Button = WidgetTree->ConstructWidget<UInventoryButton>();
		Button->Setup(Item);
		InventoryRow->AddChildToHorizontalBox(Button)->SetPadding(FMargin(4, 0));
		ItemSlots.Add(Button);
	}
}

void UGameHUDWidget::UpdateInventory(const AArtilleryGameState& State, const ATankPawn* Tank)
{
	const auto* Player = Tank ? Tank->GetPlayerState<AArtilleryPlayerState>() : nullptr;
	if (!Player || State.GetMatch().bEnded)
	{
		Show(InventoryPanel, false);
		return;
	}

	const auto& Turn = State.GetTurn();
	const auto* Weapon = Tank->GetWeapon();
	const bool bMyTurn = Turn.Player.Get() == Player && Turn.Phase == ETurnPhase::Acting;
	const bool bCanSelect = bMyTurn && Weapon->GetState() == EWeaponState::Ready;
	bool bAny = false;
	for (UInventoryButton* Button : ItemSlots)
	{
		const EShotItem Item = Button->GetItem();
		const int32 Count = static_cast<int32>(Algo::Count(Player->Inventory, Item));
		Button->UpdateItem(Count, bCanSelect, bMyTurn && Weapon->GetSelectedItem() == Item);
		bAny |= Count > 0;
	}
	InventoryPanel->SetVisibility(bAny ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
}

void UGameHUDWidget::ShowDamage(const FVector& WorldLocation, float Damage)
{
	if (!DamageTextClass)
	{
		return;
	}
	auto* Text = CreateWidget<UDamageTextWidget>(GetOwningPlayer(), DamageTextClass);
	UCanvasPanelSlot* Cell = TankLayer->AddChildToCanvas(Text);
	Cell->SetAutoSize(true);
	Cell->SetAlignment(FVector2D(0.5, 1.0));
	Cell->SetZOrder(1);
	Show(Text, true);
	Text->Play(WorldLocation, Damage);
}

void UGameHUDWidget::UpdateTanks(const AArtilleryGameState& State)
{
	const auto& Turn = State.GetTurn();
	int32 Used = 0;
	for (TActorIterator<ATankPawn> It(GetWorld()); It; ++It)
	{
		FVector2D Position;
		// Remote tank meshes are smoothed independently from their actor transforms.
		const FVector WorldPosition = It->GetMesh()->GetComponentLocation() + FVector(0, 0, 65);
		if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(), WorldPosition, Position, true))
		{
			continue;
		}
		if (!Markers.IsValidIndex(Used))
		{
			auto* Marker = CreateWidget<UTankMarkerWidget>(GetOwningPlayer(), MarkerPreview->GetClass());
			UCanvasPanelSlot* Cell = TankLayer->AddChildToCanvas(Marker);
			const UCanvasPanelSlot* Template = CastChecked<UCanvasPanelSlot>(MarkerPreview->Slot);
			Cell->SetLayout(Template->GetLayout());
			Cell->SetAutoSize(Template->GetAutoSize());
			Markers.Add(Marker);
		}
		UTankMarkerWidget* Marker = Markers[Used++];
		Show(Marker, true);
		CastChecked<UCanvasPanelSlot>(Marker->Slot)->SetPosition(Position);
		Marker->UpdateTank(**It, *It == GetOwningPlayerPawn() ||
			(Turn.Phase == ETurnPhase::Acting && Turn.Player && It->GetPlayerState() == Turn.Player));
	}
	for (; Used < Markers.Num(); ++Used)
	{
		Show(Markers[Used], false);
	}
}

void UGameHUDWidget::UpdateWind(const AArtilleryGameState& State)
{
	const FVector Wind = State.GetWind()->GetWind();
	const float Strength = State.GetWind()->GetStrengthFraction();
	const int32 Force = FMath::RoundToInt(Strength * 10.0f);
	SetNumber(WindValue, Force);
	const FVector2D Direction(Wind.X, -Wind.Z);
	Show(WindPivot, Force > 0 && !Direction.IsNearlyZero());
	WindPivot->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)) + 90.0);
	WindArrow->SetRenderScale(FVector2D(FMath::Lerp(0.65f, 1.0f, Strength)));
	WindArrow->SetColorAndOpacity(FMath::Lerp(BasePowerColor, FullPowerColor, Strength));
	WindLabel->SetText(FText::FromString(FMath::IsNearlyZero(Wind.Y) ? TEXT("WIND") : Wind.Y > 0 ? TEXT("WIND NEAR") : TEXT("WIND FAR")));
}

void UGameHUDWidget::UpdateTurnOrder(const AArtilleryGameState& State)
{
	const auto& Turn = State.GetTurn();
	const bool bVisible = !State.GetMatch().bEnded && !Turn.Order.IsEmpty();
	Show(TurnOrderPanel, bVisible);
	if (!bVisible)
	{
		return;
	}

	const FLinearColor Gold = WindLabel->GetColorAndOpacity().GetSpecifiedColor();
	while (OrderRows.Num() <= Turn.Order.Num())
	{
		const bool bHeader = OrderRows.IsEmpty();
		FOrderRow& Row = OrderRows.AddDefaulted_GetRef();
		Row.Background = WidgetTree->ConstructWidget<UBorder>();
		Row.Background->SetPadding(FMargin(6, 3));
		TurnOrderList->AddChildToVerticalBox(Row.Background);
		auto* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Row.Background->SetContent(Line);
		auto Font = WindLabel->GetFont();
		Font.Size = bHeader ? 13 : 15;
		const auto AddText = [this, &Font]()
		{
			auto* Text = WidgetTree->ConstructWidget<UTextBlock>();
			Text->SetFont(Font);
			return Text;
		};
		Row.Position = AddText();
		auto* Place = WidgetTree->ConstructWidget<USizeBox>();
		Place->SetWidthOverride(28);
		Place->SetContent(Row.Position);
		Line->AddChildToHorizontalBox(Place);
		Row.Name = AddText();
		Row.Name->SetClipping(EWidgetClipping::ClipToBounds);
		Row.Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		Line->AddChildToHorizontalBox(Row.Name)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Row.Delay = AddText();
		auto* DelayColumn = WidgetTree->ConstructWidget<USizeBox>();
		DelayColumn->SetWidthOverride(60);
		DelayColumn->SetContent(Row.Delay);
		Row.Delay->SetJustification(ETextJustify::Center);
		Line->AddChildToHorizontalBox(DelayColumn);
		if (bHeader)
		{
			Row.Background->SetBrushColor(FLinearColor::Transparent);
			Row.Name->SetText(NSLOCTEXT("CombatHUD", "TurnOrder", "TURN ORDER"));
			Row.Delay->SetText(NSLOCTEXT("CombatHUD", "Delay", "DELAY"));
			Row.Name->SetColorAndOpacity(Gold);
			Row.Delay->SetColorAndOpacity(Gold);
		}
	}

	const auto* Local = GetOwningPlayer()->PlayerState.Get();
	for (int32 Index = 0; Index < OrderRows.Num() - 1; ++Index)
	{
		FOrderRow& Row = OrderRows[Index + 1];
		const auto* Player = Turn.Order.IsValidIndex(Index) ? Turn.Order[Index].Get() : nullptr;
		Show(Row.Background, Player != nullptr);
		if (!Player)
		{
			continue;
		}
		const bool bCurrent = Index == 0 && Turn.Player == Player;
		Row.Background->SetBrushColor(Player == Local ? FLinearColor(0.40f, 0.25f, 0.035f, 0.95f) : FLinearColor::Transparent);
		Row.Position->SetText(bCurrent ? INVTEXT(">") : FText::AsNumber(Index + 1));
		Row.Position->SetColorAndOpacity(bCurrent ? Gold : FLinearColor::White);
		const FString Name = Player->GetPlayerName();
		if (Row.DisplayName != Name)
		{
			Row.DisplayName = Name;
			Row.Name->SetText(FText::FromString(Name));
		}
		Row.Name->SetColorAndOpacity(Player->Team == ETeam::Red ? FLinearColor(1.0f, 0.38f, 0.32f) : FLinearColor(0.28f, 0.76f, 1.0f));
		if (Row.DisplayDelay != Player->Delay)
		{
			Row.DisplayDelay = Player->Delay;
			SetNumber(Row.Delay, Player->Delay);
		}
	}
}

void UGameHUDWidget::UpdateMatch(const AArtilleryGameState& State)
{
	const FMatchInfo& Match = State.GetMatch();
	const auto* Owner = GetOwningPlayer<AArtilleryPlayerController>();
	TerrainButton->SetVisibility(Owner && !Match.bEnded ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	if (Owner && !Match.bEnded)
	{
		TerrainLabel->SetText(Owner->IsTerrainCutaway()
			? NSLOCTEXT("CombatHUD", "FullTerrain", "FULL TERRAIN  [T]")
			: TerrainViewLabel);
	}
	const bool bScore = Match.Mode == EMatchMode::Score;
	SetNumber(BlueScore, bScore ? Match.BlueScore : State.CountPlayersLeft(ETeam::Blue));
	SetNumber(RedScore, bScore ? Match.RedScore : State.CountPlayersLeft(ETeam::Red));
	FString Label = TEXT("TANKS LEFT");
	if (bScore)
	{
		Label = Match.Rounds > 0 ? FString::Printf(TEXT("ROUND %d / %d"), Match.Round, Match.Rounds) : FString::Printf(TEXT("ROUND %d"), Match.Round);
	}
	RoundLabel->SetText(FText::FromString(Label));

	const FTurnInfo& Turn = State.GetTurn();
	Show(ResultPanel, Match.bEnded);
	Show(TurnPanel, !Match.bEnded && Turn.Player != nullptr);
	if (Match.bEnded)
	{
		const bool bBlue = Match.Winner == ETeam::Blue;
		const bool bDraw = Match.Winner == ETeam::None;
		ResultText->SetText(FText::FromString(bDraw ? TEXT("DRAW") : bBlue ? TEXT("BLUE TEAM WINS") : TEXT("RED TEAM WINS")));
		ResultText->SetColorAndOpacity(bDraw ? NormalResultColor : (bBlue ? BluePanel : RedPanel)->GetBrushColor());
		if (const auto* Controller = GetOwningPlayer<AArtilleryPlayerController>())
		{
			ReturnText->SetText(FText::FromString(FString::Printf(TEXT("Back to the menu in %d"), FMath::CeilToInt(Controller->GetTimeUntilMenu()))));
		}
	}
	else if (Turn.Player)
	{
		const bool bMine = Turn.Player == GetOwningPlayer()->PlayerState;
		Show(LocalTurn, bMine);
		Show(OtherTurn, !bMine);
		UTextBlock* Active = bMine ? LocalTurn : OtherTurn;
		FString Text = bMine ? FString(TEXT("YOUR TURN")) : Turn.Player->GetPlayerName().ToUpper() + TEXT("'S TURN");
		const int32 SecondsLeft = FMath::CeilToInt(State.GetTurnTimeLeft());
		const bool bActing = Turn.Phase == ETurnPhase::Acting;
		if (bActing)
		{
			Text += FString::Printf(TEXT("  %d"), SecondsLeft);
		}
		Active->SetText(FText::FromString(Text));
		Active->SetColorAndOpacity(bActing && SecondsLeft <= 5 ? WarningColor : NormalTurnColor);
	}
}

void UGameHUDWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	const auto* State = GetWorld()->GetGameState<AArtilleryGameState>();
	if (!State)
	{
		return;
	}
	UpdateTanks(*State);
	UpdateWind(*State);
	UpdateMatch(*State);
	UpdateTurnOrder(*State);
	const auto* Tank = Cast<ATankPawn>(GetOwningPlayerPawn());
	Show(PlayerBars, Tank && !State->GetMatch().bEnded);
	UpdateInventory(*State, Tank);
	if (Tank)
	{
		const float Health = Tank->GetHealth()->GetFraction();
		const float Power = Tank->GetWeapon()->GetPower();
		SetNumber(HealthValue, FMath::CeilToInt(Tank->GetHealth()->GetHealth()));
		HealthBar->SetPercent(Health);
		HealthBar->SetFillColorAndOpacity(FMath::Lerp(WarningColor, FullHealthColor, Health));
		MoveBar->SetPercent(Tank->GetMoveFraction());
		PowerBar->SetPercent(Power);
		PowerBar->SetFillColorAndOpacity(FMath::Lerp(BasePowerColor, FullPowerColor, Power));
	}
}
