#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RoomSubsystem.generated.h"

class FOnlineSessionSearch;

/**
 * Creates, finds, joins and leaves rooms through whichever online subsystem is active.
 * With the default one (NULL), rooms are only found on the local network.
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

	/** Looks for the room with this code and connects to it. */
	void JoinRoom(const FString& Code);

	/** Goes back to the main menu. If this is the host, everyone else is sent back too. */
	void LeaveRoom();

	/** Host only: lets others find the room. Called by the lobby once it accepts connections. */
	void AdvertiseRoom(const FString& Code, int32 MaxPlayers);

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

private:
	IOnlineSessionPtr GetSessions() const;
	void Fail(const FText& Reason);

	void HandleRoomCreated(FName SessionName, bool bSuccess);
	void HandleRoomsFound(bool bSuccess);
	void HandleRoomJoined(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void HandleNetworkFailure(UWorld* World, UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Error);

	TSharedPtr<FOnlineSessionSearch> Search;
	FString WantedCode;
	FText Message;
	bool bBusy = false;

	FDelegateHandle CreateHandle;
	FDelegateHandle FindHandle;
	FDelegateHandle JoinHandle;
	FDelegateHandle NetworkFailureHandle;
};
