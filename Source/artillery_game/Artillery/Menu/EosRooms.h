#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Online/CoreOnline.h"
#include "Online/OnlineAsyncOpHandle.h"

class UWorld;

namespace UE::Online
{
	class IOnlineServices;
}

enum class EEosJoinResult : uint8
{
	Joined,
	NotFound,
	Failed
};

/**
 * Rooms over the internet, as lobbies of Epic Online Services (EOS).
 * Players need no Epic account: EOS gives each computer an anonymous ID.
 */
class FEosRooms : public TSharedFromThis<FEosRooms>
{
public:
	virtual ~FEosRooms();

	/** Credentials are private to each developer, so a downloaded project has none. See Docs/EOS_SETUP.md. */
	static bool HasCredentials();

	/** Does nothing if already logged in. Gives up after a while, so that players without internet do not wait forever. */
	void Login(const UWorld& World, TFunction<void(bool bSuccess)> OnDone);

	/** Lets others find this game by the code. Needs a login. */
	void Create(const FString& Code, int32 MaxPlayers, TFunction<void(bool bSuccess)> OnDone);

	/** Gives the address to travel to if the room was joined. Needs a login. */
	void Join(const FString& Code, TFunction<void(EEosJoinResult Result, const FString& Address)> OnDone);

	/** Nobody else can find the room from now on. Host only. */
	void Lock();

	/** Leaves the current room, or the one that is still being created or joined. */
	void Leave();

private:
	bool StartServices(const UWorld& World);
	void ReplaceDeviceId();
	void CreateDeviceId();
	void LoginWithDeviceId();
	void FinishLogin(bool bSuccess);
	void JoinFound(const UE::Online::FLobbyId& FoundLobby, TFunction<void(EEosJoinResult, const FString&)> OnDone);
	void LeaveLobby(const UE::Online::FLobbyId& LobbyId);

	/** False if Leave was called since the request began. The lobby is then left again. */
	bool KeepLobby(int32 Request, const UE::Online::FLobbyId& NewLobby);

	TSharedPtr<UE::Online::IOnlineServices> Services;
	UE::Online::FAccountId Account;
	UE::Online::FLobbyId Lobby;
	UE::Online::FOnlineEventDelegateHandle ExpirationHandle;
	TFunction<void(bool)> OnLoginDone;
	FTSTicker::FDelegateHandle LoginTimeout;
	int32 LastRequest = 0;
};
