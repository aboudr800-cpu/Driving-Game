#pragma once
#include "UI/LookAround.h"
#include "UI/RideOverlay.h"
#include "CoreMinimal.h"
#include "UI/Hud.h"
#include "UI/MapView.h"
#include "UI/News.h"

class APlayerController; class SRideOverlay;

// Everything the player sees over the picture and does outside driving: gauge, map, menu, photo view, and what they chose, kept in Saved/Ride.txt.
class FRideScreen
{
public:
	Ride::Choices Kept; Ride::Menu Menu; bool bPhoto = false, bOnFoot = false, bLeans = false; TFunction<void(Ride::Sheet&, bool)> Over, Race; void SetLive(UTexture* T) { if (Overlay) Overlay->SetLive(T); } // bLeans: the player looks closely at the car's screen, where Escape means back. Over: what else is drawn, for someone out of the car; told whether a pad is used. Race: the same, over gauge and map, for the dark moment before a race
	bool Open(UWorld* World, const Ride::RideMap& Map); // true when the player has chosen before
	 void Close(UWorld* World); void Pictures(); void Save() const; mutable float Unsaved = 0; void Borrow(int32 Car, const std::string& Wears); void Lift(int32 Car, const std::string& Wears); /* as Borrow, for a car on the bench: the player goes on driving their own */ int32 Real() const { return Own ? Own->Car : Kept.Car; } int32 LentNr() const { return Lent; } void GiveBack(); bool Lends() const { return Own.IsSet(); } Ride::Choices Mine() const { Ride::Choices C = Kept; if (Own) Like(C, *Own, Lent); return C; } // Borrow: a friend's car as they have it, while the player's own of that kind stays as it is and is what gets saved
	Ride::Menu::Asks Keys(const APlayerController& P, const std::vector<Ride::Press>& Wheel = {}); // what the menu asks of the game this frame
	TUniquePtr<Ride::MapView> Atlas; Ride::MapState Around; TFunction<void(const Ride::MapView::Aim&)> Travel; bool Maps() const { return Atlas && Atlas->bOpen; } // the whole map; what is on it; where the player wants to be put
	void Draw(const Ride::HudState& Now, float Seconds); Ride::Orbit Turns; /* how far the player has turned the car, or their head inside it, on the pages that change it */ int32 PadKind = 1; /* 1 Xbox, 2 PlayStation, 3 Nintendo */ bool Busy() const { return Menu.bOpen || bPhoto || Fresh.bOpen; } Ride::NewsView Fresh;

private:
	TOptional<Ride::Choices> Own; int32 Lent = 0; static void Like(Ride::Choices& To, const Ride::Choices& From, int32 Car);
	void Looks(const APlayerController& P); bool Rolls(double X, double Y) const; bool bDrags = false; FVector2D DragAt = FVector2D::ZeroVector;
	TUniquePtr<Ride::RoadMap> Roads; Ride::Hud Hud; TSharedPtr<Ride::Sheet> Sheet; TSharedPtr<SRideOverlay> Overlay; bool bPad = false;
};
