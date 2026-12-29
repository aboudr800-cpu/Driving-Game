// Everything about the wheel on the desk that is not the car: finding it, sliders that suit it, setting up pedals and buttons one after the other, and what is kept between games. Plain C++, no Unreal; Game/RideCar.cpp asks it once a picture.
#pragma once
#include "Force/WheelLoop.h"

namespace Ride
{
	struct WheelRow { const char *Key, *Name, *Help; double WheelTaste::* To; double Low, High, Step; const char* Unit; }; // Unit: "%" shows it as a share
	const std::vector<WheelRow>& WheelRows();
	void TurnRow(WheelTaste& T, size_t Row, int By); std::string RowText(const WheelTaste& T, size_t Row);

	class WheelRig
	{
	public:
		WheelTaste Taste; WheelControls Controls; WheelHands Hands; WheelNews News; bool bDrives = false, bChanged = false; // bDrives: the wheel was the last thing used, not the keys; bChanged: there is something new to keep
		void Open(const std::string& Kept); void Close() { Loop.Stop(); } std::string Text() const;
		void Tick(bool bMenu, bool bOtherHands) { Take(Loop.Parts(), Loop.News(), bMenu, bOtherHands); } // bOtherHands: keys or a game pad are steering
		void Take(const std::vector<GamePart>& Parts, const WheelNews& Now, bool bMenu, bool bOtherHands);
		void Felt(const CarPhysics& Car) { if (Beats.size() < 64) Beats.push_back(Feeling.Step(Car, Taste, Hands.Turn)); } // after every step of the car
		void Send(const CarPhysics& Car, bool bOn);                                                                       // after the last one
		void Calm() { bSkip = true; Feeling.Calm(); }                                                                      // the car was put somewhere else
		void Learn(); void Skip(); void EndLearning() { Step = -1; Controls.Stop(); } bool Learning() const { return Step >= 0; } std::string Prompt() const, Status() const; // setting up, one control after the other
		void Check() { Loop.Check(); }

	private:
		WheelLoop Loop; Feel Feeling; std::vector<Beat> Beats; std::vector<GamePart> Last; std::string Mine; int Step = -1; bool bSkip = false, bKnown = false; double LastTurn = 0, KeptLag = .012; bool bKeptTurned = false;
	};
}
