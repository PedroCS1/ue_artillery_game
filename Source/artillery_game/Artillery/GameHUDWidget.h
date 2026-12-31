#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameHUDWidget.generated.h"

class AArtilleryGameState;
class ATankPawn;
class UBorder;
class UButton;
class UCanvasPanel;
class UDamageTextWidget;
class UProgressBar;
class UTextBlock;
class UOverlay;
class UVerticalBox;

/** The range follows the projected barrel arc, including turns on sloped ground. */
UCLASS(Abstract)
class UAimDialWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void UpdateAim(const ATankPawn& Tank);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

	UPROPERTY(EditDefaultsOnly, Category = "Aim")
	FLinearColor RangeColor = FLinearColor(0.05f, 0.9f, 0.15f, 0.55f);

	UPROPERTY(EditDefaultsOnly, Category = "Aim", meta = (ClampMin = "0.01", ClampMax = "1"))
	float RangeThickness = 0.45f;

private:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> NeedlePivot;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> AngleText;

	TArray<FVector2D> Range;
};

UCLASS(Abstract)
class UTankMarkerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void UpdateTank(const ATankPawn& Tank, bool bShowAim);

private:
	UPROPERTY(EditDefaultsOnly, Category = "Tank")
	FLinearColor RedColor = FLinearColor(1.0f, 0.1f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "Tank")
	FLinearColor BlueColor = FLinearColor(0.1f, 0.6f, 1.0f);

	UPROPERTY(EditDefaultsOnly, Category = "Tank")
	FLinearColor LowHealthColor = FLinearColor(1.0f, 0.1f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "Tank")
	FLinearColor FullHealthColor = FLinearColor(0.1f, 0.8f, 0.15f);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UAimDialWidget> AimDial;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> TankHealth;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PlayerName;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> TeamSwatch;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> NamePlate;
};

UCLASS(Abstract)
class UGameHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shows the damage a tank took, at a place in the world. */
	void ShowDamage(const FVector& WorldLocation, float Damage);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	TSubclassOf<UDamageTextWidget> DamageTextClass;

	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	FLinearColor WarningColor = FLinearColor(1.0f, 0.1f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	FLinearColor FullPowerColor = FLinearColor(1.0f, 0.1f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	FLinearColor FullHealthColor = FLinearColor(0.1f, 0.8f, 0.15f);

private:
	void BuildInventory();
	void UpdateInventory(const AArtilleryGameState& State, const ATankPawn* Tank);

	TArray<class UInventoryButton*> ItemSlots;
	UBorder* InventoryPanel = nullptr;

	void UpdateTanks(const AArtilleryGameState& State);
	void UpdateWind(const AArtilleryGameState& State);
	void UpdateMatch(const AArtilleryGameState& State);
	void UpdateTurnOrder(const AArtilleryGameState& State);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> TurnOrderPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> TurnOrderList;

	/** Owned by TurnOrderList. Row zero holds the column headings. */
	struct FOrderRow
	{
		UBorder* Background;
		UTextBlock* Position;
		UTextBlock* Name;
		UTextBlock* Delay;
		FString DisplayName;
		int32 DisplayDelay = INDEX_NONE;
	};
	TArray<FOrderRow> OrderRows;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> TerrainButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> TerrainLabel;

	FText TerrainViewLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> TankLayer;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UCanvasPanel> WindPivot;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WindArrow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTankMarkerWidget> MarkerPreview;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WindValue;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WindLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RedScore;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> BlueScore;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> RoundLabel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ResultText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ReturnText;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> HealthValue;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> LocalTurn;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> OtherTurn;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> HealthBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> MoveBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UProgressBar> PowerBar;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> BluePanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> RedPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> TurnPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UBorder> ResultPanel;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UVerticalBox> PlayerBars;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTankMarkerWidget>> Markers;

	FLinearColor NormalTurnColor;
	FLinearColor NormalResultColor;
	FLinearColor BasePowerColor;
};
