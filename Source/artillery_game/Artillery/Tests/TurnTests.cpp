#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArtilleryGameMode.h"
#include "ArtilleryGameState.h"
#include "ArtilleryPlayerState.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "BotController.h"
#include "Camera/PlayerCameraManager.h"
#include "Framework/Application/SlateApplication.h"
#include "InventoryButton.h"
#include "Components/HorizontalBox.h"
#include "Layout/WidgetPath.h"
#include "GameHUDWidget.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "ProjectileBase.h"
#include "TankPawn.h"
#include "Tests/AutomationCommon.h"
#include "WeaponComponent.h"
#include "WindComponent.h"

namespace
{
	/** Longer than any step should take. */
	constexpr double StepLimit = 60.0;
	/** A few frames, since the test only looks once per frame. */
	constexpr double TimeTolerance = 0.25;
	/** How far off-centre the camera may be once it has had time to catch up, in cm. */
	constexpr double CameraTolerance = 100.0;

	/** One player against one bot: the player's time runs out, the bot shoots, then the player shoots at nothing. */
	class FPlayTurns : public IAutomationLatentCommand
	{
	public:
		explicit FPlayTurns(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			const AArtilleryGameMode* GameMode = World ? World->GetAuthGameMode<AArtilleryGameMode>() : nullptr;
			const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			ATankPawn* Tank = Controller ? Cast<ATankPawn>(Controller->GetPawn()) : nullptr;
			if (!GameMode || !Tank)
			{
				return false;
			}
			const AArtilleryGameState* State = World->GetGameState<AArtilleryGameState>();
			const FTurnInfo& Turn = State->GetTurn();
			const FVector Wind = State->GetWind()->GetWind();
			const bool bMine = Turn.Player == Controller->PlayerState;
			const bool bActing = Turn.Phase == ETurnPhase::Acting;
			UWeaponComponent* Weapon = Tank->GetWeapon();
			const double Now = World->GetTimeSeconds();
			if (StepTime < 0.0)
			{
				StepTime = Now;
			}
			const double Elapsed = Now - StepTime;
			if (Elapsed > StepLimit)
			{
				Test.AddError(FString::Printf(TEXT("Step %d never finished"), static_cast<int32>(Step)));
				return true;
			}

			const double CameraX = Controller->PlayerCameraManager->GetCameraLocation().X;

			AProjectileBase* Shell = nullptr;
			int32 Flying = 0;
			for (TActorIterator<AProjectileBase> It(World); It; ++It)
			{
				if (!It->HasImpacted())
				{
					Shell = *It;
					++Flying;
				}
			}
			Test.TestTrue(TEXT("At most one shell is in the air"), Flying <= 1);
			Test.TestTrue(TEXT("Nobody acts while a shell is in the air"), Flying == 0 || !bActing);

			switch (Step)
			{
			case EStep::WaitForPlayer:
				if (bMine && bActing)
				{
					if (!Test.TestEqual(TEXT("Player and bot in the turn list"), Turn.Order.Num(), 2))
					{
						return true;
					}
					Test.TestTrue(TEXT("Current player leads the list"), Turn.Order[0] == Turn.Player);
					Test.TestTrue(TEXT("Both start without delay"), Turn.Order[0]->Delay == 0 && Turn.Order[1]->Delay == 0);
					ExpectedNext = Turn.Order[1];
					// This test requires an ordinary bot shot and strict alternation.
					ExpectedNext->Inventory.Reset();
					TurnWind = Wind;
					Next(EStep::RunOutOfTime, Now);
				}
				break;

			case EStep::RunOutOfTime:
				if (bMine && Wind != TurnWind)
				{
					Test.AddError(TEXT("Wind changed during the player's turn"));
					return true;
				}
				// Still charging when the time runs out.
				if (Elapsed > GameMode->GetTurnDuration() - 1.0)
				{
					Weapon->StartCharge();
				}
				if (!bMine)
				{
					Test.TestTrue(TEXT("The forecast player acts next"), Turn.Player == ExpectedNext.Get());
					Test.TestTrue(TEXT("The order rotates with the turn"), Turn.Order.Num() == 2 &&
						Turn.Order[0] == Turn.Player && Turn.Order[1] == Controller->PlayerState);
					Test.TestTrue(TEXT("The turn lasted its full time"), FMath::IsNearlyEqual(Elapsed, GameMode->GetTurnDuration(), TimeTolerance));
					Test.TestEqual(TEXT("The unfinished charge fired nothing"), Flying, 0);
					Test.TestTrue(TEXT("The weapon is locked"), Weapon->GetState() == EWeaponState::Locked);
					StartLocation = Tank->GetActorLocation();
					StartAim = Tank->GetAimAngle();
					Next(EStep::BotActs, Now);
				}
				break;

			case EStep::BotActs:
				// Everything the player tries outside of their turn must be ignored.
				Tank->Drive(-Tank->GetActorForwardVector().X);
				Tank->AdjustAim(1.0f);
				Weapon->StartCharge();
				if (Shell)
				{
					Test.TestTrue(TEXT("The shell is the bot's"), Shell->GetInstigator() != Tank);
					Test.TestEqual(TEXT("The player could not aim"), Tank->GetAimAngle(), StartAim);
					Test.TestTrue(TEXT("The player could not drive"), FMath::Abs(Tank->GetActorLocation().X - StartLocation.X) < 5.0);
					Test.TestTrue(TEXT("The player could not charge"), Weapon->GetState() == EWeaponState::Locked);
					CheckCamera(TEXT("the bot's tank during its turn"), CameraX, Shell->GetInstigator()->GetActorLocation().X);
					Next(EStep::BotShellFlies, Now);
				}
				break;

			case EStep::BotShellFlies:
				if (Shell)
				{
					ShellX = Shell->GetActorLocation().X;
				}
				else
				{
					Next(EStep::DelayAfterHit, Now);
				}
				break;

			case EStep::DelayAfterHit:
				if (bActing)
				{
					CheckDelay(Elapsed, *GameMode);
					Test.TestTrue(TEXT("The player is next"), bMine);
					CheckCamera(TEXT("the place where the bot's shell landed"), CameraX, ShellX);
					TurnWind = Wind;
					Weapon->StartCharge(0.5f);
					Next(EStep::PlayerCharges, Now);
				}
				break;

			case EStep::PlayerCharges:
				Test.TestEqual(TEXT("Wind stays constant while charging"), Wind, TurnWind);
				if (Shell)
				{
					Test.TestTrue(TEXT("Shooting ended the turn"), Turn.Phase == ETurnPhase::ShotFlying);
					CheckCamera(TEXT("the player's tank during their turn"), CameraX, Tank->GetActorLocation().X);
					// So high that it cannot reach anything before it destroys itself.
					Shell->SetActorLocation(Shell->GetActorLocation() + FVector(0.0, 0.0, 500000.0), false, nullptr, ETeleportType::TeleportPhysics);
					Missed = Shell;
					Next(EStep::PlayerShellFlies, Now);
				}
				break;

			case EStep::PlayerShellFlies:
				Test.TestEqual(TEXT("Wind stays constant during flight"), Wind, TurnWind);
				if (!Shell)
				{
					Test.TestFalse(TEXT("The shell destroyed itself without a hit"), Missed.IsValid());
					Test.AddInfo(FString::Printf(TEXT("The shell destroyed itself after %.2f s"), Elapsed));
					Next(EStep::DelayAfterMiss, Now);
				}
				break;

			case EStep::DelayAfterMiss:
				if (bActing)
				{
					CheckDelay(Elapsed, *GameMode);
					Test.TestFalse(TEXT("The bot is next"), bMine);
					return true;
				}
				break;
			}
			return false;
		}

	private:
		enum class EStep { WaitForPlayer, RunOutOfTime, BotActs, BotShellFlies, DelayAfterHit, PlayerCharges, PlayerShellFlies, DelayAfterMiss };

		void CheckDelay(double Elapsed, const AArtilleryGameMode& GameMode)
		{
			Test.AddInfo(FString::Printf(TEXT("The next turn started %.2f s after the shell was gone"), Elapsed));
			Test.TestTrue(TEXT("The next turn waited for the delay"), FMath::IsNearlyEqual(Elapsed, GameMode.GetNextTurnDelay(), TimeTolerance));
		}

		void CheckCamera(const TCHAR* Subject, double CameraX, double SubjectX)
		{
			Test.AddInfo(FString::Printf(TEXT("The camera was %.0f cm from %s"), FMath::Abs(CameraX - SubjectX), Subject));
			Test.TestTrue(FString::Printf(TEXT("The camera shows %s"), Subject), FMath::Abs(CameraX - SubjectX) < CameraTolerance);
		}

		void Next(EStep NewStep, double Now)
		{
			Step = NewStep;
			StepTime = Now;
		}

		FAutomationTestBase& Test;
		EStep Step = EStep::WaitForPlayer;
		double StepTime = -1.0;
		FVector StartLocation = FVector::ZeroVector;
		FVector TurnWind = FVector::ZeroVector;
		TWeakObjectPtr<AArtilleryPlayerState> ExpectedNext;
		float StartAim = 0.0f;
		double ShellX = 0.0;
		TWeakObjectPtr<AProjectileBase> Missed;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTurnFlowTest, "Artillery.Turns.Flow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FTurnFlowTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_PlayerVsBot"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FPlayTurns(*this));
	return true;
}

DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FCheckShotInventory, FAutomationTestBase*, Test);

bool FCheckShotInventory::Update()
{
	UWorld* World = AutomationCommon::GetAnyGameWorld();
	APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	ATankPawn* Tank = Controller ? Cast<ATankPawn>(Controller->GetPawn()) : nullptr;
	auto* Player = Tank ? Tank->GetPlayerState<AArtilleryPlayerState>() : nullptr;
	auto* State = World ? World->GetGameState<AArtilleryGameState>() : nullptr;
	if (!Player || !State || State->GetTurn().Player != Player || State->GetTurn().Phase != ETurnPhase::Acting)
	{
		return false;
	}

	UWeaponComponent* Weapon = Tank->GetWeapon();
	Test->TestEqual(TEXT("Two starting items"), Player->Inventory.Num(), 2);
	Player->Inventory.Add(EShotItem::Dual);
	Weapon->ToggleSpade();
	Weapon->StartCharge();
	Tank->EndTurn();
	Tank->StartTurn();
	Test->TestTrue(TEXT("Timeout clears selection"), Weapon->GetSelectedItem() == EShotItem::None);
	Test->TestTrue(TEXT("Timeout preserves Spade"), Player->HasItem(EShotItem::Spade));

	AProjectileBase* First = nullptr;
	FOnProjectileFinished* Second = nullptr;
	const FDelegateHandle Handle = Weapon->OnShotFired.AddLambda([&](AProjectileBase& Shell, FOnProjectileFinished* Extra)
	{
		First = &Shell;
		Second = Extra;
	});
	auto Fire = [&]()
	{
		First = nullptr;
		Second = nullptr;
		Weapon->StartCharge();
		Weapon->ReleaseCharge();
		Test->TestTrue(TEXT("Shot clears selection"), Weapon->GetSelectedItem() == EShotItem::None);
	};

	Weapon->ToggleDual();
	Fire();
	Test->TestEqual(TEXT("Dual charges its delay once"), Player->Delay, Player->DualDelay);
	Test->TestEqual(TEXT("Only one entry spent"), Player->Inventory.Num(), 2);
	Test->TestTrue(TEXT("One Dual remains"), Player->HasItem(EShotItem::Dual));
	if (Test->TestTrue(TEXT("Dual queues a second launch"), First && Second))
	{
		First->Destroy();
		Test->TestTrue(TEXT("Turn waits for the queued shell"), State->GetTurn().Phase == ETurnPhase::ShotFlying);
	}

	// Simulate subsequent weapon turns before the next game mode timer runs.
	Weapon->ResetForTurn();
	Weapon->ToggleSpade();
	Fire();
	Test->TestNull(TEXT("Dual does not carry over"), Second);
	Test->TestEqual(TEXT("Spade adds its own cost"), Player->Delay, Player->DualDelay + Player->SpadeDelay);
	Test->TestFalse(TEXT("Spade spent"), Player->HasItem(EShotItem::Spade));
	const float SpadeDepth = First ? First->GetCraterDepth() : 0.0f;
	const float SpadeRadius = First ? First->GetCraterRadius() : 0.0f;
	if (First)
	{
		First->Destroy();
	}
	Weapon->ResetForTurn();
	Weapon->ToggleSpade();
	Test->TestTrue(TEXT("Cannot select missing item"), Weapon->GetSelectedItem() == EShotItem::None);
	Fire();
	if (Test->TestNotNull(TEXT("Normal shot fires"), First))
	{
		Test->TestEqual(TEXT("Spade depth is five times the next normal shot"), SpadeDepth, First->GetCraterDepth() * 5.0f, 0.01f);
		Test->TestEqual(TEXT("Only Spade has five times the area"), SpadeRadius, First->GetCraterRadius() * FMath::Sqrt(5.0f), 0.01f);
		First->Destroy();
	}
	Weapon->OnShotFired.Remove(Handle);
	Test->TestTrue(TEXT("Second Dual can be spent"), Player->ConsumeItem(EShotItem::Dual));
	Test->TestFalse(TEXT("No third Dual"), Player->ConsumeItem(EShotItem::Dual));
	Player->ResetInventory();
	Test->TestEqual(TEXT("Match reset clears delay"), Player->Delay, 0);
	Test->TestTrue(TEXT("Match reset restores both items"), Player->HasItem(EShotItem::Dual) && Player->HasItem(EShotItem::Spade));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShotInventoryTest, "Artillery.Turns.Inventory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FShotInventoryTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_PlayerVsBot"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FCheckShotInventory(this));
	return true;
}

namespace
{
	class FCheckItemTurns : public IAutomationLatentCommand
	{
	public:
		explicit FCheckItemTurns(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			auto* State = World ? World->GetGameState<AArtilleryGameState>() : nullptr;
			auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
			auto* Me = Controller ? Controller->GetPlayerState<AArtilleryPlayerState>() : nullptr;
			if (FPlatformTime::Seconds() - Started > StepLimit)
			{
				Test.AddError(TEXT("Timed out waiting for the item turn sequence"));
				return true;
			}
			if (!Me || !State || !Me->GetPawn())
			{
				return false;
			}
			const auto& Turn = State->GetTurn();
			if (Turn.Phase != ETurnPhase::Acting)
			{
				// Resolve shots without damaging either tank.
				for (TActorIterator<AProjectileBase> It(World); It; ++It)
				{
					It->Destroy();
				}
				return false;
			}
			if (Turn.Player == Me)
			{
				if (bFired)
				{
					Test.TestEqual(TEXT("Dual grants three intervening turns"), BotTurns, 3);
					Test.TestEqual(TEXT("Dual delay exhausted"), Me->Delay, 0);
					Test.TestTrue(TEXT("Bot spent Spade and incurred its delay"),
						Bot.IsValid() && Bot->Inventory.IsEmpty() && Bot->Delay == 1);
					Test.TestTrue(TEXT("Forecast repeats our turn after Spade"), Turn.Order.Num() == 2 && Turn.Order[1] == Me);
					return true;
				}
				auto* Weapon = CastChecked<ATankPawn>(Me->GetPawn())->GetWeapon();
				if (++PreviewFrames < 5)
				{
					return false;
				}
				if (FApp::CanEverRender())
				{
					TArray<UUserWidget*> Screens;
					UWidgetBlueprintLibrary::GetAllWidgetsOfClass(World, Screens, UGameHUDWidget::StaticClass(), true);
					auto* Row = Screens.IsEmpty() ? nullptr : Cast<UHorizontalBox>(Screens[0]->GetWidgetFromName(TEXT("InventoryRow")));
					if (!Test.TestTrue(TEXT("Two inventory icons"), Row && Row->GetChildrenCount() == 2))
					{
						return true;
					}
					auto* Dual = CastChecked<UInventoryButton>(Row->GetChildAt(0));
					auto* Spade = CastChecked<UInventoryButton>(Row->GetChildAt(1));
					if (PreviewFrames == 5)
					{
						if (!Click(*Spade) || !Test.TestTrue(TEXT("Click selects Spade"), Weapon->GetSelectedItem() == EShotItem::Spade)
							|| !Click(*Spade) || !Test.TestTrue(TEXT("Click again cancels"), Weapon->GetSelectedItem() == EShotItem::None)
							|| !Click(*Spade) || !Click(*Dual))
						{
							return true;
						}
						return false;
					}
					Test.TestTrue(TEXT("Click switches to Dual without charging"),
						Weapon->GetSelectedItem() == EShotItem::Dual && Weapon->GetState() == EWeaponState::Ready);
					Test.TestTrue(TEXT("Selection highlighted"), Dual->GetStyle().Normal.TintColor != Spade->GetStyle().Normal.TintColor);
					if (PreviewFrames == 6 && FParse::Param(FCommandLine::Get(), TEXT("CaptureInventory")))
					{
						FScreenshotRequest::RequestScreenshot(TEXT("InventoryHUD.png"), true, false);
						return false;
					}
				}
				else
				{
					Weapon->ToggleDual();
				}
				Weapon->StartCharge();
				Weapon->ReleaseCharge();
				bFired = true;
				return false;
			}
			auto* Other = CastChecked<AArtilleryPlayerState>(Turn.Player.Get());
			if (Other->LastTurnNumber != LastTurn)
			{
				LastTurn = Other->LastTurnNumber;
				Bot = Other;
				FBotSettings Settings;
				Settings.ItemUseChance = 0.0f;
				if (bFired && ++BotTurns == 3)
				{
					Other->Inventory = { EShotItem::Spade };
					Settings.ItemUseChance = 1.0f;
				}
				CastChecked<ABotController>(Other->GetOwningController())->SetSettings(Settings);
			}
			return false;
		}

	private:
		FAutomationTestBase& Test;
		bool Click(UInventoryButton& Button)
		{
			auto& App = FSlateApplication::Get();
			const FGeometry& Geometry = Button.GetCachedGeometry();
			const FVector2D Center = Geometry.LocalToAbsolute(Geometry.GetLocalSize() * 0.5);
			const FWidgetPath Path = App.LocateWindowUnderMouse(Center, App.GetInteractiveTopLevelWindows());
			if (!Test.TestTrue(TEXT("Mouse hits inventory button"), Path.ContainsWidget(Button.GetCachedWidget().Get())))
			{
				Test.AddError(FString::Printf(TEXT("Icon center %s, size %s"), *Center.ToString(), *FVector2D(Geometry.GetLocalSize()).ToString()));
				return false;
			}
			const TSet<FKey> Pressed{ EKeys::LeftMouseButton };
			const TSet<FKey> Released;
			App.RoutePointerMoveEvent(Path, FPointerEvent(0, Center, Center - FVector2D(1, 0), Released, EKeys::Invalid, 0, FModifierKeysState()), false);
			App.RoutePointerDownEvent(Path, FPointerEvent(0, Center, Center, Pressed, EKeys::LeftMouseButton, 0, FModifierKeysState()));
			App.RoutePointerUpEvent(Path, FPointerEvent(0, Center, Center, Released, EKeys::LeftMouseButton, 0, FModifierKeysState()));
			return true;
		}

		double Started = FPlatformTime::Seconds();
		TWeakObjectPtr<AArtilleryPlayerState> Bot;
		int32 LastTurn = INDEX_NONE;
		int32 BotTurns = 0;
		int32 PreviewFrames = 0;
		bool bFired = false;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FItemTurnsTest, "Artillery.Turns.ItemDelay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FItemTurnsTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_PlayerVsBot"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FCheckItemTurns(*this));
	return true;
}

namespace
{
	class FCheckDualTrajectory : public IAutomationLatentCommand
	{
	public:
		explicit FCheckDualTrajectory(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
			auto* State = World ? World->GetGameState<AArtilleryGameState>() : nullptr;
			if (FPlatformTime::Seconds() - Started > StepLimit)
			{
				Test.AddError(TEXT("Timed out waiting for Dual impacts"));
				return true;
			}
			if (!Controller || !State)
			{
				return false;
			}
			const auto& Turn = State->GetTurn();
			const double Now = World->GetTimeSeconds();
			if (FiredAt < 0.0)
			{
				auto* Tank = Cast<ATankPawn>(Controller->GetPawn());
				if (!Tank || Turn.Player != Controller->PlayerState || Turn.Phase != ETurnPhase::Acting)
				{
					return false;
				}
				FiredAt = Now;
				auto* Weapon = Tank->GetWeapon();
				Weapon->ToggleDual();
				Weapon->StartCharge();
				Weapon->ReleaseCharge();
			}
			for (TActorIterator<AProjectileBase> It(World); It; ++It)
			{
				if (It->GetInstigatorController() != Controller)
				{
					continue;
				}
				if (!Lead.IsValid())
				{
					Lead = *It;
				}
				else if (*It != Lead.Get() && !Follow.IsValid())
				{
					Follow = *It;
					Test.TestTrue(TEXT("Second launch follows the first by a quarter second"),
						FMath::IsNearlyEqual(Now - FiredAt, 0.25, 0.06));
				}
			}
			if (Lead.IsValid() && Lead->HasImpacted() && HitAt < 0.0)
			{
				HitAt = Now;
				Impact = Lead->GetActorLocation();
				Test.TestTrue(TEXT("First impact keeps turn in flight"), Turn.Phase == ETurnPhase::ShotFlying);
			}
			if (Follow.IsValid() && Follow->HasImpacted())
			{
				Test.TestTrue(TEXT("Impacts separated by firing interval"), HitAt >= 0.0 && FMath::IsNearlyEqual(Now - HitAt, 0.25, 0.06));
				Test.TestEqual(TEXT("Both shots impact the same location"), Follow->GetActorLocation(), Impact, 0.01f);
				Test.TestTrue(TEXT("Second impact completes the turn"), Turn.Phase == ETurnPhase::Waiting);
				Test.AddInfo(FString::Printf(TEXT("Dual impacts at %s and %s, %.3f s apart"),
					*Impact.ToString(), *Follow->GetActorLocation().ToString(), Now - HitAt));
				return true;
			}
			if (Now - FiredAt > 5.0)
			{
				Test.AddError(TEXT("The low-power Dual shot did not land twice"));
				return true;
			}
			return false;
		}

	private:
		FAutomationTestBase& Test;
		double Started = FPlatformTime::Seconds();
		double FiredAt = -1.0;
		double HitAt = -1.0;
		FVector Impact = FVector::ZeroVector;
		TWeakObjectPtr<AProjectileBase> Lead;
		TWeakObjectPtr<AProjectileBase> Follow;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDualTrajectoryTest, "Artillery.Turns.DualTrajectory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDualTrajectoryTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_PlayerVsBot"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FCheckDualTrajectory(*this));
	return true;
}

#endif
