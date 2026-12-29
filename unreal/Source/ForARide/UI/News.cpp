#include "UI/News.h"
#include <algorithm>
#include <cmath>
#include <sstream>

namespace Ride
{
	std::vector<Update> ReadNews(const std::string& File) // "# id" begins an update, "* heading" a thing in it, and the lines after that are what it says
	{
		std::vector<Update> All; std::istringstream S(File); for (std::string L; std::getline(S, L);) { while (!L.empty() && (L.back() == '\r' || L.back() == ' ')) L.pop_back(); if (L.starts_with("# ")) All.push_back({L.substr(2), {}}); else if (All.empty() || L.empty()) continue; else if (L.starts_with("* ")) All.back().Items.push_back({L.substr(2), ""}); else if (!All.back().Items.empty()) { std::string& T = All.back().Items.back().second; T += (T.empty() ? "" : " ") + L; } } return All;
	}
	void NewsView::Open(const std::vector<Update>& All, const std::string& Read, bool bPlayed)
	{
		Items.clear(); From = 0; bOpen = false; if (!bPlayed || All.empty()) return; size_t Upto = std::min<size_t>(All.size(), 3); for (size_t K = 0; K < All.size(); K++) if (All[K].Id == Read) Upto = K; for (size_t K = 0; K < Upto; K++) Items.insert(Items.end(), All[K].Items.begin(), All[K].Items.end()); bOpen = !Items.empty();
	}
	void NewsView::Page(int By) { const int N = int(Items.size()); if (By > 0) { if (From + Fits < N) From += Fits; else bOpen = false; } else From = std::max(0, From - Fits); }
	void NewsView::Draw(Sheet& S, bool bPad, double Dt)
	{
		Shown += ((bOpen ? 1 : 0) - Shown) * (1 - std::exp(-Dt * 11)); if (Shown < .01) return; const double U = S.High / 100, W = std::min(74 * U, S.Wide - 8 * U), Rise = (1 - Shown) * 3 * U, X = (S.Wide - W) / 2, Room = W - 9 * U; const Ink White{1, 1, 1, 1}, Deep{.028, .032, .040, .97}, Orange{1, .36, .10, 1}; S.Fade = Shown; S.Shade(0, 0, S.Wide, S.High, Ink{0, 0, 0, .62}, Ink{0, 0, 0, .62}, Ink{0, 0, 0, .74}, Ink{0, 0, 0, .74});
		const auto Lines = [&](const std::string& T, double Size) { std::vector<std::string> L; std::string One; std::istringstream Q(T); for (std::string Word; Q >> Word;) { const std::string More = One.empty() ? Word : One + " " + Word; if (!One.empty() && Sheet::Width(Face::Plain, Size, More) > Room) { L.push_back(One); One = Word; } else One = More; } if (!One.empty()) L.push_back(One); return L; };
		struct Part { std::string Head; std::vector<std::string> Say; }; std::vector<Part> Now; double High = 0; const double Most = S.High - 34 * U; for (size_t K = size_t(From); K < Items.size(); K++) { Part P{Items[K].first, Lines(Items[K].second, 2.2 * U)}; const double H = 4.2 * U + double(P.Say.size()) * 3.05 * U + 2.4 * U; if (!Now.empty() && High + H > Most) break; High += H; Now.push_back(std::move(P)); } Fits = std::max(1, int(Now.size()));
		const double H = High + 21 * U, Y0 = (S.High - H) / 2 + Rise; S.Box(X, Y0, W, H, Deep, 1.2 * U); S.Box(X + 4.5 * U, Y0 + 9.6 * U, 6 * U, .45 * U, Orange); S.Text(Face::Strong, X + 4.5 * U, Y0 + 7.6 * U, 5 * U, "What's new", White); double Y = Y0 + 14.6 * U;
		for (const Part& P : Now) { S.Text(Face::Strong, X + 4.5 * U, Y, 2.9 * U, P.Head, White); Y += 3.5 * U; for (const std::string& L : P.Say) { S.Text(Face::Plain, X + 4.5 * U, Y, 2.2 * U, L, White.Faded(.74)); Y += 3.05 * U; } Y += 3.1 * U; }
		const bool bMore = From + int(Now.size()) < int(Items.size()); const std::string Go = bMore ? "Next" : "Drive", Key = bPad ? "A" : "Enter"; const double Bw = Sheet::Width(Face::Strong, 2.5 * U, Go) + 6 * U, By = Y0 + H - 6.6 * U; S.Box(X + W - 4.5 * U - Bw, By, Bw, 4.2 * U, Orange, .7 * U); S.Text(Face::Strong, X + W - 4.5 * U - Bw / 2, By + 3 * U, 2.5 * U, Go, White, .5); S.Text(Face::Plain, X + W - 6 * U - Bw, By + 2.9 * U, 1.9 * U, Key, White.Faded(.5), 1); if (Items.size() > Now.size()) S.Text(Face::Plain, X + 4.5 * U, By + 2.9 * U, 1.9 * U, std::to_string(From + 1) + " to " + std::to_string(From + int(Now.size())) + " of " + std::to_string(Items.size()), White.Faded(.5)); S.Fade = 1;
	}
}
