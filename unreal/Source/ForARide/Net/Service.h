// The waiter comes to whoever plays: he leaves his round, asks at the chair what it may be, fetches it from the bar, holds it out, and goes back to his round.
// A visit is its beginning and the answer; where he is at any moment follows from these two, so friends see the same and only a few bytes go over the line. Plain C++, no Unreal; tested by unreal/Tests/AtBar.cpp.
#pragma once
#include "Net/Crowd.h"

namespace Ride::Casino
{
	struct Visit { uint64_t Who = 0; int Table = 0, Chair = 0, Answer = 0; double Begin = 0, AnswerAt = 0; }; // Answer: 0 none yet, 1 to 6 a drink (Foot/Habits' kinds, one more), 7 cigarettes, 8 no. Times: seconds, the same for everybody
	class Service
	{
	public:
		static constexpr int Smokes = 7, No = 8; static constexpr double Patience = 16, First = 12, Again = 240;
		struct Now_ { bool bOn = false; Guest G; double Reach = 0; int Carries = 0; bool bHands = false; }; // Reach: 0 to 1, how far he holds it out; Carries: what he brings, as Answer; bHands: it is in his hand and no longer on the tray
		enum class Is : uint8_t { Asks, Goes, Here, Gives, NoOne }; struct Event { Is What; bool bMine; int Answer; };
		Service(const House& H, const Crowd& C) : In(&H), Of(&C) {}
		void Step(double Now, double Dt); Now_ At(double Now) const; std::vector<Event> Out;
		void Me(uint64_t Id, int Table, int Chair, bool bWants); void Call() { if (Table_ >= 0) bCalled = true; } bool Comes() const { return bHas && V.Who == Id_; } // Table: -1 when not at one
		bool Asks(double Now) const { return Comes() && !V.Answer && Now > Arrive + .3 && Now < Arrive + Patience; } void Say(int Answer, double Now);
		std::function<void(const Visit&)> Tell; void Heard(uint64_t From, Visit What, double Now); bool Plan(const Visit& What); double Ends() const { return End; } double Comes_() const { return Arrive; }
	private:
		const House* In; const Crowd* Of; Visit V; bool bHas = false, bCalled = false, bWants_ = false; uint64_t Id_ = 1; int Table_ = -1, Chair_ = 0; double Next = 1e18, Last = 0, Told = 0;
		Vec Spot, Bar; double Turn = 0, BarTurn = 0, EndTurn = 0, FromTurn = 0, Arrive = 0, Leaves = 0, AtBar = 0, OffBar = 0, Back = 0, Gives = 0, Goes = 0, Joined = 0, End = 0; Crowd::Way To, Away, Again_, Home; int Stage = 0; void After(); void Further();
	};
}
