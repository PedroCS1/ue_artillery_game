#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArtilleryGameState.h"
#include "ArtilleryPlayerState.h"
#include "BotTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/FileManager.h"
#include "LobbyGameMode.h"
#include "LobbyGameState.h"
#include "LobbyPlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "RoomSettings.h"
#include "RoomSubsystem.h"
#include "TankPawn.h"
#include "Tests/AutomationCommon.h"

namespace
{
	const TCHAR* MenuMap = TEXT("/Game/Artillery/Maps/Lvl_MainMenu");

	/** Longer than any step should take. */
	constexpr double StepLimit = 45.0;

	int32 CountTeam(const AGameStateBase& GameState, ETeam Team)
	{
		int32 Count = 0;
		for (const APlayerState* Player : GameState.PlayerArray)
		{
			const AArtilleryPlayerState* State = Cast<AArtilleryPlayerState>(Player);
			Count += State && State->Team == Team ? 1 : 0;
		}
		return Count;
	}

	/** Steps through a room. Update runs each frame until Step returns true. */
	class FRoomCommand : public IAutomationLatentCommand
	{
	public:
		explicit FRoomCommand(FAutomationTestBase& InTest) : Test(InTest) {}

		virtual bool Update() override
		{
			World = AutomationCommon::GetAnyGameWorld();
			Player = World ? World->GetFirstPlayerController() : nullptr;
			const double Now = FPlatformTime::Seconds();
			if (StepTime < 0.0)
			{
				StepTime = Now;
			}
			Elapsed = Now - StepTime;
			if (Elapsed > StepLimit)
			{
				Test.AddError(FString::Printf(TEXT("Step %d never finished"), StepIndex));
				return true;
			}
			if (!World || !Player || !World->GetGameState() || !Player->PlayerState)
			{
				return false;
			}
			Room = World->GetGameInstance()->GetSubsystem<URoomSubsystem>();
			Lobby = World->GetGameState<ALobbyGameState>();
			Match = World->GetGameState<AArtilleryGameState>();
			return Step();
		}

	protected:
		virtual bool Step() = 0;

		bool Next()
		{
			++StepIndex;
			StepTime = FPlatformTime::Seconds();
			return false;
		}

		/** The match has begun, with both teams complete and the player in the vehicle they chose. */
		void CheckMatch(ETeam ExpectedTeam, int32 Red, int32 Blue)
		{
			const AArtilleryPlayerState* Me = Player->GetPlayerState<AArtilleryPlayerState>();
			Test.TestEqual(TEXT("Players in the match"), Match->PlayerArray.Num(), Red + Blue);
			Test.TestEqual(TEXT("Red team"), CountTeam(*Match, ETeam::Red), Red);
			Test.TestEqual(TEXT("Blue team"), CountTeam(*Match, ETeam::Blue), Blue);
			Test.TestTrue(TEXT("The team was kept"), Me->Team == ExpectedTeam);
			Test.TestEqual(TEXT("The vehicle was kept"), Me->VehicleIndex, 0);
			Test.TestTrue(TEXT("The player has the chosen vehicle"), Player->GetPawn() && Player->GetPawn()->GetClass() == GetDefault<URoomSettings>()->Vehicles[0].Vehicle.LoadSynchronous());
			for (const APlayerState* Other : Match->PlayerArray)
			{
				Test.TestTrue(Other->GetPlayerName() + TEXT(" has a tank"), Cast<ATankPawn>(Other->GetPawn()) != nullptr);
			}
		}

		FAutomationTestBase& Test;
		UWorld* World = nullptr;
		APlayerController* Player = nullptr;
		URoomSubsystem* Room = nullptr;
		ALobbyGameState* Lobby = nullptr;
		AArtilleryGameState* Match = nullptr;
		int32 StepIndex = 0;
		double Elapsed = 0.0;

	private:
		double StepTime = -1.0;
	};

	/** One host alone: team limits, bots, being ready, and starting. */
	class FHostAlone : public FRoomCommand
	{
	public:
		using FRoomCommand::FRoomCommand;

		virtual bool Step() override
		{
			switch (StepIndex)
			{
			case 0:
				Room->HostRoom();
				return Next();

			case 1:
				if (Lobby && !Lobby->RoomCode.IsEmpty())
				{
					CheckRules();
					return Next();
				}
				return false;

			case 2:
				if (Match && Match->GetTurn().Phase == ETurnPhase::Acting)
				{
					CheckMatch(ETeam::Blue, 2, 1);
					Test.TestTrue(TEXT("The match has the chosen mode"), Match->GetMatch().Mode == EMatchMode::Deathmatch);
					Test.TestEqual(TEXT("The match has the chosen rounds"), Match->GetMatch().Rounds, 15);
					TArray<FString> Bots;
					for (const APlayerState* Other : Match->PlayerArray)
					{
						if (Other->IsABot())
						{
							Bots.Add(Other->GetPlayerName());
							const int32 VehicleIndex = Other->GetPlayerName() == TEXT("Hard Bot") ? 1 : 2;
							Test.TestTrue(Other->GetPlayerName() + TEXT(" has the chosen vehicle"),
								Other->GetPawn() && Other->GetPawn()->GetClass() == GetDefault<URoomSettings>()->Vehicles[VehicleIndex].Vehicle.LoadSynchronous());
						}
					}
					Bots.Sort();
					Test.TestEqual(TEXT("Bot levels"), FString::Join(Bots, TEXT(",")), FString(TEXT("Easy Bot,Hard Bot")));
					return true;
				}
				return false;
			}
			return true;
		}

	private:
		void CheckRules()
		{
			ALobbyGameMode& GameMode = *World->GetAuthGameMode<ALobbyGameMode>();
			ALobbyPlayerController& Controller = *CastChecked<ALobbyPlayerController>(Player);
			AArtilleryPlayerState& Me = *Player->GetPlayerState<AArtilleryPlayerState>();
			const auto CannotStart = [this, &GameMode](const TCHAR* Why)
			{
				GameMode.StartMatch();
				Test.TestFalse(FString::Printf(TEXT("Cannot start: %s"), Why), Lobby->GetStartProblem().IsEmpty() || World->IsInSeamlessTravel());
			};

			Test.TestEqual(TEXT("Code length"), Lobby->RoomCode.Len(), URoomSubsystem::CodeLength);
			Test.TestEqual(TEXT("Typed codes are cleaned"), URoomSubsystem::CleanCode(TEXT(" ab c2d ")), FString(TEXT("ABC2D")));
			Test.TestTrue(TEXT("The first player is red"), Me.Team == ETeam::Red);

			Controller.ServerSetReady(true);
			CannotStart(TEXT("blue is empty"));
			for (int32 Count = 0; Count < 6; ++Count)
			{
				GameMode.AddBot(ETeam::Red, EBotDifficulty::Medium);
				GameMode.AddBot(ETeam::Blue, EBotDifficulty::Medium);
			}
			Test.TestEqual(TEXT("Red is limited to 4"), Lobby->GetTeamCount(ETeam::Red), 4);
			Test.TestEqual(TEXT("Blue is limited to 4"), Lobby->GetTeamCount(ETeam::Blue), 4);
			Controller.ServerJoinTeam(ETeam::Blue);
			Test.TestTrue(TEXT("Cannot join a full team"), Me.Team == ETeam::Red);

			while (!Lobby->Bots.IsEmpty())
			{
				GameMode.RemoveBot(0);
			}
			Controller.ServerJoinTeam(ETeam::Blue);
			Test.TestTrue(TEXT("Can join a team with room"), Me.Team == ETeam::Blue);

			GameMode.AddBot(ETeam::Red, EBotDifficulty::Medium);
			GameMode.AddBot(ETeam::Red, EBotDifficulty::Medium);
			GameMode.CycleBotDifficulty(0);
			GameMode.CycleBotDifficulty(1);
			GameMode.CycleBotDifficulty(1);
			GameMode.CycleBotVehicle(0);
			GameMode.CycleBotVehicle(1);
			GameMode.CycleBotVehicle(1);
			GameMode.SelectMap(99);
			Test.TestEqual(TEXT("An unknown map is ignored"), Lobby->MapIndex, 0);
			GameMode.SelectMap(1);
			Test.TestTrue(TEXT("The address has the map and bots"), GameMode.GetMatchURL().EndsWith(TEXT("Lvl_ArtilleryTest?Mode=Score?Rounds=10?RedBots=Hard-1,Easy-2?BlueBots=")));
			GameMode.SelectMode(EMatchMode::Deathmatch);
			GameMode.CycleRounds();
			Test.TestTrue(TEXT("The address has the chosen mode"), GameMode.GetMatchURL().Contains(TEXT("?Mode=Deathmatch?Rounds=15?")));

			Controller.ServerSetReady(false);
			CannotStart(TEXT("the host is not ready"));
			Controller.ServerSetReady(true);
			GameMode.StartMatch();
		}
	};

	/** Opens a room, leaves it and opens another one. */
	class FHostTwice : public FRoomCommand
	{
	public:
		using FRoomCommand::FRoomCommand;

		virtual bool Step() override
		{
			switch (StepIndex)
			{
			case 0:
				Room->HostRoom();
				return Next();

			case 1:
				// A failure to open the room to others is reported a moment later.
				if (Lobby && !Lobby->RoomCode.IsEmpty() && Elapsed > 3.0)
				{
					Test.TestTrue(TEXT("The first room is open"), Room->GetMessage().IsEmpty());
					FirstCode = Lobby->RoomCode;
					bFirstOnline = Room->IsOnline();
					Room->LeaveRoom();
					return Next();
				}
				return false;

			case 2:
				if (!Lobby)
				{
					Room->HostRoom();
					return Next();
				}
				return false;

			default:
				if (Lobby && !Lobby->RoomCode.IsEmpty() && Elapsed > 3.0)
				{
					Test.TestTrue(TEXT("The second room is open"), Room->GetMessage().IsEmpty());
					Test.TestNotEqual(TEXT("It has a new code"), Lobby->RoomCode, FirstCode);
					Test.TestEqual(TEXT("On the internet again, or on the local network again"), Room->IsOnline(), bFirstOnline);
					return true;
				}
				return false;
			}
		}

	private:
		FString FirstCode;
		bool bFirstOnline = false;
	};

	FString GetCodeFile()
	{
		return FPaths::ProjectSavedDir() / TEXT("RoomTestCode.txt");
	}

	/** The first of two games: opens a room, fills it with bots, plays with the other game and then closes it. */
	class FHostForGuest : public FRoomCommand
	{
	public:
		using FRoomCommand::FRoomCommand;

		virtual bool Step() override
		{
			ALobbyGameMode* GameMode = World->GetAuthGameMode<ALobbyGameMode>();
			switch (StepIndex)
			{
			case 0:
				Room->HostRoom();
				return Next();

			case 1:
				if (Lobby && !Lobby->RoomCode.IsEmpty())
				{
					// Full before the guest arrives, so a bot has to make way.
					for (int32 Count = 0; Count < 4; ++Count)
					{
						GameMode->AddBot(ETeam::Red, EBotDifficulty::Medium);
						GameMode->AddBot(ETeam::Blue, EBotDifficulty::Medium);
					}
					GameMode->SelectMap(1);
					CastChecked<ALobbyPlayerController>(Player)->ServerSetReady(true);
					FFileHelper::SaveStringToFile(Lobby->RoomCode, *GetCodeFile());
					return Next();
				}
				return false;

			case 2:
				if (Lobby && Lobby->PlayerArray.Num() == 2)
				{
					IFileManager::Get().Delete(*GetCodeFile());
					Test.TestEqual(TEXT("A bot made way"), Lobby->Bots.Num(), 6);
					Test.TestFalse(TEXT("Cannot start until the guest is ready"), Lobby->GetStartProblem().IsEmpty());
					return Next();
				}
				return false;

			case 3:
				if (Lobby->GetStartProblem().IsEmpty())
				{
					GameMode->StartMatch();
					return Next();
				}
				return false;

			case 4:
				if (Match && Match->GetTurn().Phase == ETurnPhase::Acting)
				{
					CheckMatch(ETeam::Red, 4, 4);
					return Next();
				}
				return false;

			case 5:
				// Gives the guest time to look at the match.
				if (Elapsed > 5.0)
				{
					Room->LeaveRoom();
					return Next();
				}
				return false;

			default:
				return !Match && !Lobby;
			}
		}
	};

	/** The second game: tries a wrong code, joins with the right one and stays until the host leaves. */
	class FJoinHost : public FRoomCommand
	{
	public:
		using FRoomCommand::FRoomCommand;

		virtual bool Step() override
		{
			ALobbyPlayerController* Controller = Cast<ALobbyPlayerController>(Player);
			const AArtilleryPlayerState* Me = Player->GetPlayerState<AArtilleryPlayerState>();
			switch (StepIndex)
			{
			case 0:
				Room->JoinRoom(TEXT("AB"));
				Test.TestFalse(TEXT("A short code is refused at once"), Room->IsBusy() || Room->GetMessage().IsEmpty());
				return Next();

			case 1:
			{
				// Waits for the host first, so that over the internet it has logged in before this game changes the computer's ID.
				// An older file was left by a run that was stopped. Either game may start first.
				const double Age = IFileManager::Get().GetFileAgeSeconds(*GetCodeFile());
				if (Age >= 0.0 && Age < StepLimit && FFileHelper::LoadFileToString(Code, *GetCodeFile()))
				{
					Room->JoinRoom(TEXT("WRNGX"));
					return Next();
				}
				return false;
			}

			case 2:
				if (!Room->IsBusy())
				{
					Test.TestTrue(TEXT("The unknown room is reported"), Room->GetMessage().ToString().Contains(TEXT("not found")));
					Room->JoinRoom(Code.ToLower());
					return Next();
				}
				return false;

			case 3:
				if (Lobby && Controller && Me && Me->Team != ETeam::None && Lobby->PlayerArray.Num() == 2 && Lobby->Bots.Num() == 6)
				{
					Test.TestTrue(TEXT("Internet or local network, as asked"), Room->IsOnline() != FParse::Param(FCommandLine::Get(), TEXT("LocalRooms")));
					Test.TestTrue(TEXT("The guest took a blue bot's place"), Me->Team == ETeam::Blue);
					Test.TestEqual(TEXT("The guest's name"), Me->GetPlayerName(), FString(TEXT("Player 2")));
					Test.TestEqual(TEXT("The host's map is shown"), Lobby->MapIndex, 1);
					Test.TestTrue(TEXT("The menu message is gone"), Room->GetMessage().IsEmpty());
					Controller->ServerSetReady(true);
					return Next();
				}
				Test.TestTrue(TEXT("Joining did not fail"), Room->IsBusy() || Lobby);
				return false;

			case 4:
				if (Match && Match->GetTurn().Phase == ETurnPhase::Acting && Player->GetPawn() && Match->PlayerArray.Num() == 8 && Elapsed > 3.0)
				{
					CheckMatch(ETeam::Blue, 4, 4);
					return Next();
				}
				return false;

			default:
				if (!Match && !Lobby)
				{
					Test.AddInfo(TEXT("Back in the menu: ") + Room->GetMessage().ToString());
					Test.TestFalse(TEXT("The player is told why"), Room->GetMessage().IsEmpty());
					return true;
				}
				return false;
			}
		}

	private:
		FString Code;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoomRulesTest, "Artillery.Room.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FRoomRulesTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(MenuMap, true);
	ADD_LATENT_AUTOMATION_COMMAND(FHostAlone(*this));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoomTwiceTest, "Artillery.Room.Twice",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FRoomTwiceTest::RunTest(const FString& Parameters)
{
	AutomationOpenMap(MenuMap, true);
	ADD_LATENT_AUTOMATION_COMMAND(FHostTwice(*this));
	return true;
}

/** Needs two copies of the game on one computer, one started with -RoomRole=Host and the other with -RoomRole=Join.
 * With -LocalRooms on both, they meet on the local network. Without it, over the internet, and the second needs -NewPlayerId. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRoomTwoGamesTest, "Artillery.Room.TwoGames",
	EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FRoomTwoGamesTest::RunTest(const FString& Parameters)
{
	FString Role;
	FParse::Value(FCommandLine::Get(), TEXT("RoomRole="), Role);
	if (Role == TEXT("Host"))
	{
		AutomationOpenMap(MenuMap, true);
		ADD_LATENT_AUTOMATION_COMMAND(FHostForGuest(*this));
	}
	else if (Role == TEXT("Join"))
	{
		// The engine reports the host leaving as an error.
		AddExpectedError(TEXT("BroadcastNetworkFailure"), EAutomationExpectedErrorFlags::Contains, 0);
		AutomationOpenMap(MenuMap, true);
		ADD_LATENT_AUTOMATION_COMMAND(FJoinHost(*this));
	}
	else
	{
		AddInfo(TEXT("Skipped: start two games with -RoomRole=Host and -RoomRole=Join"));
	}
	return true;
}

#endif
