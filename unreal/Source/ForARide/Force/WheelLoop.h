// The loop beside a real steering wheel: a thread of its own that asks Windows' driver where the rim stands and tells it how hard to push, a thousand times a second, however long the game takes over a picture.
// It finds the wheel by itself, comes back when it is plugged in again, checks once which way it pushes, and lets go when the game is silent, in the menu or gone. On other systems it finds nothing. Plain C++, no Unreal.
#pragma once
#include <memory>
#include <string>
#include <vector>
#include "Force/Controls.h"

namespace Ride
{
	struct WheelNews
	{
		bool bWheel = false, bChecking = false, bSure = false, bTurned = false; std::string Id, Name, Trouble; // Trouble: why there is no force, in words for the player. bTurned: forces go the other way round on this wheel
		double Lag = .012, Nm = 0, Clipped = 0, Rate = 0, Took = 0; // seconds until a force arrives; the force now; how much of the time the motor is at its limit; loops a second; milliseconds the driver takes for one force
	};

	class WheelLoop
	{
	public:
		WheelLoop(); ~WheelLoop(); WheelLoop(const WheelLoop&) = delete; WheelLoop& operator=(const WheelLoop&) = delete;
		void Start(); void Stop();
		void Known(const std::string& Id, bool bTurned, double Lag);  // a wheel that was checked in an earlier drive
		void Check();                                                 // check again which way it pushes. Hands may stay on
		void Look();                                                  // look for devices again
		std::vector<GamePart> Parts() const; WheelNews News() const;
		// Once a picture: what the car did since the last one. bOn is false in menus and when the window is not in front: then nothing pushes. Steering says which axis is the rim.
		void Hear(const std::vector<Beat>& Beats, const RimWants& Wants, const WheelTaste& Taste, bool bOn, const std::optional<Bind>& Steering);

	private:
		struct Inside; std::unique_ptr<Inside> In;
	};
}
