#include "Homes/Feats.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "Driving/CarPhysics.h"
#include "Race/Laps.h"

namespace Ride::Homes
{
	const FeatInfo& InfoOf(Feat F)
	{
		static const std::array<FeatInfo, size_t(Feat::Count)> All{{
			{"street", "Street races", Counts::Times, {1, 10, 50}, {"Win a street race", "Win 10 street races", "Win 50 street races"}, {"First street race won", "10 street races won", "50 street races won"}},
			{"strip", "Drag races", Counts::Times, {1, 25, 100}, {"Win a drag race", "Win 25 drag races", "Win 100 drag races"}, {"First drag race won", "25 drag races won", "100 drag races won"}},
			{"circuit", "Circuit races", Counts::Times, {1, 10, 50}, {"Win a circuit race", "Win 10 circuit races", "Win 50 circuit races"}, {"First circuit race won", "10 circuit races won", "50 circuit races won"}},
			{"quarter", "Quarter mile", Counts::Less, {12, 10.5, 9}, {"Quarter mile in 12 s", "Quarter mile in 10.5 s", "Quarter mile in 9 s"}, {"12 second club", "10.5 second club", "9 second club"}},
			{"lap", "Fastest lap", Counts::Less, {160, 140, 125}, {"Lap in under 2:40", "Lap in under 2:20", "Lap in under 2:05"}, {"Lap under 2:40", "Lap under 2:20", "Lap under 2:05"}},
			{"speed", "Top speed", Counts::More, {180, 210, 240}, {"Drive 180 mph", "Drive 210 mph", "Drive 240 mph"}, {"180 mph club", "210 mph club", "240 mph club"}},
			{"show", "Car shows", Counts::Times, {1, 5, 20}, {"Win a car show", "Win 5 car shows", "Win 20 car shows"}, {"First car show won", "5 car shows won", "20 car shows won"}},
			{"police", "Getaways", Counts::Times, {1, 10, 50}, {"Get away from the police", "Get away 10 times", "Get away 50 times"}, {"First getaway", "10 getaways", "50 getaways"}},
			{"casino", "Casino", Counts::More, {5000, 50000, 500000}, {"Win $5,000 in one go", "Win $50,000 in one go", "Win $500,000 in one go"}, {"$5,000 in one go", "$50,000 in one go", "$500,000 in one go"}}}};
		return All[std::min(size_t(F), All.size() - 1)];
	}
	static bool FeatsGot(const FeatInfo& I, double Best, int Metal) { return Best > 0 && (I.How == Counts::Less ? Best <= I.Need[size_t(Metal)] : Best >= I.Need[size_t(Metal)]); }
	int Feats::Level(Feat F) const { const FeatInfo& I = InfoOf(F); int N = 0; while (N < 3 && FeatsGot(I, Is[size_t(F)].Best, N)) N++; return N; }
	int Feats::Many() const { int N = 0; for (size_t F = 0; F < Is.size(); F++) N += Level(Feat(F)); return N; }
	int Feats::Add(Feat F, double Is_, const std::string& Car, int Today)
	{
		if (F >= Feat::Count || !std::isfinite(Is_) || Is_ <= 0) return 0; One& O = Is[size_t(F)]; const int Was = Level(F); const Counts How = InfoOf(F).How; O.Best = How == Counts::Times ? O.Best + std::floor(Is_) : O.Best <= 0 ? Is_ : How == Counts::Less ? std::min(O.Best, Is_) : std::max(O.Best, Is_);
		const int Now = Level(F); for (int M = Was; M < Now; M++) { O.Car[size_t(M)] = Car; O.Day[size_t(M)] = uint16_t(std::clamp(Today, 0, 65535)); } return Now - Was;
	}
	std::string DayText(int Day) // from days since 1970 to a date, by Howard Hinnant's way of counting from March on
	{
		static constexpr const char* const Months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"}; const int Z = Day + 719468, Era = Z / 146097, Doe = Z - Era * 146097, Yoe = (Doe - Doe / 1460 + Doe / 36524 - Doe / 146096) / 365, Doy = Doe - (365 * Yoe + Yoe / 4 - Yoe / 100), Mp = (5 * Doy + 2) / 153, D = Doy - (153 * Mp + 2) / 5 + 1, M = Mp < 10 ? Mp + 3 : Mp - 9; return std::string(Months[M - 1]) + " " + std::to_string(D) + ", " + std::to_string(Yoe + Era * 400 + (M <= 2 ? 1 : 0));
	}
	std::array<std::string, 2> Feats::Plate(Feat F, int Metal) const
	{
		const FeatInfo& I = InfoOf(F); const One& O = Is[size_t(F)]; const size_t M = size_t(std::clamp(Metal, 0, 2)); if (Metal >= Level(F)) { std::string Now; if (I.How == Counts::Times && Metal > 0 && Metal == Level(F)) Now = std::to_string(int64_t(O.Best)) + " so far"; else if (F == Feat::Quarter && O.Best > 0) { char B[24]; std::snprintf(B, sizeof B, "Best so far %.2f s", O.Best); Now = B; } else if (F == Feat::Lap && O.Best > 0) Now = "Best so far " + LapText(O.Best).substr(0, LapText(O.Best).size() - 1); else if (F == Feat::Speed && O.Best > 0) Now = "Best so far " + std::to_string(int(O.Best)) + " mph"; return {I.Goal[M], Now}; }
		std::string Car; if (const CarSpec* const S = O.Car[M].empty() ? nullptr : FindCar(O.Car[M])) Car = S->Name; const std::string Day = O.Day[M] ? DayText(O.Day[M]) : ""; return {I.Done[M], F == Feat::Casino || Car.empty() ? Day : Day.empty() ? Car : Car + "  " + Day};
	}
	std::string Feats::Text() const
	{
		std::ostringstream S; S.precision(10); for (size_t F = 0; F < Is.size(); F++) if (Is[F].Best > 0) { S << "feat " << InfoOf(Feat(F)).Id << ' ' << Is[F].Best; for (size_t M = 0; M < 3; M++) S << ' ' << (Is[F].Car[M].empty() ? "." : Is[F].Car[M]) << ' ' << Is[F].Day[M]; S << "\n"; } return S.str();
	}
	bool Feats::Read(const std::string& Row)
	{
		std::istringstream In(Row); std::string W, Id; double Best; if (!(In >> W >> Id >> Best) || W != "feat" || !std::isfinite(Best) || Best <= 0) return false;
		for (size_t F = 0; F < Is.size(); F++) if (Id == InfoOf(Feat(F)).Id) { One O; O.Best = Best; for (size_t M = 0; M < 3; M++) { std::string C; int D = 0; if (!(In >> C >> D)) break; if (C != "." && C.size() < 40) O.Car[M] = C; O.Day[M] = uint16_t(std::clamp(D, 0, 65535)); } Is[F] = O; return true; } return false;
	}
	// For friends: only what there is, so that a new player's wall costs next to nothing.
	void Feats::Pack(Packer& P) const { uint64_t Any = 0; for (size_t F = 0; F < Is.size(); F++) if (Is[F].Best > 0) Any |= uint64_t(1) << F; P.Whole(Any, 2); for (size_t F = 0; F < Is.size(); F++) if (Is[F].Best > 0) { const double B = std::min(Is[F].Best, 1e6 * 4); P.Whole(uint64_t(InfoOf(Feat(F)).How == Counts::Less ? std::ceil(B * 1000 - 1e-6) : std::floor(B)), 4); /* rounded so that nobody gets a trophy by it */ for (int M = 0; M < Level(Feat(F)); M++) { P.Text(Is[F].Car[size_t(M)], 40); P.Whole(Is[F].Day[size_t(M)], 2); } } }
	void Feats::Unpack(Reader& R) { *this = Feats(); const uint64_t Any = R.Whole(2); for (size_t F = 0; F < Is.size() && R.bGood; F++) if (Any >> F & 1) { Is[F].Best = double(R.Whole(4)) / (InfoOf(Feat(F)).How == Counts::Less ? 1000 : 1); for (int M = 0; M < Level(Feat(F)) && R.bGood; M++) { Is[F].Car[size_t(M)] = R.Text(40); Is[F].Day[size_t(M)] = uint16_t(R.Whole(2)); } } }
}
