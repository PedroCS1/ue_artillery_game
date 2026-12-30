#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArtilleryGameMode.h"
#include "ArtilleryGameState.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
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

#endif
