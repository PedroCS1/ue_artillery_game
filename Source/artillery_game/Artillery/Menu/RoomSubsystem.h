#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RoomSubsystem.generated.h"

class FEosRooms;
class FOnlineSessionSearch;

/**
 * Creates, finds, joins and leaves rooms.
 * They are open to the internet if this copy of the game has EOS credentials and can log in, and to the local network if not.
 */
UCLASS()
class URoomSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 CodeLength = 5;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Opens the lobby as its host. */
	void HostRoom();

	/** Looks for the room with this code, on the internet and then on the local network, and connects to it. */
	void JoinRoom(const FString& Code);

	/** Goes back to the main menu. If this is the host, everyone else is sent back too. */
	void LeaveRoom();

	/** Host only: lets others find the room. Called by the lobby once it accepts connections. */
	void AdvertiseRoom(const FString& Code, int32 MaxPlayers);

	/** Host only: the match is starting, so nobody else can find the room. */
	void LockRoom();

	/** The local player has arrived in the lobby. */
	void HandleRoomEntered();

	/** Forgets the current room. Called by the main menu, however the player got there. */
	void CloseRoom();

	static FString MakeCode();

	/** Upper case and without spaces, as codes are stored. */
	static FString CleanCode(const FString& Code);

	/** What to tell the player about the last thing they tried. Can be empty. */
	const FText& GetMessage() const { return Message; }
	void SetMessage(const FText& NewMessage) { Message = NewMessage; }

	/** True while looking for or connecting to a room. */
	bool IsBusy() const { return bBusy; }

	/** True if the current room is open to the internet. */
	bool IsOnline() const { return bOnline; }

private:
	IOnlineSessionPtr GetSessions() const;
	void Fail(const FText& Reason);

	/** Logs in to EOS if this game can. Without it, rooms stay on the local network. */
	void Login(TFunction<void(bool bSuccess)> OnDone);
	void AdvertiseOnLocalNetwork(const FString& Code, int32 MaxPlayers);
	void FindOnLocalNetwork();
	void TravelToRoom(const FString& Address);

	void HandleRoomCreated(FName SessionName, bool bSuccess);
	void HandleRoomsFound(bool bSuccess);
	void HandleRoomJoined(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Error);

	TSharedPtr<FEosRooms> EosRooms;
	TSharedPtr<FOnlineSessionSearch> Search;
	FString WantedCode;
	FText Message;
	bool bBusy = false;
	bool bOnline = false;

	FDelegateHandle CreateHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle NetworkFailureHandle;
};
