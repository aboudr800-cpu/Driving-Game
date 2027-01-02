// What a cabin can be trimmed in: that every set can be worn by every car, that it comes back out of its text, and that nonsense from elsewhere does no harm.
#include "Cabin/Trim.h"
#include <cstdio>
using namespace Ride;
int main()
{
	int Right = 0, Wrong = 0; const auto Is = [&](bool b, const char* What) { (b ? Right : Wrong)++; if (!b) std::printf("WRONG %s\n", What); };
	Is(TrimSets().size() == 16, "sixteen sets"); Is(HideInks().size() >= 20, "enough colours"); for (size_t P = 0; P < TrimParts; P++) Is(!HidesFor(TrimPart(P)).empty(), "every part has a material");
	for (const char* Car : {"gt2rs", "gtd", "huracan", "m4", "mclaren", "nascar", "nismo", "rx7", "svj", "trackhawk", "sp3"}) { Is(SetOn(Car, {}) == -1, "bare is its own"); for (size_t K = 0; K < 16; K++) { const Trim T = Wearing(Car, K); Is(SetOn(Car, T) == int(K), "a set is known again"); Is(Trim::From(T.Text()) == T, "text and back"); Trim U = T; U.Of[0].Ink ^= 0x10; Is(SetOn(Car, U) == -2, "changed is no set"); const TrimNumbers N = NumbersOf(Car, T); for (size_t P = 0; P < TrimParts; P++) Is((N.Tone[P][3] > .5f) == HasTrim(Car, TrimPart(P)), "numbers for what it has"); } }
	Is(!HasTrim("gt3r") && Wearing("gt3r", 3).Plain(), "the race car stays as it is"); Is(Trim::From("").Plain() && Trim::From("zzzzzzz").Plain() && Trim::From("12345").Plain(), "nonsense is nothing"); Is(Trim::From("ffffffz").Of[0].Hide == 0, "an unknown material"); Is(Trim::From("ffffffe").Of[0].Hide == 0, "no carbon seats");
	Is(Trim{}.Text() == "---------", "nothing is short"); std::printf("%d right, %d wrong\n", Right, Wrong); return Wrong ? 1 : 0;
}
