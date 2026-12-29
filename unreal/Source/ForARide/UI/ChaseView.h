// How a chase stands, at the top of the picture; the few words when it is over; and the fade to black of an arrest. Plain C++, drawn on a Sheet.
#pragma once
#include "UI/Sheet.h"

namespace Ride
{
	struct ChaseState { std::string Head, Line; double Bar = 0, Dark = 0; int How = 0; std::string Tip; }; // How: 0 they see one, 1 they are searching, 2 got away, 3 caught
	class ChaseView
	{
	public:
		void Draw(Sheet& S, const ChaseState& C, double Dt);
	private:
		double Shown = 0, Time = 0, Bar = 0, Tipped = 0; ChaseState Last; std::string Tip;
	};
}
