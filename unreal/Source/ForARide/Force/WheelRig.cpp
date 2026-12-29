#include "Force/WheelRig.h"
#include <cmath>
#include <cstdio>
#include <sstream>

namespace Ride
{
	const std::vector<WheelRow>& WheelRows()
	{
		using T = WheelTaste; static const std::vector<WheelRow> R = {
			{"nm", "Strength", "The strongest force you will feel. A sporty road car is about 8, a race car 12 or more", &T::Nm, .5, 25, .5, " N·m"},
			{"most", "Your wheel's strongest force", "What the maker says your wheel base can do. It makes the strength above true", &T::Most, 1, 32, .5, " N·m"},
			{"align", "Tire force", "The weight of the steering: what the front tires really do", &T::Align, 0, 2, .05, "%"},
			{"road", "Road feel", "The grain of the asphalt, bumps, dirt and gravel", &T::Road, 0, 2, .05, "%"},
			{"slip", "Sliding and brakes", "Front tires scrubbing, and the pulse of the anti-lock brakes", &T::Slip, 0, 2, .05, "%"},
			{"kick", "Crashes and gears", "Hits, landings and gears going in", &T::Kick, 0, 2, .05, "%"},
			{"park", "Weight standing still", "How heavy the wheel is to turn when the car is parked", &T::Park, 0, 2, .05, "%"},
			{"engine", "Engine", "The engine's shake through the steering", &T::Engine, 0, 1.5, .05, "%"},
			{"damp", "Damping", "Slows quick turns. More is calmer, less is livelier", &T::Damp, 0, 1, .05, "%"},
			{"rub", "Friction", "A steady drag, as in a real steering rack", &T::Rub, 0, 1, .05, "%"},
			{"smooth", "Smoothing", "Rounds everything off. Leave it low on a direct-drive wheel", &T::Smooth, 0, .9, .05, "%"},
			{"least", "Smallest force", "Raise it if the middle feels dead. Zero on a direct-drive wheel", &T::Least, 0, .3, .01, " N·m"},
			{"quick", "Quick answer", "Works out ahead how the tires answer your hands, so nothing feels late", &T::Quick, 0, 1, .1, "%"},
			{"turns", "Rotation in the car", "How far the wheel turns from end to end. Below your wheel's own, the game makes the stops", &T::Turns, 180, 1080, 10, "°"},
			{"span", "Rotation of your wheel", "What is set in the wheel's own software. Both have to agree", &T::Span, 180, 2520, 10, "°"},
			{"curve", "Softness in the middle", "100% is true to life", &T::Curve, 1, 2.5, .05, "%"},
			{"catch", "Help catching slides", "0% is true to life", &T::Catch, 0, 1, .05, "%"},
			{"traction", "Traction control", "0% is off", &T::Traction, 0, 1, .1, "%"},
			{"antilock", "Anti-lock brakes", "0% is off", &T::AntiLock, 0, 1, .1, "%"},
		}; return R;
	}
	void TurnRow(WheelTaste& T, size_t Row, int By) { const WheelRow& R = WheelRows()[Row]; double& X = T.*R.To; X = Clamp(std::round((X + By * R.Step) / R.Step) * R.Step, R.Low, R.High); if (R.To == &WheelTaste::Nm || R.To == &WheelTaste::Most) T.Nm = std::min(T.Nm, T.Most); }
	std::string RowText(const WheelTaste& T, size_t Row) { const WheelRow& R = WheelRows()[Row]; const double X = T.*R.To; char B[40]; if (R.Unit[0] == '%') std::snprintf(B, sizeof B, "%.0f%%", X * 100); else std::snprintf(B, sizeof B, R.Step < .1 ? "%.2f%s" : R.Step < 1 ? "%.1f%s" : "%.0f%s", X, R.Unit); return B; }

	// What setting up asks for, in this order. Whoever has no clutch skips it.
	static constexpr Knob Asked[] = {Knob::Steer, Knob::Gas, Knob::Brake, Knob::Clutch, Knob::Up, Knob::Down, Knob::Hand, Knob::Accept, Knob::Cancel, Knob::Menu, Knob::Camera, Knob::Reset};

	void WheelRig::Open(const std::string& Kept)
	{
		std::istringstream In(Kept); std::string Line, Binds; WheelTaste New; while (std::getline(In, Line)) { std::istringstream L(Line); std::string Key; L >> Key; if (Key == "wheel") { L >> Mine; continue; } if (Key == "checked") { int Turned = 0; double Lag = 0; std::string Id; if (L >> Id >> Turned >> Lag && Id == Mine && std::isfinite(Lag)) { bKnown = true; bKeptTurned = Turned != 0; KeptLag = Lag; } continue; } bool bRow = false; double X; for (const WheelRow& R : WheelRows()) if (Key == R.Key) { bRow = true; if (L >> X && std::isfinite(X)) New.*R.To = Clamp(X, R.Low, R.High); } if (!bRow) Binds += Line + "\n"; }
		if (!Mine.empty()) { Taste = New; Taste.Nm = std::min(Taste.Nm, Taste.Most); Controls.From(Binds); if (bKnown) Loop.Known(Mine, bKeptTurned, KeptLag); }
		Loop.Start();
	}
	std::string WheelRig::Text() const
	{
		if (Mine.empty()) return "";
		std::ostringstream O; O.precision(6); O << "wheel " << Mine << '\n'; if (bKnown) O << "checked " << Mine << ' ' << bKeptTurned << ' ' << KeptLag << '\n'; for (const WheelRow& R : WheelRows()) O << R.Key << ' ' << Taste.*R.To << '\n'; O << Controls.Write(); return O.str();
	}

	void WheelRig::Take(const std::vector<GamePart>& Parts, const WheelNews& Now, bool bMenu, bool bOtherHands)
	{
		Last = Parts; News = Now;
		if (Now.bWheel && Now.Id != Mine) // another wheel than last time: sliders and buttons that suit it
		{
			Mine = Now.Id; bKnown = false; Taste = TasteFor(BaseOf(Now.Name, Now.Id)); for (const GamePart& P : Parts) if (P.Id == Mine) Controls = WheelControls::Usual(P); bChanged = true; if (!Controls.Ready() && Step < 0) Learn();
		}
		if (Now.bWheel && Now.bSure && !Now.bChecking && Now.Id == Mine && (!bKnown || bKeptTurned != Now.bTurned || std::abs(KeptLag - Now.Lag) > .002)) { bKnown = true; bKeptTurned = Now.bTurned; KeptLag = Now.Lag; bChanged = true; }
		if (Step >= 0) { if (Controls.Watch(Parts)) { bChanged = true; Skip(); } Hands = {}; Hands.bHere = Now.bWheel; return; } // while it is set up, pedals and buttons do nothing else
		Hands = Controls.Read(Parts, Taste, bMenu); Hands.bHere = Hands.bHere && Controls.Ready();
		if (bOtherHands) { bDrives = false; LastTurn = Hands.Turn; } else if (Hands.bHere && (std::abs(Hands.Turn - LastTurn) > 4 || Hands.Drive.Throttle > .1 || Hands.Drive.Brake > .1)) { bDrives = true; LastTurn = Hands.Turn; }
		if (!Hands.bHere) bDrives = false;
	}

	void WheelRig::Send(const CarPhysics& Car, bool bOn) { Loop.Hear(Beats, Feeling.Wants(Car, Taste), Taste, bOn && bDrives && !bSkip, Controls.Map[size_t(Knob::Steer)]); Beats.clear(); bSkip = false; if (!bOn) Feeling.Calm(); }
	void WheelRig::Learn() { Step = 0; Controls.Ask(Asked[0], Last); }
	void WheelRig::Skip() { if (Step < 0) return; if (++Step >= int(std::size(Asked))) { EndLearning(); return; } Controls.Ask(Asked[Step], Last); }

	std::string WheelRig::Prompt() const
	{
		if (Step < 0) return "";
		switch (Asked[Step]) { case Knob::Steer: return "Turn the wheel to the right"; case Knob::Gas: return "Press the gas all the way down, then let go"; case Knob::Brake: return "Press the brake all the way down, then let go"; case Knob::Clutch: return "Press the clutch all the way down, then let go"; case Knob::Hand: return "Pull the handbrake all the way, then let go"; case Knob::Up: return "Pull the paddle that shifts up"; case Knob::Down: return "Pull the paddle that shifts down"; default: return std::string("Press the button for: ") + NameOf(Asked[Step]); }
	}
	std::string WheelRig::Status() const
	{
		if (!News.bWheel) return News.Trouble.empty() ? "Looking for your wheel" : News.Trouble;
		if (!Controls.Ready()) return News.Name + ": press Enter on the first row to set it up";
		char B[80]; std::snprintf(B, sizeof B, ": connected, %.0f forces a second", News.Rate); std::string S = News.Name + (News.bChecking ? ": finding out which way it pushes" : B); if (News.Clipped > .25) S += ". It is at its limit often: lower Strength"; return S;
	}
}
