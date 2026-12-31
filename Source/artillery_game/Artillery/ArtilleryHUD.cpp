#include "ArtilleryHUD.h"

#include "GameHUDWidget.h"
#include "GameFramework/PlayerController.h"
#include "UObject/ConstructorHelpers.h"

AArtilleryHUD::AArtilleryHUD()
{
	static ConstructorHelpers::FClassFinder<UGameHUDWidget> HUDWidget(TEXT("/Game/Artillery/UI/WBP_InGameHUD"));
	ScreenClass = HUDWidget.Class;
}

void AArtilleryHUD::BeginPlay()
{
	Super::BeginPlay();
	if (ScreenClass && PlayerOwner && PlayerOwner->IsLocalController())
	{
		Screen = CreateWidget<UGameHUDWidget>(PlayerOwner, ScreenClass);
		Screen->AddToPlayerScreen();
	}
}

void AArtilleryHUD::ShowDamage(const FVector& WorldLocation, float Damage)
{
	if (Screen)
	{
		Screen->ShowDamage(WorldLocation, Damage);
	}
}

void AArtilleryHUD::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Screen)
	{
		Screen->RemoveFromParent();
	}
	Super::EndPlay(Reason);
}
