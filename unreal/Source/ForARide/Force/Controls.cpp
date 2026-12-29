#include "Force/Controls.h"
#include <cmath>
#include <sstream>

namespace Ride
{
	static const char* const Names[] = {"Steering", "Gas", "Brake", "Clutch", "Handbrake", "Shift up", "Shift down", "1st gear", "2nd gear", "3rd gear", "4th gear", "5th gear", "6th gear", "7th gear", "Reverse", "Change view", "Back to road", "Lights", "Menu", "Choose", "Go back"};
	static const char* const Keys[] = {"steer", "gas", "brake", "clutch", "hand", "up", "down", "g1", "g2", "g3", "g4", "g5", "g6", "g7", "gr", "view", "reset", "lights", "menu", "ok", "cancel"};
	const char* NameOf(Knob K) { return Names[size_t(K)]; }
	static const GamePart* Find(const std::vector<GamePart>& Parts, const std::string& Id) { for (const GamePart& P : Parts) if (P.Id == Id) return &P; return nullptr; }

	WheelControls WheelControls::Usual(const GamePart& W)
	{
		WheelControls C; const auto Axis = [&](Knob K, int I, double Rest, double Full) { C.Map[size_t(K)] = Bind{W.Id, true, I, Rest, Full}; }; const auto Button = [&](Knob K, int I) { C.Map[size_t(K)] = Bind{W.Id, false, I, 0, 1}; }; Axis(Knob::Steer, 0, 0, 1); if (W.Id.rfind("046d:", 0) != 0) return C;
		// Logitech, as its own Windows driver lays them out: gas on Y, brake on Rz, clutch on the first slider, all resting at the top end. With another driver they are found by asking.
		Axis(Knob::Gas, 1, 1, -1); Axis(Knob::Brake, 5, 1, -1); Axis(Knob::Clutch, 6, 1, -1); Button(Knob::Up, 4); Button(Knob::Down, 5); Button(Knob::Accept, 0);
		const std::string P = W.Id.substr(5, 4); if (P == "c24f" || P == "c266" || P == "c267" || P == "c29b" || P == "c299") { Button(Knob::Cancel, 2); Button(Knob::Camera, 3); Button(Knob::Reset, 8); Button(Knob::Menu, 9); Button(Knob::Lights, 10); for (int I = 0; I < 6; I++) Button(Knob(int(Knob::First) + I), 12 + I); Button(Knob::Back, 18); }
		else { Button(Knob::Cancel, 1); Button(Knob::Camera, 3); Button(Knob::Menu, 6); Button(Knob::Reset, 7); }
		return C;
	}

	double WheelControls::Pressed(Knob K, const std::vector<GamePart>& Parts) const
	{
		const auto& B = Map[size_t(K)]; const GamePart* P = B ? Find(Parts, B->Id) : nullptr; if (!P) return 0;
		if (!B->bAxis) return B->I < 128 && P->Buttons[size_t(B->I)] ? 1 : 0;
		const double Way = B->Full - B->Rest; return B->I < 8 && std::abs(Way) > .01 ? (double(P->Axes[size_t(B->I)]) - B->Rest) / Way : 0;
	}

	WheelHands WheelControls::Read(const std::vector<GamePart>& Parts, const WheelTaste& T, bool bMenu)
	{
		WheelHands H; const auto& S = Map[size_t(Knob::Steer)]; const GamePart* Rim_ = S ? Find(Parts, S->Id) : nullptr; H.bHere = Rim_ != nullptr; if (!H.bHere) return H;
		H.Turn = Clamp(Pressed(Knob::Steer, Parts), -1, 1) * T.Span / 2; const double Turn = H.Turn / (T.Turns / 2), M = std::abs(Turn); H.Drive.Steer = M <= T.Dead ? 0 : Sign(Turn) * std::pow(std::min(1.0, (M - T.Dead) / (1 - T.Dead)), T.Curve);
		const auto Pedal = [&](Knob K, double Dead, double Full, double Curve) { return std::pow(Clamp((Clamp(Pressed(K, Parts), 0, 1) - Dead) / std::max(.05, Full - Dead), 0, 1), Curve); };
		H.Drive.Throttle = Pedal(Knob::Gas, GasDead, 1, 1); H.Drive.Brake = Pedal(Knob::Brake, BrakeDead, BrakeFull, BrakeCurve); const double Pull = Pedal(Knob::Hand, HandDead, 1, 1); if (Map[size_t(Knob::Hand)]) { H.Drive.bHandbrake = Pull > .35; if (Map[size_t(Knob::Hand)]->bAxis) H.Drive.Pull = Pull; }
		const double Foot = Clamp(Pressed(Knob::Clutch, Parts), 0, 1); H.Drive.Clutch = Smooth(0, 1, (Foot - (Bite - .15)) / .3); H.Drive.Wheel = RealWheel{T.Help, T.Catch, T.Traction, T.AntiLock, false, false};
		int Gate = 0; for (size_t K = size_t(Knob::Up); K < size_t(Knob::Count); K++) { const bool bOn = Pressed(Knob(K), Parts) > .5, bJust = bOn && !Was[K]; Was[K] = bOn; if (K >= size_t(Knob::First) && K <= size_t(Knob::Back)) { if (bOn) { bGated = true; Gate = K == size_t(Knob::Back) ? -1 : int(K) - int(Knob::First) + 1; } continue; } if (!bJust) continue; const bool bDriving = K < size_t(Knob::Menu); if (bDriving && bMenu) continue; if (Knob(K) == Knob::Up || Knob(K) == Knob::Down) bGated = false; H.Pressed.push_back(Knob(K)); }
		if (bGated) H.Drive.Gate = Gate; // an H-shifter: 0 between gears, until a paddle is pulled again
		H.Cross = Rim_->Hat; return H;
	}

	std::string WheelControls::Write() const
	{
		std::ostringstream O; O.precision(6); for (size_t K = 0; K < size_t(Knob::Count); K++) if (const auto& B = Map[K]) O << Keys[K] << ' ' << B->Id << ' ' << (B->bAxis ? "axis" : "button") << ' ' << B->I << ' ' << B->Rest << ' ' << B->Full << '\n'; return O.str();
	}
	bool WheelControls::From(const std::string& Text)
	{
		std::istringstream In(Text); std::string Line; decltype(Map) New; int N = 0; while (std::getline(In, Line)) { std::istringstream L(Line); std::string Key, Kind; Bind B; if (!(L >> Key >> B.Id >> Kind >> B.I >> B.Rest >> B.Full) || B.I < 0 || B.I >= (Kind == "axis" ? 8 : 128) || !std::isfinite(B.Rest) || !std::isfinite(B.Full)) continue; B.bAxis = Kind == "axis"; for (size_t K = 0; K < size_t(Knob::Count); K++) if (Key == Keys[K]) { New[K] = B; N++; } } if (N) Map = New; return N > 0;
	}

	void WheelControls::Ask(Knob K, const std::vector<GamePart>& Parts) { Wanted = K; Before = Parts; Best = {}; }
	bool WheelControls::Watch(const std::vector<GamePart>& Parts)
	{
		if (!Wanted) return false;
		const Knob K = *Wanted; const bool bTurn = K == Knob::Steer, bPedal = K >= Knob::Gas && K <= Knob::Hand; const auto Done = [&](Bind B) { Map[size_t(K)] = std::move(B); Wanted.reset(); return true; };
		for (const GamePart& P : Parts)
		{
			GamePart* From = nullptr; for (GamePart& B : Before) if (B.Id == P.Id) From = &B; if (!From) { Before.push_back(P); continue; }
			if (!bTurn) for (size_t I = 0; I < 128; I++) { if (!P.Buttons[I]) From->Buttons[I] = false; else if (!From->Buttons[I]) return Done({P.Id, false, int(I), 0, 1}); }
			if (!bTurn && !bPedal) continue;
			for (int I = 0; I < 8; I++)
			{
				const double V = double(P.Axes[size_t(I)]); float& Was_ = From->Axes[size_t(I)]; if (Was_ == 0 && !bTurn && V != 0) { Was_ = float(V); continue; } // until it first moves a pedal reports the middle of its travel; its first real value is about where it rests
				const double Rest = double(Was_), Far = std::abs(V - Rest); if (bTurn) { if (Far > .12 && std::abs(V) > .12) return Done({P.Id, true, I, 0, V < 0 ? -1.0 : 1.0}); continue; }
				if (const auto& S = Map[size_t(Knob::Steer)]; S && S->Id == P.Id && S->I == I) continue; // hands move the wheel while the foot looks for its pedal
				const bool bSame = Best.Id == P.Id && Best.I == I; if (Far > .25 && (Best.Id.empty() || bSame || Far > Best.Far + .3)) { if (!bSame) { Best = {}; Best.Id = P.Id; Best.I = I; Best.Rest = Rest; } if (Far > Best.Far) { Best.Far = Far; Best.Full = V; } }
			}
		}
		// Done once it has come back to where it started and stays there: that is its real resting place.
		if (const GamePart* P = Best.Id.empty() ? nullptr : Find(Parts, Best.Id)) { const double V = double(P->Axes[size_t(Best.I)]); Best.Still = std::abs(V - Best.Last) < .003 ? Best.Still + 1 : 0; Best.Last = V; if (Best.Far > .5 && std::abs(V - Best.Rest) < Best.Far * .3 && Best.Still > 6) return Done({Best.Id, true, Best.I, V, Best.Full}); }
		return false;
	}
}
