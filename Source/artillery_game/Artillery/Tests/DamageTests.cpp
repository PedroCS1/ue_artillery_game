#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArtilleryGameMode.h"
#include "ArtilleryGameState.h"
#include "ArtilleryPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HealthComponent.h"
#include "ProjectileBase.h"
#include "ShellMovementComponent.h"
#include "TankPawn.h"
#include "Tests/AutomationCommon.h"
#include "WeaponComponent.h"

namespace
{
	/** Longer than any step should take, a full turn included. */
	constexpr double DamageStepLimit = 90.0;

	/**
	 * One player against one bot. The test moves every shell to the bot's tank, whoever fired it:
	 * a direct hit, a near miss, then direct hits until the tank is destroyed. Last, the player falls off the map.
	 */
	class FDamageTanks : public IAutomationLatentCommand
	{
	public:
		explicit FDamageTanks(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
			if (!Controller || !World->GetAuthGameMode<AArtilleryGameMode>())
			{
				return false;
			}
			const APlayerState* Me = Controller->PlayerState;
			const APlayerState* Bot = nullptr;
			for (const APlayerState* Player : World->GetGameState()->PlayerArray)
			{
				Bot = Player != Me ? Player : Bot;
			}
			if (!Bot)
			{
				return false;
			}
			const FTurnInfo& Turn = World->GetGameState<AArtilleryGameState>()->GetTurn();
			const bool bActing = Turn.Phase == ETurnPhase::Acting;
			const bool bMine = Turn.Player == Me;
			ATankPawn* Mine = Cast<ATankPawn>(Me->GetPawn());
			ATankPawn* Target = Cast<ATankPawn>(Bot->GetPawn());

			const double Now = World->GetTimeSeconds();
			if (StepTime < 0.0)
			{
				StepTime = Now;
			}
			if (Now - StepTime > DamageStepLimit)
			{
				Test.AddError(FString::Printf(TEXT("Step %d never finished"), static_cast<int32>(Step)));
				return true;
			}

			switch (Step)
			{
			case EStep::Shoot:
				if (bActing && bMine && Mine && Mine->GetWeapon()->GetState() == EWeaponState::Ready)
				{
					Mine->GetWeapon()->StartCharge(0.2f);
				}
				for (TActorIterator<AProjectileBase> It(World); It && Target; ++It)
				{
					if (!It->HasImpacted())
					{
						Shell = *It;
						bDirect = ShotsLanded != 1;
						HealthBefore = Target->GetHealth()->GetHealth();
						// The bot's own shells pass through it, so only the player's can hit it directly.
						bOwnShell = It->GetInstigator() == Target;
						const double Side = bDirect && !bOwnShell ? 0.0 : NearMiss;
						It->SetActorLocation(Target->GetActorLocation() + FVector(Side, 0.0, 250.0), false, nullptr, ETeleportType::TeleportPhysics);
						It->FindComponentByClass<UShellMovementComponent>()->Velocity = FVector(0.0, 0.0, -1500.0);
						Next(EStep::Land, Now);
						break;
					}
				}
				break;

			case EStep::Land:
				if (!Shell.IsValid())
				{
					Test.AddError(TEXT("The shell left the map"));
					return true;
				}
				if (Shell->HasImpacted())
				{
					CheckDamage(Target);
					++ShotsLanded;
					Next(Target ? EStep::Shoot : EStep::WaitForRespawn, Now);
				}
				break;

			case EStep::WaitForRespawn:
				if (bActing && !bMine)
				{
					Test.TestNotNull(TEXT("The bot has a tank again on its turn"), Target);
					Test.TestTrue(TEXT("The new tank has full health"), Target && Target->GetHealth()->GetFraction() == 1.0f);
					Next(EStep::Fall, Now);
				}
				else
				{
					Test.TestNull(TEXT("The bot has no tank until its turn"), Target);
				}
				break;

			case EStep::Fall:
				if (bActing && bMine && Mine)
				{
					Mine->GetHealth()->ApplyDamage(30.0f);
					const FVector Below(Mine->GetActorLocation().X, Mine->GetActorLocation().Y, World->GetWorldSettings()->KillZ - 100.0);
					Mine->SetActorLocation(Below, false, nullptr, ETeleportType::TeleportPhysics);
					Next(EStep::Fallen, Now);
				}
				break;

			case EStep::Fallen:
				if (bActing && !bMine)
				{
					Test.TestNull(TEXT("The fall destroyed the player's tank"), Mine);
					Test.TestTrue(TEXT("The fall ended the turn at once"), Now - StepTime < 1.0);
					Next(EStep::Return, Now);
				}
				break;

			case EStep::Return:
				if (bActing && bMine)
				{
					Test.TestNotNull(TEXT("The player has a tank again"), Mine);
					Test.TestTrue(TEXT("The player controls it"), Mine && Controller->GetPawn() == Mine && Mine->GetWeapon()->GetState() == EWeaponState::Ready);
					Test.TestTrue(TEXT("It has full health"), Mine && Mine->GetHealth()->GetFraction() == 1.0f);
					return true;
				}
				break;
			}
			return false;
		}

	private:
		enum class EStep { Shoot, Land, WaitForRespawn, Fall, Fallen, Return };

		/** Outside the tank, but well inside the blast. */
		static constexpr double NearMiss = 130.0;

		void CheckDamage(const ATankPawn* Target)
		{
			const float HealthAfter = Target ? Target->GetHealth()->GetHealth() : 0.0f;
			const float Lost = HealthBefore - HealthAfter;
			const float Full = Shell->GetMaxDamage();
			Test.AddInfo(FString::Printf(TEXT("%s: %.1f health lost, %.1f left"), bDirect && !bOwnShell ? TEXT("Direct hit") : TEXT("Near miss"), Lost, HealthAfter));
			if (bDirect && !bOwnShell)
			{
				Test.TestTrue(TEXT("A direct hit does nearly full damage"), Lost <= Full && Lost >= FMath::Min(Full * 0.9f, HealthBefore));
			}
			else
			{
				Test.TestTrue(TEXT("A near miss hurts, the shooter too"), Lost > 0.0f);
				Test.TestTrue(TEXT("A near miss does less than a direct hit"), Lost < Full);
			}
			if (Target)
			{
				// The tank may have dropped a little into the crater since.
				const float Expected = Shell->GetDamageAt(Target->GetDistanceToPoint(Shell->GetActorLocation()));
				Test.TestEqual(TEXT("The distance to the explosion decides the damage"), Lost, Expected, 3.0f);
			}
			Test.TestEqual(TEXT("The tank is gone only without health"), Target == nullptr, HealthAfter <= 0.0f);
		}

		void Next(EStep NewStep, double Now)
		{
			Step = NewStep;
			StepTime = Now;
		}

		FAutomationTestBase& Test;
		EStep Step = EStep::Shoot;
		double StepTime = -1.0;
		TWeakObjectPtr<AProjectileBase> Shell;
		float HealthBefore = 0.0f;
		int32 ShotsLanded = 0;
		bool bDirect = false;
		bool bOwnShell = false;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDamageFalloffTest, "Artillery.Damage.Falloff",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDamageFalloffTest::RunTest(const FString& Parameters)
{
	const AProjectileBase* Shell = GetDefault<AProjectileBase>();
	TestEqual(TEXT("Full damage at the center"), Shell->GetDamageAt(0.0f), Shell->GetMaxDamage());
	TestTrue(TEXT("Less further away"), Shell->GetDamageAt(100.0f) < Shell->GetDamageAt(50.0f));
	TestEqual(TEXT("Nothing far away"), Shell->GetDamageAt(100000.0f), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDamageFlowTest, "Artillery.Damage.Flow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FDamageFlowTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_PlayerVsBot"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FDamageTanks(*this));
	return true;
}

#endif
