// The instruments behind the steering wheel of each car, after the real ones: printed dials with their bezels, what is lit from behind at night, digital screens, and the needles, which are no part of any picture: the material M_CarDials draws them itself, standing above the dial with an edge, a shine and a shadow. Plain C++, no Unreal; painted by unreal/Tests/Inside.cpp.
// GT2 RS: five round ones, a rev counter in the colour of titanium, black dials with yellow needles and marks. Nismo 400R: 320 km/h and 11,000 rpm, with torque, boost and oil in the middle of the dash. RX-7: VeilSide's white dials. M4: the M view, with speed, gear and Drivelogic in the middle of its screen. Trackhawk: the rev counter in the middle, a 200 mph speedometer to its left. SVJ, 765LT, Mustang GTD: their own screens. Camaro: a race car's dash. Daytona SP3: one great rev counter to 10,000 in the middle of its wide screen, what the car does on both sides. 992 GT3 R: the race display with the shift lights along its top.
#pragma once
#include <array>
#include "UI/Sheet.h"

namespace Ride
{
	struct DialNow { double Rpm = 900, Redline = 7000, Mph = 0, Throttle = 0, Slide = 0, Now = 0, Fuel = .8, Miles = 0; std::string Gear = "1", Clock = "9:41"; }; Spot2 DialSize(const std::string& Car); int ShiftLit(double Rpm, double Redline, bool& bFlash); double ShiftUp(double Rpm, double Redline); // how many of ten shift lights are on; the same with parts of one, for lights that come up softly
	struct Pointer { double X = 0, Y = 0, Tail = 0, Tip = 0, Angle = 0, Wide = 0, Hub = 0; uint32_t Color = 0; }; // a needle: its middle and lengths in the picture's dots, radians from the right, clockwise. Hub: the cap over its middle
	class Dials
	{
	public:
		enum Layer { Face_, Lit_, Live_ }; std::array<Pointer, 7> Needles{}; // Face: print, bezels, as daylight shows them. Lit: the same marks as they glow at night. Live: whatever changes, digits and whole screens
		bool Step(const std::string& Car, const DialNow& D, double Dt); void Paint(Sheet& S, const std::string& Car, double Scale, Layer L); static bool Printed(const std::string& Car) { return Car == "gt2rs" || Car == "nismo" || Car == "rx7"; } // Step: true when the live picture would look different now. Printed: real dials and no screen
	private:
		DialNow Is; double Boost = 0, Split = 0, Oil = 60, Water = 200, Hot = 210, Shown_[2]{}; Reading Fast; std::string Shown;
	};
}
