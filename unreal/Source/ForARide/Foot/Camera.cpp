#include "Foot/Camera.h"
#include <cmath>
#include <cstdio>

namespace Ride
{
	static double Eased(double T) { T = Clamp(T, 0, 1); return T * T * (3 - 2 * T); }
	Vec WayOf(double Yaw, double Pitch) { const double C = std::cos(Pitch); return {-std::sin(Yaw) * C, std::sin(Pitch), -std::cos(Yaw) * C}; }

	double FieldOfView(double Mm, double Focus) { const double D = std::max(Focus * 1000, Mm * 4), Behind = Mm * D / (D - Mm); return 2 * std::atan(18 / Behind) * 180 / Pi; } // the lens stands further from the film the closer it is focused
	Depth SharpFrom(double Mm, double F, double Focus, double Crop)
	{
		const double Real = Mm / Crop, C = .03 / Crop, H = Real * Real / (F * C) + Real, S = Focus * 1000, Low = S * (H - Real) / (H + S - 2 * Real), High = S * (H - Real) / (H - S); return {Low / 1000, S >= H ? -1 : High / 1000}; // a point may smear over .03 mm of film before an eye sees it
	}
	const std::vector<PhotoLook>& Looks()
	{
		static const std::vector<PhotoLook> L = {{"As it is", 1, 1, 0, 0, 0, 0, 0, 0}, {"Vivid", 1.18, 1.08, .04, 0, 0, 0, .1, 0}, {"Film", .92, .97, .08, .02, .03, .05, .22, .28}, {"Golden", 1.04, 1, .22, .02, .02, .02, .15, .08}, {"Cold morning", .84, 1.04, -.2, 0, .02, .02, .2, .05}, {"Midnight", .72, 1.14, -.12, -.03, -.02, 0, .38, .15}, {"Faded", .78, .88, .05, .03, .06, .1, .12, .2}, {"Black and white", 0, 1.12, 0, 0, 0, 0, .22, .25}}; return L;
	}
	const std::vector<PhotoShape>& Shapes() { static const std::vector<PhotoShape> S = {{"Whole screen", 0}, {"16:9", 16 / 9.}, {"3:2", 1.5}, {"4:3", 4 / 3.}, {"Square", 1}, {"4:5 upright", .8}, {"9:16 upright", 9 / 16.}, {"Cinema", 2.39}, {"3:4 upright", .75}}; return S; }
	std::string PictureName(const std::string& When, const std::string& Car, const std::string& Place, int Nr) { std::string N = "For a Ride " + When + " " + Car + (Place.empty() ? "" : " " + Place) + (Nr > 1 ? " " + std::to_string(Nr) : ""), O; for (const char C : N) O += uint8_t(C) < 32 || std::string("<>:\"/\\|?*").find(C) != std::string::npos ? '-' : C; while (!O.empty() && (O.back() == '.' || O.back() == ' ')) O.pop_back(); return O; }

	double Ahead(const RideMap& Map, const Vec& From, const Vec& Dir, const std::vector<CarShape>& Cars, const std::vector<Vec>& Faces, double Far)
	{
		double Best = Far; const auto Take = [&](double T) { if (T > .12 && T < Best) Best = T; };
		for (const CarShape& C : Cars) // its outline as a wall from the ground to the roof, and the roof
		{
			const Vec D = From - C.Pos, Up = C.Right.Cross(C.Fwd); const double X = D.Dot(C.Right), Y = D.Dot(Up), Z = -D.Dot(C.Fwd), Wx = Dir.Dot(C.Right), Wy = Dir.Dot(Up), Wz = -Dir.Dot(C.Fwd); if (D.Dot(D) > (Far + 6) * (Far + 6)) continue;
			for (size_t I = 0, J = C.Hull.size() - 1; I < C.Hull.size(); J = I++) { const double Ex = C.Hull[I][0] - C.Hull[J][0], Ez = C.Hull[I][1] - C.Hull[J][1], Det = Wx * Ez - Wz * Ex; if (std::abs(Det) < 1e-9) continue; const double Px = C.Hull[J][0] - X, Pz = C.Hull[J][1] - Z, T = (Px * Ez - Pz * Ex) / Det, U = (Px * Wz - Pz * Wx) / Det; if (T > 0 && U >= 0 && U <= 1) if (const double H = Y + Wy * T; H > C.Low && H < C.Top) Take(T); }
			if (Wy < -1e-6 && Y > C.Top) { const double T = (C.Top - Y) / Wy, Hx = X + Wx * T, Hz = Z + Wz * T; bool bIn = false; for (size_t I = 0, J = C.Hull.size() - 1; I < C.Hull.size(); J = I++) if ((C.Hull[I][1] > Hz) != (C.Hull[J][1] > Hz) && Hx < (C.Hull[J][0] - C.Hull[I][0]) * (Hz - C.Hull[I][1]) / (C.Hull[J][1] - C.Hull[I][1]) + C.Hull[I][0]) bIn = !bIn; if (bIn) Take(T); }
		}
		for (const Vec& P : Faces) { const Vec D = P - From; const double T = D.Dot(Dir); if (T > .2 && (D - Dir * T).Length() < .16 + T * .02) Take(T); } // people come first, a little off the middle too
		double Last = 0; for (double T = .3; T < Best; T = T * 1.12 + .1) { const Vec P = From + Dir * T; if (P.Y < Map.Sample(P.X, P.Z, P.Y).Height) { double A = Last, B = T; for (int I = 0; I < 12; I++) { const double M = (A + B) / 2; const Vec Q = From + Dir * M; (Q.Y < Map.Sample(Q.X, Q.Z, Q.Y).Height ? B : A) = M; } Take(B); break; } Last = T; }
		return Best;
	}

	void HandShake::Update(double Dt, double Much)
	{
		const auto Luck = [this] { Seed ^= Seed << 13; Seed ^= Seed >> 17; Seed ^= Seed << 5; return double(Seed) / 2147483648.0 - 1; }; const double Push = Much * std::sqrt(Dt) * .055; // a slow drift that pulls back to where the hands mean to hold it, in radians
		Vx += Luck() * Push - (Vx * 5 + X * 22) * Dt; Vy += Luck() * Push - (Vy * 5 + Y * 22) * Dt; X += Vx * Dt; Y += Vy * Dt;
	}

	// ---- The phone
	const std::vector<double>& Phone::Lenses() { static const std::vector<double> L = {13, 24, 48, 120}; return L; } // .5, 1, 2 and 5 times
	std::string Phone::LensName() const { static const char* const N[] = {"0.5x", "1x", "2x", "5x"}; return bSelfie ? "Selfie" : N[Nr]; }
	bool Phone::Step(const PhoneInput& In, const Walker& Who, double Sharp, double Dt)
	{
		Time += Dt; if (In.bShow) bWanted = !bWanted; if (!Who.HandsFree() || Who.Speed > 3) { bWanted = bWanted && Who.HandsFree() && Who.Speed <= 3; if (!Who.HandsFree()) Left = 0; } // nobody runs or falls with it in front of the face
		const double Was = Raised; Raised = Clamp(Raised + (bWanted ? 1 : -1) * Dt / (bWanted ? .55 : .4), 0, 1); if (Raised <= 0 && Was > 0) { bSelfie = bPaged = false; Turned = 0; Left = 0; }
		Blink = std::max(0.0, Blink - Dt / .22); Near += ((In.bClose && Up() ? bPaged ? .46 : 1 : bPaged && Up() ? .2 : 0) - Near) * (1 - std::exp(-Dt * 9)); if (Near < .001) Near = 0;
		if (!Up()) return false;
		if (In.bPage && !(Left > 0)) { bPaged = !bPaged; if (bPaged) bSelfie = false; } if (bPaged) { Turned = Clamp(Turned - Dt / .5, 0, 1); Tilted = Clamp(Tilted - Dt / .28, 0, 1); if (In.bLight) bLight = !bLight; return false; } // something to read: upright and a little closer, and no camera
		if (In.bFlip && !(Left > 0)) bSelfie = !bSelfie;
		Turned = Clamp(Turned + (bSelfie ? 1 : -1) * Dt / .5, 0, 1);
		if (In.Zoom) Nr = std::clamp(Nr + In.Zoom, 0, int(Lenses().size()) - 1);
		if (In.Look) Look = (Look + In.Look + int(Looks().size())) % int(Looks().size());
		if (In.bTimer) bTimer = !bTimer;
		if (In.bAcross) bSide = !bSide;
		if (In.bLight) bLight = !bLight;
		Tilted = Clamp(Tilted + (bSide ? 1 : -1) * Dt / .28, 0, 1);
		Mm += ((bSelfie ? 23 : Lenses()[size_t(Nr)]) - Mm) * (1 - std::exp(-Dt * 11)); const double Want = bSelfie ? .62 : Clamp(Sharp, .12, 80); Focus = 1 / (1 / Focus + (1 / Want - 1 / Focus) * (1 - std::exp(-Dt * 7))); // lenses move evenly in one over the distance
		Shake.Update(Dt, (.5 + Who.Speed * .9) * (Mm > 100 ? .55 : 1)); // the long lens steadies itself more
		if (Left > 0) { const double Before = Left; Left -= Dt; if (Left > 0) { if (std::ceil(Left) != std::ceil(Before)) bTickHeard = true; return false; } Left = 0; }
		else { if (!In.bShoot || Blink > .5 || (Turned > 0 && Turned < 1)) return false; if (bTimer) { Left = 3; bTickHeard = true; return false; } }
		Blink = 1; bShutterHeard = true; Taken++; return true;
	}
	// Held up in the right hand a little below the eyes; for a picture of oneself at arm's length, higher, looking back and slightly down.
	PhonePose Phone::Pose() const
	{
		const double Up_ = Eased(Raised), S = Eased(Turned), Swing = std::sin(Pi * S); PhonePose P; const Vec Rest{.26, -.62, .24}, Hold{Mix(.05, 0, std::max(Near, Eased(Tilted))), Mix(-.045, 0, Near), Mix(.36, .17, Near)}, Self{.15, -.08, .38}; /* as far as an arm really reaches with the phone in the hand */ const Vec H = Hold + (Self - Hold) * S; P.At = Rest + (H - Rest) * Up_; P.At.X += .07 * Swing; P.At.Y -= .05 * Swing;
		const double Tip = Mix(-1.2, Mix(-.1, .16, S), Up_) * (1 - Near); P.Right = {1, 0, 0}; P.Up = {0, std::cos(Tip), std::sin(Tip)}; P.Out = {0, std::sin(Tip), -std::cos(Tip)}; const double Roll = Mix(.5, 0, Up_) + .3 * Swing + Eased(Tilted) * Up_ * Pi / 2; const Vec R = P.Right, U = P.Up; P.Right = R * std::cos(Roll) + U * std::sin(Roll); P.Up = U * std::cos(Roll) - R * std::sin(Roll); P.Lit = Clamp((Raised - .25) * 3, 0, 1); return P;
	}
	Shot Phone::Picture(const Walker& Who) const
	{
		const Gaze G = Who.Eyes(.35); const Vec Fwd = WayOf(G.Yaw, G.Pitch), Right{std::cos(G.Yaw), 0, -std::sin(G.Yaw)}, Up = Right.Cross(Fwd); const PhonePose P = Pose(); Shot S; const Vec Lens = Turned > .5 ? Vec{.13, .06, .60} : P.At; /* the picture itself is taken from a little further off than that, as on a stick, and the arm leads out of it beside the lens: Habits, SelfieArm */ S.At = G.At + Right * Lens.X + Up * Lens.Y + Fwd * Lens.Z; S.Mm = Mm; S.Crop = bSelfie ? 6 : Nr == 1 ? 3.6 : 5.5; S.F = bSelfie ? 1.9 : Nr == 1 ? 1.8 : Nr == 3 ? 2.8 : 2.2; S.Focus = Focus; S.Look = Look; S.Shape = Tilted > .5 ? 3 : 8; S.bMirror = bSelfie;
		if (Turned > .5) { const Vec Face = G.At + Fwd * .09 - Up * .03 - Right * .10, D = Face - S.At; S.Yaw = std::atan2(-D.X, -D.Z); S.Pitch = std::atan2(D.Y, std::hypot(D.X, D.Z)); } // beside the face, so that there is room for what stands behind
		else { S.Yaw = G.Yaw; S.Pitch = G.Pitch; }
		S.Yaw += Shake.X; S.Pitch += Shake.Y; S.Roll = G.Roll * .5 + Shake.X * .4; return S;
	}

	// ---- The big camera
	void PhotoCamera::Open(const Vec& Eye, double InYaw, double InPitch, double Fov, const Vec& Around) { Mid = Around; Now.At = Eye; Yaw = InYaw; Pitch = InPitch; Vel = {}; Now.Roll = 0; Now.Mm = Clamp(18 / std::tan(Fov / 2 * Pi / 180), 14, 200); Found = Now.Focus = std::max(.5, (Around - Eye).Length()); }
	void PhotoCamera::Step(const CameraInput& In, const RideMap& Map, const std::vector<CarShape>& Cars, const std::vector<Vec>& Faces, double Dt)
	{
		const double Lens = 50 / std::max(24.0, Now.Mm); if (In.Zoom != 0) Now.Mm = Clamp(Now.Mm * std::exp(In.Zoom * Dt * 1.3), 14, 300); const Vec Was = Now.At;
		if (In.bRound) { const Vec D = Now.At - Mid; const double R = std::max(1.2, std::hypot(D.X, D.Z)), A = std::atan2(D.X, D.Z) + (In.Across * .9 * Dt) - In.TurnBy, To = Clamp(R * std::exp(-In.Along * Dt * .9), 1.2, 40); Now.At = {Mid.X + std::sin(A) * To, Now.At.Y + (In.Rise * 1.6 * Dt) + In.LookBy * R * -.6, Mid.Z + std::cos(A) * To}; const Vec L = Mid - Now.At; Yaw = std::atan2(-L.X, -L.Z); Pitch = std::atan2(L.Y, std::hypot(L.X, L.Z)); Vel = {}; }
		else
		{
			Yaw = std::remainder(Yaw - In.TurnBy * std::min(1.0, Lens), 2 * Pi); Pitch = Clamp(Pitch + In.LookBy * std::min(1.0, Lens), -1.5, 1.5); const Vec Flat = WayOf(Yaw, 0), Right{-Flat.Z, 0, Flat.X}; const double Fast = In.bFast ? 7 : 1.7; const Vec Want = (Flat * In.Along + Right * In.Across + Vec{0, In.Rise, 0}) * Fast; Vel += (Want - Vel) * (1 - std::exp(-Dt * 5)); Now.At += Vel * Dt; // a long lens turns more slowly, so that it can be aimed
		}
		const Vec D = Now.At - Mid; if (const double L = D.Length(); L > 60) Now.At = Mid + D * (60 / L);
		for (const CarShape& C : Cars) { const Vec O = Now.At - C.Pos; if (O.Y < C.Low || O.Y > C.Top + .1 || std::abs(O.X) + std::abs(O.Z) > 14) continue; double X = O.Dot(C.Right), Z = -O.Dot(C.Fwd), Hx = 0, Hz = 0; for (const Pair& P : C.Hull) { Hx = std::max(Hx, std::abs(P[0])); Hz = std::max(Hz, std::abs(P[1])); } if (std::abs(X) > Hx + .1 || std::abs(Z) > Hz + .1) continue; if (O.Y > C.Top - .15) { Now.At.Y = C.Pos.Y + C.Top + .1; continue; } if (Hx - std::abs(X) < Hz - std::abs(Z)) X = (X < 0 ? -1 : 1) * (Hx + .1); else Z = (Z < 0 ? -1 : 1) * (Hz + .1); const Vec N = C.Pos + C.Right * X - C.Fwd * Z; Now.At.X = N.X; Now.At.Z = N.Z; }
		const RoadSpot Q = Map.Road(Now.At.X, Now.At.Z, Now.At.Y); const bool bTunnel = Q.Index >= 0 && Map.Points()[size_t(Q.Index)].Kind == RoadKind::Tunnel && std::abs(Q.Lat) < 7.5; if (bTunnel) Now.At.Y = std::min(Now.At.Y, Q.Height + 4.2); // under its vault
		Now.At.Y = std::max(Now.At.Y, Map.Sample(Now.At.X, Now.At.Z, Now.At.Y).Height + .08);
		if (bAuto) { Found = Ahead(Map, Now.At, WayOf(Yaw, Pitch), Cars, Faces); Now.Focus = 1 / (1 / Now.Focus + (1 / std::max(.3, Found) - 1 / Now.Focus) * (1 - std::exp(-Dt * 8))); }
		Shake.Update(Dt, bSteady ? 0 : .8 + (Now.At - Was).Length() / Dt * .2); Now.Yaw = Yaw; Now.Pitch = Pitch; Now.Crop = 1;
	}
	Shot PhotoCamera::Picture() const { Shot S = Now; if (!bSteady) { S.Yaw += Shake.X; S.Pitch += Shake.Y; S.Roll += Shake.X * .3; } return S; }

	void PhotoCamera::Turn(int By)
	{
		static const double Mms[] = {14, 18, 21, 24, 28, 35, 40, 50, 65, 85, 105, 135, 200, 300}, Fs[] = {1.2, 1.4, 1.8, 2, 2.8, 4, 5.6, 8, 11, 16, 22}; const auto Click = [By](const auto& L, double X) { size_t Best = 0; for (size_t I = 0; I < std::size(L); I++) if (std::abs(std::log(L[I] / X)) < std::abs(std::log(L[Best] / X))) Best = I; if (By > 0 && L[Best] <= X * 1.001 && Best + 1 < std::size(L)) Best++; else if (By < 0 && L[Best] >= X * .999 && Best > 0) Best--; return L[Best]; };
		const auto Round = [By](int X, size_t N) { return (X + By + int(N)) % int(N); };
		switch (On) { case Dial::Lens: Now.Mm = Click(Mms, Now.Mm); break; case Dial::Aperture: Now.F = Click(Fs, Now.F); break; case Dial::Focus: if (bAuto) { bAuto = false; break; } Now.Focus = Clamp(Now.Focus * (By > 0 ? 1.08 : 1 / 1.08), .3, 400); if (Now.Focus >= 400) bAuto = true; break; case Dial::Light: Now.Ev = Clamp(std::round((Now.Ev + By / 3.) * 3) / 3, -4, 4); break; case Dial::Tilt: Now.Roll = Clamp(std::round((Now.Roll * 180 / Pi + By)) * Pi / 180, -Pi / 2, Pi / 2); break; case Dial::Look: Now.Look = Round(Now.Look, Looks().size()); break; case Dial::Shape: Now.Shape = Round(Now.Shape, Shapes().size()); break; case Dial::Lines: bLines = !bLines; break; default: bSteady = !bSteady; }
	}
	std::string PhotoCamera::NameOn(Dial D) const { static const char* const N[] = {"Lens", "Aperture", "Focus", "Brightness", "Tilt", "Look", "Shape", "Guide lines", "Tripod"}; return N[size_t(D)]; }
	std::string PhotoCamera::Value(Dial D) const
	{
		char B[80]; const auto Far = [](double M) { char T[24]; std::snprintf(T, sizeof T, M < 10 ? "%.1f m" : "%.0f m", M); return std::string(T); };
		switch (D) { case Dial::Lens: std::snprintf(B, sizeof B, "%.0f mm", Now.Mm); break; case Dial::Aperture: std::snprintf(B, sizeof B, Now.F < 10 && std::abs(Now.F - std::round(Now.F)) > .05 ? "f/%.1f" : "f/%.0f", Now.F); break; case Dial::Focus: { const Depth S = SharpFrom(Now.Mm, Now.F, Now.Focus); return (bAuto ? "Auto, " : "") + Far(Now.Focus) + " (sharp " + Far(S.Near) + (S.Far < 0 ? " to the horizon)" : " to " + Far(S.Far) + ")"); } case Dial::Light: std::snprintf(B, sizeof B, "%+.1f", Now.Ev == 0 ? 0 : Now.Ev); break; case Dial::Tilt: std::snprintf(B, sizeof B, "%.0f°", Now.Roll * 180 / Pi + 0.0); break; case Dial::Look: return Looks()[size_t(Now.Look)].Name; case Dial::Shape: return Shapes()[size_t(Now.Shape)].Name; case Dial::Lines: return bLines ? "On" : "Off"; default: return bSteady ? "On" : "By hand"; } return B;
	}
}
