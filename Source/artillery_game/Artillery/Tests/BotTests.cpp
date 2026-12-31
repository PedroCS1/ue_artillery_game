#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArtilleryGameMode.h"
#include "ArtilleryPlayerState.h"
#include "BotController.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HealthComponent.h"
#include "ProjectileBase.h"
#include "RoomSettings.h"
#include "TankPawn.h"
#include "Tests/AutomationCommon.h"

namespace
{
	constexpr int32 ShotsToMeasure = 150;
	/** Bots shoot one at a time, and the idle player uses up a full turn in every round. */
	constexpr double MaxMatchTime = 5000.0;

	/** Fills the open map with bots and counts how many of their shells hit an enemy. */
	class FMeasureBotShots : public IAutomationLatentCommand
	{
	public:
		FMeasureBotShots(FAutomationTestBase& InTest, EBotDifficulty InDifficulty)
			: Test(InTest), Difficulty(InDifficulty)
		{
		}

		virtual bool Update() override
		{
			UWorld* World = AutomationCommon::GetAnyGameWorld();
			AArtilleryGameMode* GameMode = World ? World->GetAuthGameMode<AArtilleryGameMode>() : nullptr;
			if (!GameMode)
			{
				Test.AddError(TEXT("The test map is not running the artillery game mode"));
				return true;
			}
			if (!bFilled)
			{
				bFilled = true;
				StartTime = World->GetTimeSeconds();

				// Fast test runs start from a fixed seed, which would repeat the same match every time.
				const int32 Seed = static_cast<int32>(FPlatformTime::Cycles());
				Test.AddInfo(FString::Printf(TEXT("Random seed %d"), Seed));
				FMath::RandInit(Seed);
				FMath::SRandInit(Seed);
				// No last round, so the match goes on until enough shots were fired.
				GameMode->SetRules(EMatchMode::Score, 0);
				// Every vehicle takes part, because their barrels are at different heights.
				const int32 NumVehicles = GetDefault<URoomSettings>()->Vehicles.Num();
				for (int32 Bot = 0; GameMode->AddBotInVehicle(Difficulty, Bot % NumVehicles); ++Bot)
				{
				}
				// Measure aim without Dual's repeated hits or Spade's terrain changes.
				FBotSettings Settings = GameMode->GetBotSettings(Difficulty);
				Settings.ItemUseChance = 0.0f;
				for (TActorIterator<ABotController> It(World); It; ++It)
				{
					It->SetSettings(Settings);
				}
			}

			// The test needs to see what each shell hit, so no tank may be destroyed.
			for (TActorIterator<ATankPawn> It(World); It; ++It)
			{
				It->GetHealth()->Restore();
			}

			for (TActorIterator<AProjectileBase> It(World); It; ++It)
			{
				// A bot that cannot reach anyone fires as near as it can. That says nothing about its aim.
				const ABotController* Bot = Cast<ABotController>(It->GetInstigatorController());
				if (Bot && !Seen.Contains(*It))
				{
					Seen.Add(*It);
					if (Bot->HadShotAtTarget())
					{
						Flying.Add(*It);
					}
				}
			}
			for (auto It = Flying.CreateIterator(); It; ++It)
			{
				const AProjectileBase* Shell = It->Get();
				if (!Shell)
				{
					// Left the map. A shell that landed stays long enough to be counted below.
					++Shots;
					It.RemoveCurrent();
				}
				else if (Shell->HasImpacted())
				{
					++Shots;
					Hits += HitEnemy(*Shell) ? 1 : 0;
					It.RemoveCurrent();
				}
			}

			if (Shots < ShotsToMeasure && World->GetTimeSeconds() - StartTime < MaxMatchTime)
			{
				return false;
			}
			Report(GameMode->GetBotSettings(Difficulty).MissChance);
			return true;
		}

	private:
		static bool HitEnemy(const AProjectileBase& Shell)
		{
			const ATankPawn* Target = Cast<ATankPawn>(Shell.GetHitActor());
			const AArtilleryPlayerState* TargetState = Target ? Target->GetPlayerState<AArtilleryPlayerState>() : nullptr;
			const AArtilleryPlayerState* ShooterState = Shell.GetInstigator()->GetPlayerState<AArtilleryPlayerState>();
			return TargetState && ShooterState && TargetState->Team != ShooterState->Team;
		}

		void Report(float MissChance)
		{
			const double MissRate = Shots > 0 ? 1.0 - static_cast<double>(Hits) / Shots : 1.0;
			// Four standard deviations: random luck almost never goes past it.
			const double Tolerance = 4.0 * FMath::Sqrt(MissChance * (1.0 - MissChance) / FMath::Max(Shots, 1));
			Test.AddInfo(FString::Printf(TEXT("%d shots, %d hits, miss rate %.3f, expected %.3f +/- %.3f"), Shots, Hits, MissRate, MissChance, Tolerance));
			Test.TestTrue(TEXT("Enough shots were fired"), Shots >= ShotsToMeasure);
			Test.TestTrue(TEXT("Miss rate matches the setting"), FMath::Abs(MissRate - MissChance) <= Tolerance + UE_KINDA_SMALL_NUMBER);
		}

		FAutomationTestBase& Test;
		EBotDifficulty Difficulty;
		TSet<TWeakObjectPtr<AProjectileBase>> Flying;
		TSet<TWeakObjectPtr<AProjectileBase>> Seen;
		bool bFilled = false;
		double StartTime = 0.0;
		int32 Shots = 0;
		int32 Hits = 0;
	};
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FBotMissRateTest, "Artillery.Bots.MissRate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

void FBotMissRateTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
	for (const TCHAR* Level : { TEXT("Easy"), TEXT("Medium"), TEXT("Hard") })
	{
		OutBeautifiedNames.Add(Level);
		OutTestCommands.Add(Level);
	}
}

bool FBotMissRateTest::RunTest(const FString& Parameters)
{
	const EBotDifficulty Difficulty = static_cast<EBotDifficulty>(StaticEnum<EBotDifficulty>()->GetValueByNameString(Parameters));
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_Mesa"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FMeasureBotShots(*this, Difficulty));
	return true;
}

#endif
