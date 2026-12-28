#include "RoomSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EosRooms.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "OnlineSubsystemUtils.h"
#include "RoomSettings.h"

#define LOCTEXT_NAMESPACE "Room"

DEFINE_LOG_CATEGORY_STATIC(LogRoom, Log, All);

namespace
{
	const FName CodeSetting(TEXT("ROOMCODE"));

	/** Without I, O, 0 and 1, which are easy to mix up when read aloud. */
	const FString CodeCharacters(TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789"));
}

void URoomSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	EosRooms = MakeShared<FEosRooms>();
	NetworkFailureHandle = GEngine->OnNetworkFailure().AddUObject(this, &URoomSubsystem::HandleNetworkFailure);
}

void URoomSubsystem::Deinitialize()
{
	GEngine->OnNetworkFailure().Remove(NetworkFailureHandle);
	CloseRoom();
	EosRooms.Reset();
	Super::Deinitialize();
}

IOnlineSessionPtr URoomSubsystem::GetSessions() const
{
	return Online::GetSessionInterface(GetWorld());
}

FString URoomSubsystem::MakeCode()
{
	FString Code;
	for (int32 Index = 0; Index < CodeLength; ++Index)
	{
		Code += CodeCharacters[FMath::RandHelper(CodeCharacters.Len())];
	}
	return Code;
}

FString URoomSubsystem::CleanCode(const FString& Code)
{
	return Code.Replace(TEXT(" "), TEXT("")).ToUpper();
}

void URoomSubsystem::HostRoom()
{
	if (bBusy)
	{
		return;
	}
	CloseRoom();
	bBusy = true;
	Message = LOCTEXT("Opening", "Opening the room...");
	Login([this](bool bSuccess)
	{
		bOnline = bSuccess;
		// The option makes the network driver listen on the local network instead of through EOS.
		const TCHAR* Options = bOnline ? TEXT("listen") : TEXT("listen?bIsLanMatch");
		UGameplayStatics::OpenLevelBySoftObjectPtr(this, GetDefault<URoomSettings>()->LobbyMap, true, Options);
	});
}

void URoomSubsystem::Login(TFunction<void(bool)> OnDone)
{
	bool bCanLogin = FEosRooms::HasCredentials();
#if !UE_BUILD_SHIPPING
	bCanLogin = bCanLogin && !FParse::Param(FCommandLine::Get(), TEXT("LocalRooms"));
#endif
	if (!bCanLogin)
	{
		OnDone(false);
		return;
	}
	EosRooms->Login(*GetWorld(), [WeakThis = TWeakObjectPtr<URoomSubsystem>(this), OnDone](bool bSuccess)
	{
		if (WeakThis.IsValid() && WeakThis->bBusy)
		{
			OnDone(bSuccess);
		}
	});
}

void URoomSubsystem::AdvertiseRoom(const FString& Code, int32 MaxPlayers)
{
	UE_LOG(LogRoom, Display, TEXT("Opening room %s %s"), *Code, bOnline ? TEXT("to the internet") : TEXT("to the local network"));
	if (!bOnline)
	{
		AdvertiseOnLocalNetwork(Code, MaxPlayers);
		return;
	}
	EosRooms->Create(Code, MaxPlayers, [WeakThis = TWeakObjectPtr<URoomSubsystem>(this)](bool bSuccess)
	{
		if (!bSuccess && WeakThis.IsValid())
		{
			WeakThis->Fail(LOCTEXT("CreateFailed", "The room could not be opened to other players."));
		}
	});
}

void URoomSubsystem::AdvertiseOnLocalNetwork(const FString& Code, int32 MaxPlayers)
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions)
	{
		Fail(LOCTEXT("NoOnline", "Online play is not available."));
		return;
	}

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = MaxPlayers;
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = false;
	Settings.bIsLANMatch = Online::GetSubsystem(GetWorld())->GetSubsystemName() == NULL_SUBSYSTEM;
	Settings.Set(CodeSetting, Code, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	CreateHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &URoomSubsystem::HandleRoomCreated));
	Sessions->CreateSession(0, NAME_GameSession, Settings);
}

void URoomSubsystem::HandleRoomCreated(FName SessionName, bool bSuccess)
{
	if (const IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateHandle);
	}
	if (!bSuccess)
	{
		Fail(LOCTEXT("CreateFailed", "The room could not be opened to other players."));
	}
}

void URoomSubsystem::JoinRoom(const FString& Code)
{
	if (bBusy)
	{
		return;
	}
	WantedCode = CleanCode(Code);
	if (WantedCode.Len() != CodeLength)
	{
		Message = FText::Format(LOCTEXT("BadCode", "A room code has {0} letters or numbers."), CodeLength);
		return;
	}
	CloseRoom();
	bBusy = true;
	Message = FText::Format(LOCTEXT("Searching", "Looking for room {0}..."), FText::FromString(WantedCode));
	Login([this](bool bSuccess)
	{
		if (!bSuccess)
		{
			FindOnLocalNetwork();
			return;
		}
		EosRooms->Join(WantedCode, [WeakThis = TWeakObjectPtr<URoomSubsystem>(this)](EEosJoinResult Result, const FString& Address)
		{
			if (!WeakThis.IsValid())
			{
				return;
			}
			switch (Result)
			{
			case EEosJoinResult::Joined:
				WeakThis->bOnline = true;
				WeakThis->TravelToRoom(Address);
				break;
			case EEosJoinResult::NotFound:
				WeakThis->FindOnLocalNetwork();
				break;
			case EEosJoinResult::Failed:
				WeakThis->Fail(LOCTEXT("JoinFailed", "Could not join the room."));
				break;
			}
		});
	});
}

void URoomSubsystem::FindOnLocalNetwork()
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions)
	{
		Fail(LOCTEXT("NoOnline", "Online play is not available."));
		return;
	}
	Search = MakeShared<FOnlineSessionSearch>();
	Search->MaxSearchResults = 100;
	Search->bIsLanQuery = Online::GetSubsystem(GetWorld())->GetSubsystemName() == NULL_SUBSYSTEM;
	Search->QuerySettings.Set(CodeSetting, WantedCode, EOnlineComparisonOp::Equals);
	FindHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &URoomSubsystem::HandleRoomsFound));
	Sessions->FindSessions(0, Search.ToSharedRef());
}

void URoomSubsystem::HandleRoomsFound(bool bSuccess)
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions)
	{
		return;
	}
	Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindHandle);

	// Local network searches return every room, so the code is checked here as well.
	const FOnlineSessionSearchResult* Room = Search->SearchResults.FindByPredicate([this](const FOnlineSessionSearchResult& Result)
	{
		FString Code;
		return Result.IsValid() && Result.Session.SessionSettings.Get(CodeSetting, Code) && Code == WantedCode;
	});
	if (!Room)
	{
		Fail(FText::Format(LOCTEXT("NotFound", "Room {0} was not found. It may be closed or already playing."), FText::FromString(WantedCode)));
		return;
	}
	JoinHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &URoomSubsystem::HandleRoomJoined));
	Sessions->JoinSession(0, NAME_GameSession, *Room);
}

void URoomSubsystem::HandleRoomJoined(FName SessionName, EOnJoinSessionCompleteResult::Type Result)
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions)
	{
		return;
	}
	Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinHandle);

	FString Address;
	if (Result != EOnJoinSessionCompleteResult::Success || !Sessions->GetResolvedConnectString(NAME_GameSession, Address))
	{
		Fail(LOCTEXT("JoinFailed", "Could not join the room."));
		return;
	}
	TravelToRoom(Address);
}

void URoomSubsystem::TravelToRoom(const FString& Address)
{
	APlayerController* Player = GetGameInstance()->GetFirstLocalPlayerController();
	if (!Player)
	{
		Fail(LOCTEXT("JoinFailed", "Could not join the room."));
		return;
	}
	UE_LOG(LogRoom, Display, TEXT("Joining room %s at %s"), *WantedCode, *Address);
	Message = LOCTEXT("Connecting", "Connecting...");
	Player->ClientTravel(Address, TRAVEL_Absolute);
}

void URoomSubsystem::LockRoom()
{
	EosRooms->Lock();
}

void URoomSubsystem::HandleRoomEntered()
{
	bBusy = false;
	Message = FText::GetEmpty();
}

void URoomSubsystem::LeaveRoom()
{
	Message = FText::GetEmpty();
	if (AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
	{
		GameMode->ReturnToMainMenuHost();
	}
	else
	{
		GetGameInstance()->ReturnToMainMenu();
	}
}

void URoomSubsystem::CloseRoom()
{
	bBusy = false;
	bOnline = false;
	EosRooms->Leave();
	const IOnlineSessionPtr Sessions = GetSessions();
	if (Sessions && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
}

void URoomSubsystem::Fail(const FText& Reason)
{
	UE_LOG(LogRoom, Warning, TEXT("%s"), *Reason.ToString());
	CloseRoom();
	Message = Reason;
}

void URoomSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Error)
{
	// A host is also told when one of its players drops, but its room goes on.
	if (!World || World->GetGameInstance() != GetGameInstance() || World->GetNetMode() == NM_ListenServer)
	{
		return;
	}
	UE_LOG(LogRoom, Warning, TEXT("Network failure %s: %s"), ENetworkFailure::ToString(Type), *Error);
	// These two are recognised by the engine's own words for them.
	if (Error.Contains(TEXT("Server full")))
	{
		Fail(LOCTEXT("Full", "The room is full."));
	}
	else if (Error.Contains(TEXT("Host closed the connection")))
	{
		Fail(LOCTEXT("HostLeft", "The host closed the room."));
	}
	else if (bBusy)
	{
		Fail(LOCTEXT("ConnectFailed", "Could not connect to the room."));
	}
	else if (Message.IsEmpty())
	{
		// Also reported after the reasons above, which say more.
		Fail(LOCTEXT("Lost", "The connection to the room was lost."));
	}
}

#undef LOCTEXT_NAMESPACE
