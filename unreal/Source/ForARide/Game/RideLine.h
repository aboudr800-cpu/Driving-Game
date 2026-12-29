#pragma once
#include "CoreMinimal.h"
#include "Net/Mesh.h"

// How friends' computers reach each other. Two ways: Steam (rooms by code or invitation, straight lines through any router, and voices), and plain UDP for one PC with two windows or friends on one network. What is said over it is in Net/Party.
class FRideLine
{
public:
	virtual ~FRideLine() = default;
	TFunction<void(Ride::PeerId)> Met, Lost; TFunction<void(Ride::PeerId, std::span<const uint8_t>)> Heard; TFunction<void(const FString&)> Failed, Asked; // Failed: this room cannot be had, and why; Asked: a friend's invitation was accepted: the code of their room
	virtual bool Open(const FString& Code, bool bMine) = 0; virtual void Leave() = 0; virtual void Poll(double Now) = 0; virtual Ride::Carrier& Out() = 0; virtual Ride::PeerId Me() const = 0; virtual FString Name() const = 0; virtual FString Says() const = 0; // bMine: a room of one's own, otherwise somebody's
	virtual bool Invites() const { return false; } virtual void Invite() {} // the window in which Steam lets one ask friends in
	virtual void Listen(bool) {} virtual bool Voice(TArray<uint8>&) { return false; } virtual void Unpack(std::span<const uint8_t>, TArray<int16>& Into, int32) { Into.Reset(); } // the microphone: on or off, what it has heard, packed, and a friend's made into sound again at so many samples a second
	static TUniquePtr<FRideLine> Best(); // Steam when it runs, or else UDP; the command line can ask for UDP with -RideUdp
};
