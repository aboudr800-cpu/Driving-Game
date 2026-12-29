// The instruments behind the steering wheel, painted for each car as they are in it: the Porsche's five round ones, the Skyline's, the RX-7's white VeilSide dials, the stock car's race dash, the Mustang's track page, and one or two big ones for the rest. Plain C++, no Unreal; painted by unreal/Tests/Inside.cpp. From drawCluster in the browser game's src/realCar.js.
#pragma once
#include "UI/Sheet.h"

namespace Ride
{
	struct DialNow { double Rpm = 900, Redline = 7000, Mph = 0, Throttle = 0, Slide = 0, Now = 0; std::string Gear = "1"; }; Spot2 DialSize(const std::string& Car); int ShiftLit(double Rpm, double Redline, bool& bFlash); // how many of ten shift lights are on
	class Dials
	{
	public:
		bool Step(const std::string& Car, const DialNow& D, double Dt); void Paint(Sheet& S, const std::string& Car, double Scale); // Step: true when the picture would look different now
	private:
		DialNow Is; double Boost = 0, Split = 0, Oil = 60, Water = 200, Hot = 210; std::string Shown;
	};
}
