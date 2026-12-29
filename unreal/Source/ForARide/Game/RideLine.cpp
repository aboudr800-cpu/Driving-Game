#include "Game/RideLine.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "IPAddress.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "SocketSubsystem.h"
#include "Sockets.h"

// ---- plain UDP
namespace
{
	class FUdpLine final : public FRideLine
	{
	public:
		FUdpLine() { const FGuid G = FGuid::NewGuid(); Mine = (uint64(G.A) << 32 | G.B) | 1; }
		virtual ~FUdpLine() override { Shut(); }
		virtual bool Open(const FString& Code, bool) override
		{
			Shut(); Net = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM); if (!Net) return false; Socket = Net->CreateSocket(NAME_DGram, TEXT("For a Ride"), FNetworkProtocolTypes::IPv4); if (!Socket) return false; Socket->SetNonBlocking(true); Socket->SetBroadcast(true); int32 Size = 0; Socket->SetReceiveBufferSize(1 << 20, Size); Socket->SetSendBufferSize(1 << 20, Size);
			const TSharedRef<FInternetAddr> At = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4); At->SetAnyAddress(); bool bGot = false; for (int32 K = 0; K < Ports && !bGot; K++) { At->SetPort(Ride::Mesh::Port + K); bGot = Socket->Bind(*At); } if (!bGot) { Shut(); return false; } // two windows on one PC take one port each
			Mesh = MakeUnique<Ride::Mesh>(Mine, TCHAR_TO_UTF8(*Code), [this](Ride::Address To, std::span<const uint8_t> B) { Throw(To, B); }); Mesh->Met = [this](Ride::PeerId P) { if (Met) Met(P); }; Mesh->Lost = [this](Ride::PeerId P) { if (Lost) Lost(P); }; Mesh->Heard = [this](Ride::PeerId P, std::span<const uint8_t> B) { if (Heard) Heard(P, B); };
			for (int32 K = 0; K < Ports; K++) { Mesh->Try(Pack(0x7F000001u, Ride::Mesh::Port + K)); Mesh->Try(Pack(0xFFFFFFFFu, Ride::Mesh::Port + K)); } // this PC, and everybody on this network
			FString Friends; if (FParse::Value(FCommandLine::Get(), TEXT("RideFriend="), Friends, false)) { TArray<FString> Each; Friends.ParseIntoArray(Each, TEXT(",")); for (const FString& F : Each) { FString Host = F, Door; int32 Nr = Ride::Mesh::Port; if (F.Split(TEXT(":"), &Host, &Door)) Nr = FCString::Atoi(*Door); const TSharedRef<FInternetAddr> A = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4); bool bGood = false; A->SetIp(*Host, bGood); uint32 Ip = 0; A->GetIp(Ip); if (bGood) Mesh->Try(Pack(Ip, Nr)); } } // -RideFriend=85.12.3.4 or a list of them, for friends whose address is known
			return true;
		}
		virtual void Leave() override { if (Mesh) Mesh->Goodbye(); Shut(); }
		virtual void Poll(double Now) override
		{
			if (!Socket || !Mesh) return; const TSharedRef<FInternetAddr> From = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4); uint8 B[2048]; int32 Got = 0; for (int32 K = 0; K < 2000 && Socket && Socket->RecvFrom(B, sizeof B, Got, *From); K++) { uint32 Ip = 0; From->GetIp(Ip); if (Got > 0) Mesh->Caught(Pack(Ip, From->GetPort()), {B, size_t(Got)}); if (!Mesh) return; } Mesh->Step(Now);
		}
		virtual Ride::Carrier& Out() override { return *Mesh; } virtual Ride::PeerId Me() const override { return Mine; } virtual FString Name() const override { return FPlatformProcess::UserName(false); } virtual FString Says() const override { return TEXT("Steam is not running, so only computers on this network can join."); }

	private:
		static constexpr int32 Ports = 4; static Ride::Address Pack(uint32 Ip, int32 Port) { return Ride::Address(Ip) << 16 | uint16(Port); }
		void Throw(Ride::Address To, std::span<const uint8_t> B) { if (!Socket) return; const TSharedRef<FInternetAddr> A = Net->CreateInternetAddr(FNetworkProtocolTypes::IPv4); A->SetIp(uint32(To >> 16)); A->SetPort(int32(To & 65535)); int32 Sent = 0; Socket->SendTo(B.data(), int32(B.size()), Sent, *A); }
		void Shut() { Mesh.Reset(); if (Socket) { Socket->Close(); Net->DestroySocket(Socket); Socket = nullptr; } }
		ISocketSubsystem* Net = nullptr; FSocket* Socket = nullptr; TUniquePtr<Ride::Mesh> Mesh; Ride::PeerId Mine;
	};
}

// ---- Steam. The game has no number of its own at Steam: 480 is the one Valve gives everybody to try things out with, and friends are shown as playing Spacewar.
#if RIDE_STEAM
#pragma push_macro("ARRAY_COUNT")
#undef ARRAY_COUNT
THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
#include "steam/isteamnetworkingmessages.h"
THIRD_PARTY_INCLUDES_END
#pragma pop_macro("ARRAY_COUNT")
#include "SteamSharedModule.h"

namespace
{
	class FSteamLine final : public FRideLine, public Ride::Carrier
	{
	public:
		static TUniquePtr<FRideLine> Try()
		{
			FPlatformMisc::SetEnvironmentVar(TEXT("SteamAppId"), TEXT("480")); FPlatformMisc::SetEnvironmentVar(TEXT("SteamGameId"), TEXT("480")); TSharedPtr<FSteamClientInstanceHandler> Client = FSteamSharedModule::Get().ObtainSteamClientInstanceHandle(); if (!Client || !Client->IsInitialized() || !SteamUser() || !SteamMatchmaking() || !SteamNetworkingMessages()) return nullptr;
			TUniquePtr<FSteamLine> L = MakeUnique<FSteamLine>(); L->Client = Client; if (SteamNetworkingUtils()) SteamNetworkingUtils()->InitRelayNetworkAccess(); return L;
		}
		virtual ~FSteamLine() override { Leave(); }
		virtual bool Open(const FString& Code_, bool bMine) override
		{
			Leave(); Code = Code_; bWaits = true; if (Lobby_.IsValid()) { const CSteamID To = Lobby_; Lobby_ = CSteamID(); Entered.Set(SteamMatchmaking()->JoinLobby(To), this, &FSteamLine::OnEntered); return true; } // straight in, by invitation
			if (bMine) { Created.Set(SteamMatchmaking()->CreateLobby(k_ELobbyTypePublic, Ride::Party::Most), this, &FSteamLine::OnCreated); return true; } Look(); return true;
		}
		virtual void Leave() override { Listen(false); Created.Cancel(); Entered.Cancel(); Found.Cancel(); if (Lobby.IsValid() && SteamMatchmaking()) { for (const uint64 P : Here) { SteamNetworkingIdentity I; I.SetSteamID64(P); SteamNetworkingMessages()->CloseSessionWithUser(I); } SteamMatchmaking()->LeaveLobby(Lobby); } Lobby = CSteamID(); Here.Reset(); bWaits = false; Tries = 0; Again = 0; }
		virtual void Poll(double Now) override
		{
			SteamAPI_RunCallbacks(); if (Again > 0 && Now > Again) { Again = 0; Look(); } else if (Again < 0) Again = Now + 2; SteamNetworkingMessage_t* M[64]; for (int32 N = 64; N == 64;) { N = SteamNetworkingMessages()->ReceiveMessagesOnChannel(0, M, 64); for (int32 K = 0; K < N; K++) { const uint64 From = M[K]->m_identityPeer.GetSteamID64(); if (Heard && Here.Contains(From)) Heard(From, {static_cast<const uint8_t*>(M[K]->m_pData), size_t(M[K]->m_cbSize)}); M[K]->Release(); } }
		}
		virtual void Send(Ride::PeerId To, std::span<const uint8_t> What, bool bSure) override { SteamNetworkingIdentity I; I.SetSteamID64(To); SteamNetworkingMessages()->SendMessageToUser(I, What.data(), uint32(What.size()), (bSure ? k_nSteamNetworkingSend_Reliable : k_nSteamNetworkingSend_UnreliableNoDelay) | k_nSteamNetworkingSend_AutoRestartBrokenSession, 0); }
		virtual Ride::Carrier& Out() override { return *this; } virtual Ride::PeerId Me() const override { return SteamUser()->GetSteamID().ConvertToUint64(); } virtual FString Name() const override { return UTF8_TO_TCHAR(SteamFriends()->GetPersonaName()); } virtual FString Says() const override { return bWaits ? TEXT("Asking Steam...") : TEXT("Read the code out to your friends, or invite them from Steam."); }
		virtual bool Invites() const override { return Lobby.IsValid(); } virtual void Invite() override { if (Lobby.IsValid()) SteamFriends()->ActivateGameOverlayInviteDialog(Lobby); }
		virtual void Listen(bool bOn) override { if (bOn == bListens || !SteamUser()) return; bListens = bOn; if (bOn) SteamUser()->StartVoiceRecording(); else SteamUser()->StopVoiceRecording(); }
		virtual bool Voice(TArray<uint8>& Into) override { uint32 Size = 0; Into.SetNumUninitialized(8192); if (SteamUser()->GetVoice(true, Into.GetData(), 8192, &Size, false, nullptr, 0, nullptr, 0) != k_EVoiceResultOK || !Size) return false; Into.SetNum(int32(Size)); return true; } // goes on for a moment after the key was let go, so that no word is cut off
		virtual void Unpack(std::span<const uint8_t> B, TArray<int16>& Into, int32 Rate) override { uint32 Size = 0; Into.SetNumUninitialized(32768); if (SteamUser()->DecompressVoice(B.data(), uint32(B.size()), Into.GetData(), 65536, &Size, uint32(Rate)) != k_EVoiceResultOK) Size = 0; Into.SetNum(int32(Size / 2)); }

	private:
		static constexpr const char* Key = "for_a_ride_room"; void Fail(const TCHAR* Why) { bWaits = false; if (Failed) Failed(Why); }
		void Look() { SteamMatchmaking()->AddRequestLobbyListStringFilter(Key, TCHAR_TO_UTF8(*Code), k_ELobbyComparisonEqual); SteamMatchmaking()->AddRequestLobbyListDistanceFilter(k_ELobbyDistanceFilterWorldwide); SteamMatchmaking()->AddRequestLobbyListResultCountFilter(4); Found.Set(SteamMatchmaking()->RequestLobbyList(), this, &FSteamLine::OnFound); }
		void OnCreated(LobbyCreated_t* R, bool bBad) { if (bBad || R->m_eResult != k_EResultOK) { Fail(TEXT("Steam could not open a room.")); return; } Lobby = CSteamID(uint64(R->m_ulSteamIDLobby)); bWaits = false; SteamMatchmaking()->SetLobbyData(Lobby, Key, TCHAR_TO_UTF8(*Code)); }
		void OnFound(LobbyMatchList_t* R, bool bBad) { if (!bBad && R->m_nLobbiesMatching) { Entered.Set(SteamMatchmaking()->JoinLobby(SteamMatchmaking()->GetLobbyByIndex(0)), this, &FSteamLine::OnEntered); return; } if (++Tries < 5) Again = -1; else Fail(TEXT("Nobody has a room with that code. Check it with your friend.")); } // a new room takes a few seconds to be found
		void OnEntered(LobbyEnter_t* R, bool bBad) { if (bBad || R->m_EChatRoomEnterResponse != k_EChatRoomEnterResponseSuccess) { Fail(R && !bBad && R->m_EChatRoomEnterResponse == k_EChatRoomEnterResponseFull ? TEXT("That room is full.") : TEXT("Steam could not get into that room.")); return; } Lobby = CSteamID(uint64(R->m_ulSteamIDLobby)); bWaits = false; const int32 N = SteamMatchmaking()->GetNumLobbyMembers(Lobby); for (int32 K = 0; K < N; K++) Came(SteamMatchmaking()->GetLobbyMemberByIndex(Lobby, K).ConvertToUint64()); }
		void Came(uint64 Who) { if (Who == Me() || Here.Contains(Who)) return; Here.Add(Who); if (Met) Met(Who); }
		STEAM_CALLBACK(FSteamLine, OnChat, LobbyChatUpdate_t); STEAM_CALLBACK(FSteamLine, OnAsked, GameLobbyJoinRequested_t); STEAM_CALLBACK(FSteamLine, OnData, LobbyDataUpdate_t); STEAM_CALLBACK(FSteamLine, OnSession, SteamNetworkingMessagesSessionRequest_t);
		CCallResult<FSteamLine, LobbyCreated_t> Created; CCallResult<FSteamLine, LobbyEnter_t> Entered; CCallResult<FSteamLine, LobbyMatchList_t> Found; TSharedPtr<FSteamClientInstanceHandler> Client; CSteamID Lobby, Lobby_; TSet<uint64> Here; FString Code; bool bWaits = false, bListens = false; int32 Tries = 0; double Again = 0; // Lobby_: where an accepted invitation leads
	};
	void FSteamLine::OnChat(LobbyChatUpdate_t* R) { if (!Lobby.IsValid() || uint64(R->m_ulSteamIDLobby) != Lobby.ConvertToUint64()) return; const uint64 Who = R->m_ulSteamIDUserChanged; if (R->m_rgfChatMemberStateChange & k_EChatMemberStateChangeEntered) Came(Who); else if (Here.Remove(Who) && Lost) Lost(Who); }
	void FSteamLine::OnAsked(GameLobbyJoinRequested_t* R) { Lobby_ = R->m_steamIDLobby; SteamMatchmaking()->RequestLobbyData(Lobby_); } // its code comes with the next one
	void FSteamLine::OnData(LobbyDataUpdate_t* R) { if (!Lobby_.IsValid() || uint64(R->m_ulSteamIDLobby) != Lobby_.ConvertToUint64()) return; const FString Its = UTF8_TO_TCHAR(SteamMatchmaking()->GetLobbyData(Lobby_, Key)); if (Asked && !Its.IsEmpty()) Asked(Its); }
	void FSteamLine::OnSession(SteamNetworkingMessagesSessionRequest_t* R) { if (Here.Contains(R->m_identityRemote.GetSteamID64())) SteamNetworkingMessages()->AcceptSessionWithUser(R->m_identityRemote); } // only from somebody in our room
}
#endif

TUniquePtr<FRideLine> FRideLine::Best()
{
#if RIDE_STEAM
	if (!FParse::Param(FCommandLine::Get(), TEXT("RideUdp"))) if (TUniquePtr<FRideLine> L = FSteamLine::Try()) return L;
#endif
	return MakeUnique<FUdpLine>();
}
