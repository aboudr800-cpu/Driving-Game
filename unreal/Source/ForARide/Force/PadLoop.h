// Every controller that Unreal does not hear by itself, by cable or Bluetooth and without any other program: Unreal reads only what speaks Microsoft's XInput, as Xbox controllers and most copies of them do. PlayStation, Switch, 8BitDo, Stadia and plain USB pads do not. Reads them through Windows' DirectInput on a thread of its own and says what changed, by the names of Unreal's keys.
// Also looks whether something else (Steam, DS4Windows) already shows the same pad to the game as an Xbox controller, and then stays silent, or every press would count twice. Plain C++, no Unreal. Tested by unreal/Tests/Pad.cpp.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Ride
{
	struct PadState { std::array<float, 6> Axes{}; uint32_t Buttons = 0; }; // left x, y, right x, y (-1 to 1, up is positive), left and right trigger (0 to 1); one bit for each of PadNames
	struct PadChange { const char* Key = ""; bool bAxis = false, bDown = false; float Value = 0; };
	const std::array<const char*, 26>& PadNames(); const std::array<const char*, 6>& PadAxes(); // buttons (triggers and sticks pushed far enough count as such too), and what moves

	// How a maker numbers the buttons. Plain: as nearly every pad without a name of its own does it, and Logitech's with the switch on D; Android: 8BitDo with its switch on D, Stadia, Shield and others made for phones too.
	enum class PadMake : uint8_t { None, Sony, Nintendo, Android, Plain }; PadMake MakeOf(unsigned Vendor, unsigned Product, bool bGamepad, const std::string& Name); // bGamepad: Windows calls it one. A wheel, a flight stick or a pedal is None
	PadState FromPad(PadMake Make, const std::array<float, 6>& Axes, const std::array<bool, 16>& Buttons, int HatX, int HatY, const PadState& Before);
	// What Windows says of a Sony pad: x, y, z, rx, ry, rz as -1 to 1, its buttons, and the cross as (right, down). Before is what it was, so that a trigger or stick at the edge does not flutter.
	PadState FromSony(const std::array<float, 6>& Axes, const bool* Buttons, int HatX, int HatY, const PadState& Before);
	std::vector<PadChange> PadChanges(const PadState& From, const PadState& To); // what to tell the game
	bool IsSonyPad(unsigned Vendor, unsigned Product);

	// Two pads that press at the same moment are one pad seen twice.
	class PadTwin
	{
	public:
		void Step(bool bPressed, bool bOtherHere, bool bOtherPressed, double Now); bool Is() const { return bOther && bTwin; }
	private:
		bool bTwin = true, bOther = false; double Mine = -1, Theirs = -1;
	};

	struct PadNews { bool bOwn = false, bTwin = false, bXbox = false; PadMake Make = PadMake::None; std::string Name; };

	class PadLoop
	{
	public:
		PadLoop(); ~PadLoop(); PadLoop(const PadLoop&) = delete; PadLoop& operator=(const PadLoop&) = delete;
		void Start(); void Stop(); PadNews News() const;
		std::vector<PadChange> Take(bool bListens); // once a picture. When nobody listens (the window is not in front) everything that was held is let go

	private:
		struct Inside; std::unique_ptr<Inside> In; PadState Told;
	};
}
