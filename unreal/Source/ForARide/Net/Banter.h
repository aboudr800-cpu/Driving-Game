// What the people of the casino say, and when: the dealers go by what lies on their table, the others by who comes up to them. A line waits until its person has finished the one before, and is dropped when it comes too late.
// Which way a thing is said comes from the table itself, so friends round one table hear the same words. Plain C++, no Unreal; tested by unreal/Tests/Voices.cpp.
#pragma once
#include <deque>
#include "Net/Tables.h"
#include "Sound/Voices.h"

namespace Ride::Casino
{
	enum class Speaker : uint8_t { Cards1, Roulette, Poker, Cards2, High, Craps, Bar, Cash, Valet, Guard, Waiter, Count }; const char* SpeakerName(Speaker S); const char* SpeakerTitle(Speaker S); // the name in the pack; what stands before their words: "Dealer"
	class Banter
	{
	public:
		Banter(const VoicePack& Of, const Tables& T); Speaker At(size_t Table) const { return Who[Table]; }
		void Step(const Tables& T, double Dt);              // once a picture
		void Say(Speaker S, const std::string& What, double Within = 2.5, int Where = 0); // Within: seconds, after that it is not said any more
		void Meets(Speaker S, double Away, double Near, int Where = 0, const char* What = "hello"); // once a picture: how far the player is from them; they greet whoever comes close, and again only after a while
		struct Said { Speaker By; int Line, Where; }; std::vector<Said> Out; // from now on they are saying it; whoever plays the sound empties it. Where: of several guards, which one
		bool Busy(Speaker S) const { return Now[size_t(S)].Left > 0; }
	private:
		struct Wish { std::string What; double Until; uint32_t Way; int Where; }; struct Mouth { std::deque<Wish> Next; double Left = 0; }; struct Met { bool bClose = false; double Again = -1; };
		struct Seen { bool bKnown = false; int On = -1, Turn = -1, Which = -1, Point = 0, Shooter = -1, Last = -1; uint32_t Nr = 0; size_t Board = 0; double Left = -1, Waits = 0; bool bTold = false; std::vector<uint64_t> Sits; std::vector<std::vector<Hand>> Hands; std::vector<Poker::Act> Did; std::vector<Chips> Bets, Straight; std::array<bool, 37> Hit{}; };
		void Tell(size_t K, const std::string& What, double Within = 3); void Clear(size_t K) { Now[size_t(Who[K])].Next.clear(); } void Guests(size_t K, const Table& T, Seen& S); void Cards(size_t K, const Blackjack& B, Seen& S); void Wheel(size_t K, const Roulette& R, Seen& S); void Holdem(size_t K, const Poker& P, Seen& S, double Dt); void Dice(size_t K, const Craps& C, Seen& S);
		const VoicePack& Pack; std::vector<Speaker> Who; std::vector<Seen> Were; std::array<Mouth, size_t(Speaker::Count)> Now; std::array<std::array<Met, 4>, size_t(Speaker::Count)> Known; double Clock = 0; uint32_t State_ = 0, Any = 1;
	};
}
