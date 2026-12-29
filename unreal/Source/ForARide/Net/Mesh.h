// Straight lines between a handful of computers over UDP, for one house, one PC with two windows, or friends who can reach each other's address: who is there, and messages that have to arrive, in order, over a net that loses them. Steam does all this by itself (Game/RideLine). Plain C++, no Unreal; tested by unreal/Tests/Party.cpp.
#pragma once
#include <deque>
#include <functional>
#include <map>
#include "Net/Party.h"

namespace Ride
{
	using Address = uint64_t; // an IPv4 address times 65536, and the port
	class Mesh : public Carrier
	{
	public:
		static constexpr uint16_t Port = 7788; Mesh(PeerId Mine, const std::string& Room, std::function<void(Address, std::span<const uint8_t>)> Throw_) : Me(Mine), Throw(std::move(Throw_)) { for (const char C : Room) Key = (Key ^ uint8_t(C)) * 16777619u; }
		std::function<void(PeerId)> Met, Lost; std::function<void(PeerId, std::span<const uint8_t>)> Heard;
		void Try(Address To) { if (To) Wanted_[To] = 0; } void Step(double Now); void Caught(Address From, std::span<const uint8_t> B); void Send(PeerId To, std::span<const uint8_t> What, bool bSure) override; void Goodbye(); size_t Many() const { return Known.size(); }
	private:
		enum Kind_ : uint8_t { Hi = 1, Quick, Sure, Got, Bye_ }; struct Peer { Address At = 0; double Seen = 0; uint32_t Next = 1, Want = 1; struct Kept { uint32_t N; double Sent; std::vector<uint8_t> B; }; std::deque<Kept> Out; std::map<uint32_t, std::vector<uint8_t>> Early; };
		std::vector<uint8_t> Head(Kind_ K) const; void Greet(Address To); PeerId Me; uint32_t Key = 2166136261u; std::function<void(Address, std::span<const uint8_t>)> Throw; std::map<PeerId, Peer> Known; std::map<Address, double> Wanted_; double Clock = 0, Beat = -9;
	};
}
