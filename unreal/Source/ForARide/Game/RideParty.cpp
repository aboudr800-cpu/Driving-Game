#include "Game/RideParty.h"
#include "HAL/PlatformTime.h"
#include "UI/CrewView.h"

double URideParty::Now() const { return FPlatformTime::Seconds(); }
void URideParty::Deinitialize() { Quit(); Line.Reset(); Super::Deinitialize(); }
void URideParty::Host() { Begin(UTF8_TO_TCHAR(Ride::NewCode(FMath::Rand() ^ uint32(FPlatformTime::Cycles64())).c_str()), true); }
void URideParty::Join(const FString& Code) { Begin(UTF8_TO_TCHAR(Ride::CleanCode(TCHAR_TO_UTF8(*Code)).c_str()), false); }

void URideParty::Begin(const FString& Code, bool bMine)
{
	Quit(); if (!Line) Line = FRideLine::Best(); if (Code.Len() != 6) { Note = TEXT("A room code has six letters and numbers."); return; } Code_ = Code;
	Line->Failed = [this](const FString& Why) { Next = TEXT("!") + Why; }; Line->Asked = [this](const FString& To) { Next = To; }; // done at the next Poll, not in the middle of theirs
	if (!Line->Open(Code, bMine)) { Note = TEXT("The network would not open. Is a firewall in the way?"); return; }
	Party = MakeUnique<Ride::Party>(Line->Me(), Line->Out(), Now(), bMine); bFresh = !bMine; Since = Now(); Party->SpecFor = [](const std::string& Wears) { Ride::Choices C; C.Read(Wears); return Ride::SpecOf(C, C.Car); }; Party->Tip = [this](const std::string& T) { Tip = UTF8_TO_TCHAR(T.c_str()); };
	Party->OnWorld = [this](const Ride::WorldNow&, bool bOther) { bNews = true; bMap |= bOther; }; Party->OnVoice = [this](Ride::Friend& F, std::span<const uint8_t> B) { FSaid S; S.Who = F.Id; Line->Unpack(B, S.Sound, VoiceRate); if (S.Sound.Num()) { Talked.Add(F.Id, Now()); Voices.Add(MoveTemp(S)); } };
	Party->OnMusic = [this](Ride::Friend& F, std::span<const uint8_t> B) { if (Tunes.Num() < 400) { FTune T; T.Who = F.Id; T.Piece.Append(B.data(), int32(B.size())); Tunes.Add(MoveTemp(T)); } };
	Line->Met = [this](Ride::PeerId P) { if (Party) Party->Met(P); }; Line->Lost = [this](Ride::PeerId P) { if (Party) Party->Lost(P); }; Line->Heard = [this](Ride::PeerId P, std::span<const uint8_t> B) { if (Party) Party->Heard(P, B, Now()); }; Note.Reset();
}
void URideParty::Quit(const FString& Why) { Party.Reset(); if (Line) { Line->Met = nullptr; Line->Lost = nullptr; Line->Heard = nullptr; Line->Leave(); } Note = Why; bNews = bMap = bFresh = bMike = false; Voices.Reset(); Tunes.Reset(); Talked.Reset(); }

void URideParty::Poll()
{
	if (!Line) Line = FRideLine::Best(); if (!Line->Asked) Line->Asked = [this](const FString& To) { Next = To; }; Line->Poll(Now()); // also without a room: an invitation may come
	if (!Next.IsEmpty()) { const FString To = MoveTemp(Next); Next.Reset(); if (To.StartsWith(TEXT("!"))) Quit(To.Mid(1)); else Join(To); }
	TArray<uint8> Said; if (Party && Line->Voice(Said)) { Party->Talk({Said.GetData(), size_t(Said.Num())}, Now(), How_); Spoke = Now(); }
}
void URideParty::Mike(bool bOn, uint8 How) { bMike = bOn && Party; if (bOn) How_ = How; if (Line) Line->Listen(bMike); }

static uint32_t PaintNr(const Ride::Choices& C) { const Ride::Ink P = Ride::Worn(C, C.Car).Paint; const auto B = [](float V) { return uint32_t(FMath::Clamp(FMath::RoundToInt32(V * 255), 0, 255)); }; return B(P.R) << 16 | B(P.G) << 8 | B(P.B); }
void URideParty::Fill(Ride::RoomView& V, const Ride::Choices& C, const Ride::CarPhysics& Mine) const
{
	V.bOpen = Party.IsValid(); V.Friends.clear(); V.Says = TCHAR_TO_UTF8(*Note); if (!Party) { V.bHost = true; return; } V.Code = TCHAR_TO_UTF8(*Code_); V.bHost = Party->Host(); V.bInvites = Line->Invites(); V.Mine = TCHAR_TO_UTF8(*Line->Name()); V.Paint = PaintNr(C); if (V.Says.empty()) V.Says = Party->Trouble.empty() ? Party->Alone() && bFresh && Now() - Since > 12 ? "Nobody has answered yet. Check the code, or wait here." : TCHAR_TO_UTF8(*Line->Says()) : Party->Trouble;
	for (const auto& F : Party->All()) { Ride::Choices Its; Its.Read(F->Wears); const double* T = Talked.Find(F->Id); V.Friends.push_back({F->Nr, F->Name, F->Visible() ? Ride::CrewView::Far((F->Car->Pos - Mine.Pos).Length(), C.Measure == Ride::Units::Miles) : "on the way", PaintNr(Its), F->Id == Party->HostId(), T && Now() - *T < .4, F->Id}); }
}
