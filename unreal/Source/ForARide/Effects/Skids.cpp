#include "Skids.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	double Skids::Random() { Seed = Seed * 1664525u + 1013904223u; return Seed / 4294967296.; }
	double Skids::Rubber(double Slide, double Load, double Wet) { return std::min(.98, std::max(0., Slide - .1) * 1.3 * std::pow(Clamp(Load, .05, 2), .7)) * (1 - .93 * Smooth(.12, .85, Wet)); } // water between them keeps the rubber on the tyre
	void Skids::Clear() { for (Block& B : All) { B.bNew = B.bNew || !B.Pieces.empty(); B.Pieces.clear(); B.Age = 0; } Now = 0; }
	void Skids::Step(double Dt) { for (Block& B : All) if (!B.Pieces.empty()) B.Age += Dt; }
	double Skids::Shows(int C) const
	{
		const Block& B = All[size_t(C)]; if (B.Pieces.empty()) return 0; const double Old = .25 + .75 * std::exp(-std::max(0., B.Age - 180) / 1500); return (Now + 1) % Chunks == C ? Old * Clamp((1 - double(All[size_t(Now)].Pieces.size()) / Chunk) * 1.6, 0, 1) : Old; // three minutes as laid, then over half an hour down to a stain
	}
	void Skids::Add(Trail& T, const SkidEdge& To)
	{
		if (All[size_t(Now)].Pieces.size() >= size_t(Chunk)) { Now = (Now + 1) % Chunks; All[size_t(Now)].Pieces.clear(); } Block& B = All[size_t(Now)]; if (B.Pieces.empty()) { B.Pieces.reserve(size_t(Chunk)); B.Nr = ++Count; } B.Age = 0; B.bNew = true; T.Piece = Now * Chunk + int(B.Pieces.size()); T.Nr = B.Nr; B.Pieces.push_back({T.Last, To}); T.Last = To;
	}
	void Skids::Lay(Trail& T, const TyreSpot& S, double Wet, const Paved& IsPaved)
	{
		const auto End = [&] { if (T.bOn && T.Last.Dark > .01) { SkidEdge E = T.Last; const Vec C = T.Last.Middle(), To = S.At + S.Normal * Lift; const double Far = (To - C).Length(); Vec Go = S.Vel; Go.Y = 0; Go = Far > .05 && Far < 1.2 ? To - C : Go.Length() > .5 ? Go.Unit() * .22 : Vec{}; if (Go.Length() > .02) { E.L += Go; E.R += Go; E.Along += Go.Length(); E.Dark = 0; Add(T, E); } } T.bOn = false; T.Piece = -1; };
		const double Dark = S.bOn && S.bPaved && S.Slide > .12 ? Rubber(S.Slide, S.Load, Wet) : 0; if (Dark < .015) { End(); return; }
		const Vec At = S.At + S.Normal * Lift; double Far = 0; if (T.bOn) { Far = (At - T.Last.Middle()).Length(); if (Far < .16) return; if (Far > 4.5) { T.bOn = false; T.Piece = -1; } } // put down somewhere else
		// Across the way it moves: a rolling or spinning tyre leaves its width, one going sideways the length of its footprint as well.
		Vec Go = T.bOn ? At - T.Last.Middle() : S.Vel; Go = Go - S.Normal * Go.Dot(S.Normal); if (Go.Length() < .1) Go = S.Ahead; Go = Go.Unit(); SkidEdge E; E.Aside = std::min(1., std::abs(Go.Dot(S.Across))); E.Half = S.Half * std::sqrt(1 - E.Aside * E.Aside) + .1 * E.Aside; const Vec Side = Go.Cross(S.Normal).Unit() * E.Half; E.L = At - Side; E.R = At + Side;
		if (!IsPaved(E.L.X, E.L.Z) || !IsPaved(E.R.X, E.R.Z)) { End(); return; }
		E.Lean = Clamp(S.Vel.Dot(S.Across) * .22, -1, 1) * std::min(1., S.Load); if (!T.bOn) { E.Along = Random() * 900; E.Dark = 0; T.bOn = true; T.Last = E; T.Piece = -1; return; } // it slides towards that shoulder, and that one presses hardest
		E.Along = T.Last.Along + Far; E.Dark = T.Last.Dark + (Dark - T.Last.Dark) * std::min(1., Far / .35);
		// Drawn out, as long as that changes nothing one could see.
		if (Block& B = All[size_t(std::max(0, T.Piece) / Chunk)]; T.Piece >= 0 && B.Nr == T.Nr) { SkidPiece& P = B.Pieces[size_t(T.Piece % Chunk)]; const Vec A = P.A.Middle(), M = T.Last.Middle(), D = At - A; const double Long = D.Length(), K = Clamp((M - A).Dot(D) / std::max(1e-6, Long * Long), 0, 1); if (Long < Longest && (A + D * K - M).Length() < .012 && std::abs(Mix(P.A.Dark, E.Dark, K) - T.Last.Dark) < .03 && std::abs(Mix(P.A.Half, E.Half, K) - T.Last.Half) < .01) { P.B = T.Last = E; B.bNew = true; return; } }
		Add(T, E);
	}
}
