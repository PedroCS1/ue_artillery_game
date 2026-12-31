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
#include "Kismet/GameplayStatics.h"
#include "ProjectileBase.h"
#include "TankPawn.h"
#include "Tests/AutomationCommon.h"
#include "WeaponComponent.h"

namespace
{
	/** Longer than any step should take, a full turn included. */
	constexpr double MatchStepLimit = 60.0;

	/** Shared by the matches below. Turns are ended by firing a shell and dropping it out of the map. */
	class FMatchCommand : public IAutomationLatentCommand
	{
	public:
		explicit FMatchCommand(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			World = AutomationCommon::GetAnyGameWorld();
			Controller = World ? World->GetFirstPlayerController() : nullptr;
			State = World ? World->GetGameState<AArtilleryGameState>() : nullptr;
			GameMode = World ? World->GetAuthGameMode<AArtilleryGameMode>() : nullptr;
			const double Now = FPlatformTime::Seconds();
			LastProgress = LastProgress < 0.0 ? Now : LastProgress;
			if (Now - LastProgress > MatchStepLimit)
			{
				Test.AddError(TEXT("The match stopped"));
				return true;
			}
			if (!Controller || !State || !GameMode || !Controller->PlayerState)
			{
				return bEnded && !State;
			}
			if (State->GetMatch().bEnded)
			{
				if (!bEnded)
				{
					bEnded = true;
					LastProgress = Now;
					CheckResult(State->GetMatch());
				}
				// Goes on until the game is back in the menu.
				return false;
			}
			if (!bPrepared)
			{
				bPrepared = true;
				Prepare();
				// Scripted eliminations require the original rotation.
				for (APlayerState* Entry : State->PlayerArray)
				{
					if (auto* Bot = Cast<AArtilleryPlayerState>(Entry); Bot && Bot->IsABot())
					{
						Bot->Inventory.Reset();
					}
				}
				return false;
			}

			for (TActorIterator<AProjectileBase> It(World); It; ++It)
			{
				if (!It->HasImpacted())
				{
					Drop(**It);
				}
			}
			const FTurnInfo& Turn = State->GetTurn();
			AArtilleryPlayerState* Player = Cast<AArtilleryPlayerState>(Turn.Player);
			ATankPawn* Tank = Player ? Cast<ATankPawn>(Player->GetPawn()) : nullptr;
			if (Turn.Phase != ETurnPhase::Acting || !Tank)
			{
				bTurnSeen = false;
				return false;
			}
			if (!bTurnSeen)
			{
				bTurnSeen = true;
				LastProgress = Now;
				++Turns;
				PlayTurn(*Player, *Tank);
			}
			else if (Tank->GetWeapon()->GetState() == EWeaponState::Ready)
			{
				Tank->GetWeapon()->StartCharge(0.05f);
			}
			return false;
		}

	protected:
		virtual void Prepare() = 0;

		/** Called once at the start of each turn. The turn then ends by itself. */
		virtual void PlayTurn(AArtilleryPlayerState& Player, ATankPawn& Tank) = 0;
		virtual void CheckResult(const FMatchInfo& Match) = 0;

		ETeam GetMyTeam() const { return Controller->GetPlayerState<AArtilleryPlayerState>()->Team; }

		TArray<ATankPawn*> GetTanks(bool bMyTeam) const
		{
			TArray<ATankPawn*> Tanks;
			for (TActorIterator<ATankPawn> It(World); It; ++It)
			{
				const AArtilleryPlayerState* Owner = It->GetPlayerState<AArtilleryPlayerState>();
				if (Owner && (Owner->Team == GetMyTeam()) == bMyTeam)
				{
					Tanks.Add(*It);
				}
			}
			return Tanks;
		}

		void Hurt(ATankPawn& Tank, float Damage, const ATankPawn* Attacker) const
		{
			UGameplayStatics::ApplyDamage(&Tank, Damage, Attacker ? Attacker->GetController() : nullptr, nullptr, nullptr);
		}

		void Drop(AActor& Actor) const
		{
			FVector Below = Actor.GetActorLocation();
			Below.Z = World->GetWorldSettings()->KillZ - 100.0;
			Actor.SetActorLocation(Below, false, nullptr, ETeleportType::TeleportPhysics);
		}

		FAutomationTestBase& Test;
		UWorld* World = nullptr;
		APlayerController* Controller = nullptr;
		AArtilleryGameState* State = nullptr;
		AArtilleryGameMode* GameMode = nullptr;
		int32 Turns = 0;

	private:
		bool bPrepared = false;
		bool bTurnSeen = false;
		bool bEnded = false;
		double LastProgress = -1.0;
	};

	/** Three rounds with one player and one bot. The player destroys the bot, then knocks it off the map. Last, the bot falls by itself. */
	class FPlayScore : public FMatchCommand
	{
	public:
		using FMatchCommand::FMatchCommand;

		virtual void Prepare() override { GameMode->SetRules(EMatchMode::Score, 3); }

		virtual void PlayTurn(AArtilleryPlayerState& Player, ATankPawn& Tank) override
		{
			if (&Player != Controller->PlayerState)
			{
				Test.TestEqual(TEXT("The bot returned with full health"), Tank.GetHealth()->GetFraction(), 1.0f);
				if (++BotTurns == 3)
				{
					Drop(Tank);
				}
				return;
			}
			const TArray<ATankPawn*> Enemies = GetTanks(false);
			++MyTurns;
			if (MyTurns <= 2 && !Test.TestEqual(TEXT("There is a bot to shoot at"), Enemies.Num(), 1))
			{
				return;
			}
			if (MyTurns == 1)
			{
				Hurt(*Enemies[0], 1000.0f, &Tank);
			}
			else if (MyTurns == 2)
			{
				// A small hit, but the tank then falls off the map.
				Hurt(*Enemies[0], 1.0f, &Tank);
				Drop(*Enemies[0]);
			}
		}

		virtual void CheckResult(const FMatchInfo& Match) override
		{
			const bool bBlue = GetMyTeam() == ETeam::Blue;
			Test.AddInfo(FString::Printf(TEXT("Blue %d, red %d after %d turns"), Match.BlueScore, Match.RedScore, Turns));
			Test.TestEqual(TEXT("Three rounds of two turns"), Turns, 6);
			Test.TestEqual(TEXT("It ended in the last round"), Match.Round, 3);
			Test.TestEqual(TEXT("A point for each kill"), bBlue ? Match.BlueScore : Match.RedScore, 2);
			Test.TestEqual(TEXT("Falling alone costs a point"), bBlue ? Match.RedScore : Match.BlueScore, -1);
			Test.TestTrue(TEXT("The team with more points won"), Match.Winner == GetMyTeam());
		}

	private:
		int32 MyTurns = 0;
		int32 BotTurns = 0;
	};

	/** Two against two. The enemies are destroyed one at a time, or the last tanks of both teams together. */
	class FPlayDeathmatch : public FMatchCommand
	{
	public:
		FPlayDeathmatch(FAutomationTestBase& InTest, bool bInDraw) : FMatchCommand(InTest), bDraw(bInDraw) {}

		virtual void Prepare() override
		{
			GameMode->SetRules(EMatchMode::Deathmatch, 0);
			while (State->PlayerArray.Num() < 4 && GameMode->AddBot(EBotDifficulty::Easy))
			{
			}
			Test.TestEqual(TEXT("Two against two"), State->CountPlayersLeft(ETeam::Blue) * 10 + State->CountPlayersLeft(ETeam::Red), 22);
		}

		virtual void PlayTurn(AArtilleryPlayerState& Player, ATankPawn& Tank) override
		{
			TArray<ATankPawn*> Enemies = GetTanks(false);
			if (Turns == 1)
			{
				Enemies = Enemies.FilterByPredicate([&Tank](const ATankPawn* Enemy) { return Enemy != &Tank; });
				Dead = Enemies[0]->GetPlayerState();
				Hurt(*Enemies[0], 1000.0f, &Tank);
				return;
			}
			Test.TestTrue(TEXT("A destroyed player gets no more turns"), &Player != Dead);
			Test.TestEqual(TEXT("A destroyed tank does not return"), Enemies.Num(), 1);
			if (Turns == 6)
			{
				const TArray<ATankPawn*> Friends = GetTanks(true);
				for (ATankPawn* Friend : Friends)
				{
					if (bDraw)
					{
						Hurt(*Friend, 1000.0f, nullptr);
					}
				}
				Hurt(*Enemies[0], 1000.0f, nullptr);
			}
		}

		virtual void CheckResult(const FMatchInfo& Match) override
		{
			Test.TestEqual(TEXT("It went on until a whole team was out"), Turns, 6);
			Test.TestTrue(bDraw ? TEXT("Nobody won") : TEXT("The team with tanks left won"), Match.Winner == (bDraw ? ETeam::None : GetMyTeam()));
		}

	private:
		bool bDraw;
		const APlayerState* Dead = nullptr;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchScoreTest, "Artillery.Match.Score",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FMatchScoreTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_PlayerVsBot"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FPlayScore(*this));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchDeathmatchTest, "Artillery.Match.Deathmatch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FMatchDeathmatchTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_Mesa"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FPlayDeathmatch(*this, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMatchDrawTest, "Artillery.Match.Draw",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FMatchDrawTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(TEXT("/Game/Artillery/Maps/Lvl_Mesa"), true);
	ADD_LATENT_AUTOMATION_COMMAND(FPlayDeathmatch(*this, true));
	return true;
}

#endif
