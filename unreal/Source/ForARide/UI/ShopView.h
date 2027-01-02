// The page Shop: the player's own custom shop. Who waits at the desk and what they want, the car that is being worked on, what it costs and what they pay, and the shop's name, logo and color. The rules are in Customs/, the building in Homes/. Plain C++; painted and worked by unreal/Tests/Hud.cpp. UI/Menu owns one.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "UI/Sheet.h"

namespace Ride::Customs { class Customs_; struct Piece; struct Ticket; struct Verdict; }
namespace Ride::Homes { class Estate; }
namespace Ride
{
	struct Choices;
	class ShopView
	{
	public:
		Customs::Customs_* Shop = nullptr; bool bHere = false, bBench = false; // bHere: the player stands in their shop, or before it; bBench: the car on the bench just now is the customer's
		std::function<double()> Purse; std::function<void(double)> Earns; std::function<std::string()> Work; std::function<void()> Changed; // Purse: cash and bank; Earns: less than none takes it; Work: to the customer's car, says what is in the way if it cannot be; Changed: cars or customers, the game has to look again
		static constexpr int Enter = 9, Drop = 8, Card = 100; // what a click means besides -1 and 1: Enter, send away, a tab, a logo or a color by its number
		int Rows() const; bool Take(int& Row, int By, Homes::Estate& E, bool& bNames); void Home(); int To(int Ask); // To: the row of the one who waits at the desk as number Ask, from 1, 0 for the top. Take: true when something about the building is another one now; Home: begin at the top
		bool bAsks(int Row) const; void Draw(Sheet& S, const Choices& C, int Row, bool bNames, double Dt, const std::function<void(double, double, double, double, int, int)>& Target);
		void Beside(Sheet& S, const Choices& C, int Car, bool bShort); // over the garage, while the customer's car is on the bench: what they want, what of it is done and what it will cost
	private:
		enum class Job : uint8_t { Tabs, Work, Put, Leave, Fix, Hand, Quit, Ask, Done, Name, Logo, Ink_, Frames }; struct Line { Job Is; int Nr = 0; }; std::vector<Line> Lines() const; bool bSign = false, bSure = false; std::string Says; double Said = 0, Since = 0, Glow = 0; int Was = -1; std::shared_ptr<Customs::Verdict> Told; std::string TellWho; double Spent = 0, HandOn = 0;
		struct Judged; std::shared_ptr<Judged> Seen; const Customs::Verdict& Now(const Customs::Piece& P); void Note(const std::string& T) { Says = T; Said = 5; } void Order(Sheet& S, const Customs::Ticket& T, const Customs::Verdict* V, double X, double Y, double W, double U);
	};
}
