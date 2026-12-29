#include "Misc/App.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArtilleryCameraManager.h"
#include "ArtilleryGameState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "ProjectileBase.h"
#include "TankPawn.h"
#include "Tests/AutomationCommon.h"
#include "WeaponComponent.h"

namespace
{
	/** Longer than any step should take. */
	constexpr double StepLimit = 60.0;
	/** Long enough for the camera to arrive, wherever it came from. */
	constexpr double SettleTime = 2.0;
	/** How long the camera waits before returning to the action. */
	constexpr double ReturnDelay = 2.0;
	/** How far off-centre the camera may be once it has had time to catch up, in cm. */
	constexpr double CameraTolerance = 100.0;

	/**
	 * One player against one bot. The player holds the fire key through a full-power shot, looks at their own tank with
	 * the same key while the bot plays, then zooms and drags during their next turn.
	 */
	class FMoveCamera : public IAutomationLatentCommand
	{
	public:
		explicit FMoveCamera(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			const ATankPawn* Tank = Controller ? Cast<ATankPawn>(Controller->GetPawn()) : nullptr;
			const AArtilleryGameState* GameState = World ? World->GetGameState<AArtilleryGameState>() : nullptr;
			AArtilleryCameraManager* Camera = Controller ? Cast<AArtilleryCameraManager>(Controller->PlayerCameraManager) : nullptr;
			if (!Tank || !GameState || !Camera)
			{
				return false;
			}
			const FTurnInfo& Turn = GameState->GetTurn();
			const bool bActing = Turn.Phase == ETurnPhase::Acting;
			const bool bMine = Turn.Player == Controller->PlayerState;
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

			const AProjectileBase* Shell = nullptr;
			for (TActorIterator<AProjectileBase> It(World); It; ++It)
			{
				if (!It->HasImpacted())
				{
					Shell = *It;
				}
			}
			const FVector CameraLocation = Camera->GetCameraLocation();
			const FVector TankLocation = Tank->GetActorLocation();
			const double FromTank = FMath::Abs(CameraLocation.X - TankLocation.X);

			switch (Step)
			{
			case EStep::WaitForPlayer:
				if (bMine && bActing)
				{
					Press(*Controller, EKeys::SpaceBar, IE_Pressed);
					Next(EStep::HoldThroughShot, Now);
				}
				break;

			case EStep::HoldThroughShot:
				if (Shell)
				{
					Test.TestEqual(TEXT("The shot fired by itself at full power"), Tank->GetWeapon()->GetPower(), 1.0f);
					const double ShellFromTank = FMath::Abs(Shell->GetActorLocation().X - TankLocation.X);
					if (ShellFromTank > 1500.0)
					{
						Test.TestTrue(TEXT("The camera follows the shell while the fire key is still held"),
							FMath::Abs(CameraLocation.X - Shell->GetActorLocation().X) < FromTank);
						Press(*Controller, EKeys::SpaceBar, IE_Released);
						Next(EStep::WaitForBot, Now);
					}
				}
				break;

			case EStep::WaitForBot:
				if (!bMine && bActing)
				{
					Press(*Controller, EKeys::SpaceBar, IE_Pressed);
					Next(EStep::Focus, Now);
				}
				break;

			case EStep::Focus:
				if (Elapsed > SettleTime)
				{
					Test.TestTrue(TEXT("Holding the focus key shows the player's own tank"), FromTank < CameraTolerance);
					Press(*Controller, EKeys::SpaceBar, IE_Released);
					Next(EStep::FocusReleased, Now);
				}
				break;

			case EStep::FocusReleased:
				if (Elapsed < ReturnDelay - 0.1)
				{
					Test.TestTrue(TEXT("The camera stays on the player's tank during the return delay"),
						FromTank < CameraTolerance);
					break;
				}

				if (const AActor* Subject = Shell ? static_cast<const AActor*>(Shell) : bActing && !bMine && Turn.Player ? Turn.Player->GetPawn() : nullptr)
				{
					// Finishes only once the camera is back on what the turn is about.
					if (FMath::Abs(CameraLocation.X - Subject->GetActorLocation().X) < CameraTolerance)
					{
						Test.AddInfo(FString::Printf(TEXT("The camera was back after %.2f s"), Elapsed));
						Next(EStep::WaitForSecondTurn, Now);
					}
				}
				break;

			case EStep::WaitForSecondTurn:
				if (!bMine || !bActing)
				{
					StepTime = Now;
				}
				else if (Elapsed > SettleTime)
				{
					Test.TestTrue(TEXT("The camera shows the player's tank on their turn"), FromTank < CameraTolerance);
					StartDepth = CameraLocation.Y - TankLocation.Y;
					Controller->InputKey(FInputKeyEventArgs::CreateSimulated(EKeys::MouseWheelAxis, IE_Axis, 2.0f, 1));
					Next(EStep::Zoom, Now);
				}
				break;

			case EStep::Zoom:
				if (Elapsed > SettleTime)
				{
					const double Ratio = (CameraLocation.Y - TankLocation.Y) / StartDepth;
					Test.TestTrue(FString::Printf(TEXT("Two notches zoom in by two steps (%.3f of the distance)"), Ratio),
						FMath::IsNearlyEqual(Ratio, 1.0 / FMath::Square(1.15), 0.01));

					if (!FApp::CanEverRender())
					{
						Test.AddInfo(TEXT("Dragging was not tested. It needs a screen, so run without -nullrhi, for example with -RenderOffscreen."));
						return true;
					}
					Test.TestTrue(TEXT("The tank is in view"), Controller->ProjectWorldLocationToScreen(TankLocation, TankOnScreen));
					Grabbed = TankLocation;
					Camera->SetDragging(true);
					Camera->Drag(TankOnScreen, TankOnScreen + DragDistance);
					Next(EStep::Drag, Now);
				}
				break;

			case EStep::Drag:
				if (Elapsed > SettleTime)
				{
					FVector2D OnScreen;
					Controller->ProjectWorldLocationToScreen(Grabbed, OnScreen);
					const FVector2D Moved = OnScreen - TankOnScreen;
					Test.TestTrue(FString::Printf(TEXT("The grabbed point stays under the cursor (moved %s)"), *Moved.ToString()),
						Moved.Equals(DragDistance, 2.0));
					Camera->SetDragging(false);
					Next(EStep::DragReleased, Now);
				}
				break;

			case EStep::DragReleased:
				if (Elapsed < ReturnDelay - 0.1)
				{
					FVector2D OnScreen;
					Controller->ProjectWorldLocationToScreen(Grabbed, OnScreen);
					Test.TestTrue(TEXT("The camera stays at the dragged position during the return delay"),
						(OnScreen - TankOnScreen).Equals(DragDistance, 2.0));
				}
				else if (Elapsed > ReturnDelay + SettleTime)
				{
					Test.TestTrue(TEXT("The camera goes back after a drag"), FromTank < 10.0);
					return true;
				}
				break;
			}
			return false;
		}

	private:
		enum class EStep { WaitForPlayer, HoldThroughShot, WaitForBot, Focus, FocusReleased, WaitForSecondTurn, Zoom, Drag, DragReleased };

		static void Press(APlayerController& Controller, const FKey& Key, EInputEvent Event)
		{
			Controller.InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Event == IE_Pressed ? 1.0f : 0.0f));
		}

		void Next(EStep NewStep, double Now)
		{
			Step = NewStep;
			StepTime = Now;
		}

		/** In pixels: right and down. */
		const FVector2D DragDistance = FVector2D(150.0, 80.0);

		FAutomationTestBase& Test;
		EStep Step = EStep::WaitForPlayer;
		double StepTime = -1.0;
		double StartDepth = 1.0;
		FVector Grabbed = FVector::ZeroVector;
		FVector2D TankOnScreen = FVector2D::ZeroVector;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCameraControlTest, "Artillery.Camera.Controls",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FCameraControlTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_PlayerVsBot"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FMoveCamera(*this));
	return true;
}

#endif
