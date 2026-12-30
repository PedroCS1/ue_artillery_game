#include "EosRooms.h"

#include "Engine/World.h"
#include "IEOSSDKManager.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Modules/ModuleManager.h"
#include "Online/Auth.h"
#include "Online/Lobbies.h"
#include "Online/OnlineAsyncOpHandle.h"
#include "Online/OnlineResult.h"
#include "Online/OnlineServices.h"
#include "Online/OnlineServicesEngineUtils.h"
#include "Online/OnlineServicesEpicCommon.h"
#include "eos_connect.h"
#include "eos_sdk.h"

DEFINE_LOG_CATEGORY_STATIC(LogEosRooms, Log, All);

using namespace UE::Online;

namespace
{
	/** The section and format of Unreal's own EOS settings page. */
	const TCHAR* CredentialsSection = TEXT("/Script/OnlineSubsystemEOS.EOSSettings");
	const TCHAR* PlatformName = TEXT("ArtilleryGame");

	/** Both are declared in DefaultEngine.ini, under OnlineServices.Lobbies. */
	const FSchemaId RoomSchema(TEXT("Room"));
	const FSchemaAttributeId CodeAttribute(TEXT("RoomCode"));

	const FName LocalLobbyName(TEXT("Room"));
	constexpr float LoginSeconds = 15.0f;

	bool ReadCredentials(FEOSSDKPlatformConfig& Config)
	{
		TArray<FString> Artifacts;
		GConfig->GetArray(CredentialsSection, TEXT("Artifacts"), Artifacts, GEngineIni);
		if (Artifacts.IsEmpty())
		{
			return false;
		}
		const TCHAR* Line = *Artifacts[0];
		FParse::Value(Line, TEXT("ClientEncryptionKey="), Config.EncryptionKey);
		return FParse::Value(Line, TEXT("ProductId="), Config.ProductId)
			&& FParse::Value(Line, TEXT("SandboxId="), Config.SandboxId)
			&& FParse::Value(Line, TEXT("DeploymentId="), Config.DeploymentId)
			&& FParse::Value(Line, TEXT("ClientId="), Config.ClientId)
			&& FParse::Value(Line, TEXT("ClientSecret="), Config.ClientSecret);
	}

	FPlatformUserId GetUser()
	{
		return FPlatformMisc::GetPlatformUserForUserIndex(0);
	}

	/** What EOS keeps for us until it calls back. */
	struct FDeviceIdRequest
	{
		TWeakPtr<FEosRooms> Rooms;
		TFunction<void(FEosRooms&, EOS_EResult)> OnDone;
	};

	template <typename InfoType>
	void EOS_CALL HandleDeviceId(const InfoType* Info)
	{
		const TUniquePtr<FDeviceIdRequest> Request(static_cast<FDeviceIdRequest*>(Info->ClientData));
		if (const TSharedPtr<FEosRooms> Rooms = Request->Rooms.Pin())
		{
			Request->OnDone(*Rooms, Info->ResultCode);
		}
	}

	EOS_HConnect GetConnect(const TSharedPtr<IOnlineServices>& Services)
	{
		return EOS_Platform_GetConnectInterface(*StaticCastSharedPtr<FOnlineServicesEpicCommon>(Services)->GetEOSPlatformHandle());
	}
}

FEosRooms::~FEosRooms()
{
	FTSTicker::RemoveTicker(LoginTimeout);
}

bool FEosRooms::HasCredentials()
{
	FEOSSDKPlatformConfig Config;
	return ReadCredentials(Config);
}

bool FEosRooms::StartServices(const UWorld& World)
{
	if (Services)
	{
		return true;
	}
	FModuleManager::Get().LoadModule(TEXT("EOSShared"));
	IEOSSDKManager* Manager = IEOSSDKManager::Get();
	if (!Manager || !Manager->IsInitialized())
	{
		return false;
	}
	if (!Manager->GetPlatformConfig(PlatformName))
	{
		FEOSSDKPlatformConfig Config;
		if (!ReadCredentials(Config))
		{
			return false;
		}
		Config.Name = PlatformName;
		Config.CacheDirectory = Manager->GetCacheDirBase() / PlatformName;
		Config.bLoadingInEditor = GIsEditor;
		// The overlay and voice chat are not used.
		Config.bDisableOverlay = true;
		Config.bDisableSocialOverlay = true;
		Config.bEnableRTC = false;
		Manager->AddPlatformConfig(Config);
	}
	Services = GetServices(EOnlineServices::Epic, GetServicesInstanceName(&World), PlatformName);
	if (!Services)
	{
		return false;
	}
	// A login lasts about an hour, and is renewed the same way it was made.
	ExpirationHandle = Services->GetAuthInterface()->OnPendingAuthExpiration().Add([WeakThis = AsWeak()](const FAuthPendingAuthExpiration&)
	{
		if (const TSharedPtr<FEosRooms> This = WeakThis.Pin())
		{
			This->LoginWithDeviceId();
		}
	});
	return true;
}

void FEosRooms::Login(const UWorld& World, TFunction<void(bool)> OnDone)
{
	if (!StartServices(World))
	{
		OnDone(false);
		return;
	}
	if (Account.IsValid() && Services->GetAuthInterface()->IsLoggedIn(Account))
	{
		OnDone(true);
		return;
	}
	OnLoginDone = MoveTemp(OnDone);
	LoginTimeout = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSPLambda(this, [this](float)
	{
		UE_LOG(LogEosRooms, Warning, TEXT("The login took too long"));
		FinishLogin(false);
		return false;
	}), LoginSeconds);

#if !UE_BUILD_SHIPPING
	// Two games on one computer would be the same player. This lets one of them be somebody new.
	static bool bReplaced = false;
	if (!bReplaced && FParse::Param(FCommandLine::Get(), TEXT("NewPlayerId")))
	{
		bReplaced = true;
		ReplaceDeviceId();
		return;
	}
#endif
	CreateDeviceId();
}

void FEosRooms::ReplaceDeviceId()
{
	EOS_Connect_DeleteDeviceIdOptions Options = {};
	Options.ApiVersion = EOS_CONNECT_DELETEDEVICEID_API_LATEST;
	EOS_Connect_DeleteDeviceId(GetConnect(Services), &Options, new FDeviceIdRequest{ AsWeak(), [](FEosRooms& Rooms, EOS_EResult)
	{
		Rooms.CreateDeviceId();
	} }, &HandleDeviceId<EOS_Connect_DeleteDeviceIdCallbackInfo>);
}

void FEosRooms::CreateDeviceId()
{
	EOS_Connect_CreateDeviceIdOptions Options = {};
	Options.ApiVersion = EOS_CONNECT_CREATEDEVICEID_API_LATEST;
	Options.DeviceModel = "PC";
	EOS_Connect_CreateDeviceId(GetConnect(Services), &Options, new FDeviceIdRequest{ AsWeak(), [](FEosRooms& Rooms, EOS_EResult Result)
	{
		// A computer that has played before already has one.
		if (Result == EOS_EResult::EOS_Success || Result == EOS_EResult::EOS_DuplicateNotAllowed)
		{
			Rooms.LoginWithDeviceId();
			return;
		}
		UE_LOG(LogEosRooms, Warning, TEXT("Could not get a device ID: %s"), UTF8_TO_TCHAR(EOS_EResult_ToString(Result)));
		Rooms.FinishLogin(false);
	} }, &HandleDeviceId<EOS_Connect_CreateDeviceIdCallbackInfo>);
}

void FEosRooms::LoginWithDeviceId()
{
	FAuthLogin::Params Params;
	Params.PlatformUserId = GetUser();
	Params.CredentialsType = LoginCredentialsType::ExternalAuth;
	Params.CredentialsToken.Emplace<FExternalAuthToken>(FExternalAuthToken{ ExternalLoginType::DeviceIdAccessToken, FString() });
	Services->GetAuthInterface()->Login(MoveTemp(Params)).OnComplete(AsShared(), [this](const TOnlineResult<FAuthLogin>& Result)
	{
		if (Result.IsOk())
		{
			Account = Result.GetOkValue().AccountInfo->AccountId;
			UE_LOG(LogEosRooms, Display, TEXT("Logged in to Epic Online Services"));
		}
		else
		{
			UE_LOG(LogEosRooms, Warning, TEXT("Could not log in: %s"), *Result.GetErrorValue().GetLogString());
		}
		FinishLogin(Result.IsOk());
	});
}

void FEosRooms::FinishLogin(bool bSuccess)
{
	FTSTicker::RemoveTicker(LoginTimeout);
	LoginTimeout.Reset();
	// Empty if the login came after the time limit, or renewed an older one.
	if (const TFunction<void(bool)> OnDone = MoveTemp(OnLoginDone))
	{
		OnLoginDone = nullptr;
		OnDone(bSuccess);
	}
}

void FEosRooms::Create(const FString& Code, int32 MaxPlayers, TFunction<void(bool)> OnDone)
{
	const int32 Request = ++LastRequest;
	FCreateLobby::Params Params;
	Params.LocalAccountId = Account;
	Params.LocalName = LocalLobbyName;
	Params.SchemaId = RoomSchema;
	Params.MaxMembers = MaxPlayers;
	Params.JoinPolicy = ELobbyJoinPolicy::PublicAdvertised;
	Params.Attributes.Add(CodeAttribute, Code);
	Services->GetLobbiesInterface()->CreateLobby(MoveTemp(Params)).OnComplete(AsShared(), [this, Request, OnDone](const TOnlineResult<FCreateLobby>& Result)
	{
		if (Result.IsError())
		{
			UE_LOG(LogEosRooms, Warning, TEXT("Could not create the lobby: %s"), *Result.GetErrorValue().GetLogString());
			if (Request == LastRequest)
			{
				OnDone(false);
			}
		}
		else if (KeepLobby(Request, Result.GetOkValue().Lobby->LobbyId))
		{
			UE_LOG(LogEosRooms, Display, TEXT("The room is open to the internet"));
			OnDone(true);
		}
	});
}

void FEosRooms::Join(const FString& Code, TFunction<void(EEosJoinResult, const FString&)> OnDone)
{
	const int32 Request = ++LastRequest;
	FFindLobbies::Params Params;
	Params.LocalAccountId = Account;
	Params.Filters.Add({ CodeAttribute, ESchemaAttributeComparisonOp::Equals, Code });
	Services->GetLobbiesInterface()->FindLobbies(MoveTemp(Params)).OnComplete(AsShared(), [this, Request, OnDone](const TOnlineResult<FFindLobbies>& Result)
	{
		if (Request != LastRequest)
		{
			return;
		}
		if (Result.IsError())
		{
			UE_LOG(LogEosRooms, Warning, TEXT("Could not search for the lobby: %s"), *Result.GetErrorValue().GetLogString());
			OnDone(EEosJoinResult::Failed, FString());
		}
		else if (Result.GetOkValue().Lobbies.IsEmpty())
		{
			OnDone(EEosJoinResult::NotFound, FString());
		}
		else
		{
			JoinFound(Result.GetOkValue().Lobbies[0]->LobbyId, OnDone);
		}
	});
}

void FEosRooms::JoinFound(const FLobbyId& FoundLobby, TFunction<void(EEosJoinResult, const FString&)> OnDone)
{
	const int32 Request = LastRequest;
	FJoinLobby::Params Params;
	Params.LocalAccountId = Account;
	Params.LocalName = LocalLobbyName;
	Params.LobbyId = FoundLobby;
	Services->GetLobbiesInterface()->JoinLobby(MoveTemp(Params)).OnComplete(AsShared(), [this, Request, OnDone](const TOnlineResult<FJoinLobby>& Result)
	{
		if (Result.IsError())
		{
			UE_LOG(LogEosRooms, Warning, TEXT("Could not join the lobby: %s"), *Result.GetErrorValue().GetLogString());
			if (Request == LastRequest)
			{
				OnDone(EEosJoinResult::Failed, FString());
			}
			return;
		}
		if (!KeepLobby(Request, Result.GetOkValue().Lobby->LobbyId))
		{
			return;
		}
		FGetResolvedConnectString::Params AddressParams;
		AddressParams.LocalAccountId = Account;
		AddressParams.LobbyId = Lobby;
		const TOnlineResult<FGetResolvedConnectString> Address = Services->GetResolvedConnectString(MoveTemp(AddressParams));
		if (Address.IsOk())
		{
			OnDone(EEosJoinResult::Joined, Address.GetOkValue().ResolvedConnectString);
		}
		else
		{
			OnDone(EEosJoinResult::Failed, FString());
		}
	});
}

bool FEosRooms::KeepLobby(int32 Request, const FLobbyId& NewLobby)
{
	if (Request != LastRequest)
	{
		LeaveLobby(NewLobby);
		return false;
	}
	Lobby = NewLobby;
	return true;
}

void FEosRooms::Lock()
{
	if (!Lobby.IsValid())
	{
		return;
	}
	FModifyLobbyJoinPolicy::Params Params;
	Params.LocalAccountId = Account;
	Params.LobbyId = Lobby;
	Params.JoinPolicy = ELobbyJoinPolicy::InvitationOnly;
	Services->GetLobbiesInterface()->ModifyLobbyJoinPolicy(MoveTemp(Params)).OnComplete(AsShared(), [](const TOnlineResult<FModifyLobbyJoinPolicy>& Result)
	{
		UE_CLOG(Result.IsError(), LogEosRooms, Warning, TEXT("Could not lock the lobby: %s"), *Result.GetErrorValue().GetLogString());
	});
}

void FEosRooms::Leave()
{
	++LastRequest;
	if (Lobby.IsValid())
	{
		LeaveLobby(Lobby);
		Lobby = FLobbyId();
	}
}

void FEosRooms::LeaveLobby(const FLobbyId& LobbyId)
{
	FLeaveLobby::Params Params;
	Params.LocalAccountId = Account;
	Params.LobbyId = LobbyId;
	Services->GetLobbiesInterface()->LeaveLobby(MoveTemp(Params));
}
