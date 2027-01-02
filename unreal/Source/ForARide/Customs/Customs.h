// The player's own custom shop: who comes in, what they want done to their car, what parts cost, and what they say and pay when they fetch it. An order is made from a car that is really built first and described afterwards, so nobody asks for what cannot be done, or not for that money.
// Plain C++, no Unreal; tested by unreal/Tests/Customs.cpp. All sums are the game's own dollars. What anything costs or pays stands in Customs.cpp, in Prices and Fee, and nowhere else.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "UI/Menu.h"

namespace Ride::Customs
{
	constexpr double Opening = 75000; constexpr int Waits = 3; // what the building costs; how many customers wait for an answer at most
	struct Piece { int Car = 0; Look Is; Bay::Build Heart; Chassis Under; bool operator==(const Piece&) const = default; std::string Text() const; void Read(const std::string& From); }; // one car as it stands on the lift: how it looks, its engine, its springs
	Piece CameIn(int Car); Piece PieceOf(const Choices& C, int Car); void PutOn(Choices& C, const Piece& P); // as the factory made it; out of the garage's choices and back into them. The player's own car of that kind has to be kept with PieceOf and put back afterwards
	double PartsCost(const Piece& From, const Piece& To); // everything that is not as it was. What goes back to how the factory had it costs nothing

	enum class Want : uint8_t { Paint, Finish, Seats, Power, Sixty, Low, Rims, Kit, Glow, Glass, Stripes, Clean, Many };
	struct Wish { Want Is = Want::Paint; double To = 0, From = 0, Worth = 0; bool operator==(const Wish&) const = default; }; // To: colour, number of the finish, hp, seconds, mm; From: how the car came in that; Worth: what they pay for it
	enum class Taste : uint8_t { Racer, Collector, Show, Daily, Many }; const char* NameOf(Taste T);
	struct Ticket
	{
		uint32_t Seed = 0; std::string Who; Taste Likes = Taste::Daily; Piece Car; std::vector<Wish> Wants; double Fee = 0, Minutes = 30; int Stars = 1; bool operator==(const Ticket&) const = default; // Fee: for the work, on top of the parts; Minutes: of playing, until they become impatient
		double Budget() const; std::vector<std::string> Says() const; /* a line for each wish */ std::string Hello() const; std::string Text() const; bool Read(const std::string& From);
	};
	Ticket Comes(uint32_t Seed, int Stars, Piece* Answer = nullptr);                       // the same number, the same customer. Answer: one way to do it

	struct Verdict { std::vector<double> Met; double Quality = 0, Match = 1, Parts = 0, Fee = 0, Tip = 0; int Points = 0; std::string Says; double Total() const { return Parts + Fee + Tip; } }; // Met: 0 to 1 for each wish; Match: how the colours go together; Quality: all in all; Points: for the shop's name, may be less than none
	Verdict Judge(const Ticket& T, const Piece& Done, double Minutes);

	class Customs_ // the shop itself, kept with the player's money
	{
	public:
		bool bOpen = false; std::string Name = "Your Shop"; double Points = 0, Made = 0; int Done = 0; std::vector<Ticket> Asks; bool bBusy = false; Ticket Job; Piece Work; double Paid = 0, Hurt = 0, Minutes = 0; // Work: the customer's car as it stands now. Paid: for parts so far; Hurt: what it costs to mend, not yet paid
		int Stars() const; double Next() const; // 1 to 5; how far to the next one, 0 to 1
		bool Open(double& Cash, uint32_t Seed); void Tick(double Dt, uint32_t Seed);          // Seed: anything, for who comes next
		bool Take(size_t Ask); void Wave(size_t Ask);                                       // says yes; sends them away
		double Costs(const Piece& To) const { return PartsCost(Work, To); } bool Build(const Piece& To, double& Cash); // what these changes cost next to what is on it now; does them, if there is the money
		void Bang(double Speed); double Mend(double& Cash);                                // a crash on the test drive, m/s; pays as much of it as there is
		bool Ready() const { return bBusy && Hurt <= 0; } Verdict HandOver(double& Cash); void GiveUp(); // the customer fetches it: pays; or the car goes back unfinished, and the parts are gone
		std::string Text() const; void Read(const std::string& From);
	private:
		double Since = 0; void End();
	};
}
