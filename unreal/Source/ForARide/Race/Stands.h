// The crowd at the race park: who sits or stands where, and what gets them going. They clap for a car that comes by fast, stand up and wave when somebody wins or sets a new best time, and settle again, not all at once. Data/racecrowd.txt (tools/unreal/race_park.py) has the places.
// Only people within a couple of hundred metres change what they do, the nearest first and only so many with each picture: thousands of them must not cost anything. Plain C++, no Unreal; tested by unreal/Tests/Stands.cpp. Game/RideStands draws them.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "People/AtRace.h"
#include "UI/Menu.h"

namespace Ride
{
	const Self& Watcher(int Nr); bool Capped(int Nr);                                                                      // who they are and what they wear; some in a cap

	class Stands
	{
	public:
		struct Fan { Vec At; double Yaw = 0; Watching Does = Watching::Sits; int Who = 0; Watching Now = Watching::Sits; bool bAlive = false; }; std::vector<Fan> All; // At: the feet, as RidePerson's; Does: when nothing happens; Now: what they are shown doing; bAlive: a living body stands there in place of the model
		void Read(const std::string& Text, const Vec& By = {}); struct Car { Vec At; double Speed = 0; };
		void Cheer(const Vec& At, double Reach, double Much, double Delay = 0);                                        // Much: 1 brings nearly everybody to their feet
		void Step(double Dt, const Vec& Eye, const std::vector<Car>& Cars, const std::function<void(int)>& Changed);   // Changed: this one does something else now, or has become alive or a model again
		Vec Place(const Fan& F) const; double Going(const Fan& F, int Nr) const; double Clock() const { return Time; } // Place: where the feet are now, a step ahead of the seat when up from it; Going: how carried away they are, 0 to 1
		std::vector<int> Alive; int Living = 8; static constexpr double Near = 26, Far = 190; static constexpr int Most = 32; // Living: so many bodies at most; Most: changes with each picture
	private:
		struct Joy { Vec At; double Reach = 0, Much = 0, Since = 0; }; std::vector<Joy> Joys; std::vector<int> Close; double Time = 0, Sorted = 1e9; size_t Next = 0; std::vector<double> Passed;
	};
}
