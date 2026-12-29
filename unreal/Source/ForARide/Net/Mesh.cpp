#include "Mesh.h"

namespace Ride
{
	// Every packet: a mark that only this room's players know, who sends it, what it is.
	std::vector<uint8_t> Mesh::Head(Kind_ K) const { std::vector<uint8_t> B; for (int I = 0; I < 4; I++) B.push_back(uint8_t(Key >> (8 * I))); for (int I = 0; I < 8; I++) B.push_back(uint8_t(Me >> (8 * I))); B.push_back(uint8_t(K)); return B; }
	static void Put32(std::vector<uint8_t>& B, uint32_t N) { for (int I = 0; I < 4; I++) B.push_back(uint8_t(N >> (8 * I))); } static uint64_t Get(std::span<const uint8_t> B, size_t At, int N) { uint64_t V = 0; for (int I = 0; I < N; I++) V |= uint64_t(B[At + size_t(I)]) << (8 * I); return V; }
	void Mesh::Greet(Address To) { auto B = Head(Hi); B.push_back(uint8_t(Known.size())); for (const auto& [Id, P] : Known) for (int I = 0; I < 6; I++) B.push_back(uint8_t(P.At >> (8 * I))); Throw(To, B); } // with everybody we know, so that they find each other
	void Mesh::Step(double Now)
	{
		Clock = std::max(Clock, Now); for (auto& [Id, P] : Known) { int N = 0; for (auto& K : P.Out) { if (N++ > 24) break; if (Clock - K.Sent < .12) continue; K.Sent = Clock; auto B = Head(Sure); Put32(B, K.N); B.insert(B.end(), K.B.begin(), K.B.end()); Throw(P.At, B); } }
		if (Clock - Beat < 1) return; Beat = Clock; for (const auto& [Id, P] : Known) { Greet(P.At); Wanted_.erase(P.At); } for (auto& [To, N] : Wanted_) if (N++ < 60) Greet(To); std::vector<PeerId> Away; for (const auto& [Id, P] : Known) if (Clock - P.Seen > 120) Away.push_back(Id); for (const PeerId Id : Away) { Known.erase(Id); if (Lost) Lost(Id); }
	}
	void Mesh::Send(PeerId To, std::span<const uint8_t> What, bool bSure)
	{
		const auto P = Known.find(To); if (P == Known.end()) return; if (!bSure) { auto B = Head(Quick); B.insert(B.end(), What.begin(), What.end()); Throw(P->second.At, B); return; } if (P->second.Out.size() > 400) return; auto B = Head(Sure); Put32(B, P->second.Next); B.insert(B.end(), What.begin(), What.end()); Throw(P->second.At, B); P->second.Out.push_back({P->second.Next++, Clock, {What.begin(), What.end()}});
	}
	void Mesh::Goodbye() { for (const auto& [Id, P] : Known) for (int I = 0; I < 3; I++) Throw(P.At, Head(Bye_)); Known.clear(); }
	void Mesh::Caught(Address From, std::span<const uint8_t> B)
	{
		if (B.size() < 13 || uint32_t(Get(B, 0, 4)) != Key) return; const PeerId Id = Get(B, 4, 8); if (Id == Me || !Id) return; const auto K = B[12]; const auto Rest = B.subspan(13); auto P = Known.find(Id);
		if (K == Hi)
		{
			if (Rest.empty() || Rest.size() != 1 + size_t(Rest[0]) * 6) return; if (P == Known.end()) { if (int(Known.size()) >= Party::Most - 1) return; P = Known.emplace(Id, Peer{}).first; P->second.At = From; P->second.Seen = Clock; Greet(From); if (Met) Met(Id); P = Known.find(Id); if (P == Known.end()) return; }
			P->second.At = From; P->second.Seen = Clock; for (size_t I = 0; I < Rest[0]; I++) { const Address A = Get(Rest, 1 + I * 6, 6); if (std::none_of(Known.begin(), Known.end(), [A](const auto& O) { return O.second.At == A; }) && !Wanted_.count(A) && Wanted_.size() < 16) Wanted_[A] = 0; } return;
		}
		if (P == Known.end()) return; Peer& Q = P->second; Q.Seen = Clock; if (K == Bye_) { Known.erase(P); if (Lost) Lost(Id); return; } if (K == Quick) { if (Heard) Heard(Id, Rest); return; }
		if (Rest.size() < 4) return; const uint32_t N = uint32_t(Get(Rest, 0, 4)); if (K == Got) { while (!Q.Out.empty() && Q.Out.front().N < N) Q.Out.pop_front(); return; } if (K != Sure) return;
		if (N >= Q.Want && N < Q.Want + 512) Q.Early.emplace(N, std::vector<uint8_t>(Rest.begin() + 4, Rest.end())); std::vector<std::vector<uint8_t>> Now; while (!Q.Early.empty() && Q.Early.begin()->first == Q.Want) { Now.push_back(std::move(Q.Early.begin()->second)); Q.Early.erase(Q.Early.begin()); Q.Want++; }
		auto A = Head(Got); Put32(A, Q.Want); Throw(From, A); for (const auto& M : Now) if (Heard) Heard(Id, M); // last of all: whoever hears it may say goodbye
	}
}
