#include "Race/Racecraft.h"
#include <algorithm>
#include <cmath>

namespace Ride
{
	double DraftOf(const CarPhysics& C, const std::vector<Person>& Others)
	{
		const double V = C.Vel.Length(); if (V < 18) return 1; double Least = 1; for (const Person& O : Others)
		{
			if (O.Who == &C) continue; const double X = O.X - C.Pos.X, Z = O.Z - C.Pos.Z; if (X * X + Z * Z > 60 * 60) continue; const double Vo = std::hypot(O.Vx, O.Vz); if (Vo < 15 || std::abs(O.Y - C.Pos.Y) > 3) continue; const double Along = (X * O.Vx + Z * O.Vz) / Vo, Aside = std::abs(X * O.Vz - Z * O.Vx) / Vo, Gap = Along - (O.Length + C.S.Length) / 2; if (Gap < -1) continue;
			const double Wide = 1.1 + Gap * .035, Off = std::max(0., Aside - .5) / Wide; Least = std::min(Least, 1 - .36 * std::exp(-std::max(0., Gap) / 17) * std::exp(-Off * Off)); } return Least; // the hole in the air behind a car: deepest close to it, wider and weaker further back
	}

	Racecraft::Racecraft(const Temper& Its, Skill& Drives, uint32_t Seed) : Is(Its), H(Drives), Base(Drives), Dice(Seed) { Next = Dice.In(12, 50) * (.4 + 2 * Is.Even); bDefender = Dice.Won(.25 + .5 * std::min(1., Is.Dare / 2)); Form = 1 + Dice.Bell() * .012; }
	void Racecraft::Think(double Dt, double T, double Speed, const Around& A, PoliceDriver& Hands)
	{
		Until -= Dt; Rest -= Dt; H.Margin = Base.Margin; H.Dare = Base.Dare; H.Push = Base.Push; H.Slip = Base.Slip; double Grip = Base.Grip * Form; Hands.Aim.R.reset(); Hands.Aim.Pull = 0; Now = Does::Drives; const bool bPressed = A.Behind < 22 && !A.bLapped; const Route& Q = Hands.Ahead; const double S0 = Hands.On.S;
		// The first bend is where races are lost: most are careful there, some never are.
		if (T < 14) { const double Calm = Clamp(1.6 - Is.Dare * .6, 0, 1); Grip *= 1 - .05 * Calm; H.Margin += .35 * Calm; }
		// Behind somebody and quick enough to stay there: it itches. Then one tries it: closer, later on the brakes, and not quite sure how it ends. Whoever got nowhere drops back and thinks about it.
		if (A.Ahead < 30 && T > 8) Hunt += Dt * (.35 + .4 * Is.Dare) * (A.Ahead < 12 ? 1.6 : 1); else Hunt = std::max(0., Hunt - Dt * .7);
		if (Lunge > 0) { Lunge -= Dt; const double Hard = std::min(1.5, Is.Dare); Grip += .018 + .022 * Hard; H.Margin = Base.Margin * (1 - .35 * std::min(1., Hard)); H.Dare = Base.Dare * 1.7 + .3; H.Push = 1; Now = Does::Lunges; if (A.Ahead > 45) Lunge = 0; if (Lunge <= 0) { Rest = Dice.In(3, 11) / std::max(.5, Is.Dare); Hunt = 0; } }
		else if (Hunt > 2 && Rest <= 0) { Lunge = Dice.In(3.5, 8); Lunged++; } else if (Hunt > .5) Now = Does::Hunts;
		if (A.bLapping && A.Ahead < 30) { H.Dare = std::max(H.Dare, 1.8); }
		// Somebody in the mirrors before a bend: those who defend move over to its inside, once, and leave room for a car that is already beside them.
		if (A.bLapped && A.Behind < 28) { Hands.Aim.R = A.BehindR > 0 ? -2.6 : 2.6; Hands.Aim.Pull = .5; Grip *= .97; Now = Does::Yields; } // the leaders come round: out of their way
		else if (Until > 0) { const int At = Q.Index(S0 + 12); if (Side != 0 && !(A.Behind < 5 && A.BehindR * Side > 0)) { const double Edge = Side > 0 ? Q.Hi[size_t(At)] : -Q.Lo[size_t(At)]; Hands.Aim.R = Side * std::max(1.4, Edge * .5); Hands.Aim.Pull = .32; Now = Does::Defends; } }
		else if (bDefender && Lunge <= 0 && bPressed && A.Behind > 3 && A.Behind < 8 + 16 * Clamp(A.Closing / 6, 0, 1) && Speed > 25)
		{
			double Bend = 0, Where = 0; for (int I = Q.Index(S0 + 25); I < Q.N && Q.S[size_t(I)] < S0 + 60 + Speed * 2.2; I++) if (std::abs(Q.K[size_t(I)]) > std::abs(Bend)) { Bend = Q.K[size_t(I)]; Where = Q.S[size_t(I)] - S0; } if (std::abs(Bend) > .008 && Where > 40) { Side = Bend > 0 ? 1 : -1; Until = Where / std::max(20., Speed) * .8 + .4; Moves++; }
		}
		// Mistakes come by themselves, sooner to those who are less even, much sooner with somebody close behind or while trying too hard.
		if (Slip > 0) { Slip -= Dt; Now = Does::Errs; if (Kind == 0) Grip *= 1.10 + .10 * (1 - Is.Even); else if (Kind == 1) Grip *= .74; else if (Kind == 3) H.Line = 0; if (Slip <= 0) { H.Line = Base.Line; Form = 1 + Dice.Bell() * .012; Next = Dice.In(18, 75) * (.35 + 2.6 * Is.Even); } }
		else { const double Haste = (bPressed ? 1 + 3.2 * (1 - Is.Even) * (1.3 - .6 * Is.Nerve) : 1) * (Lunge > 0 ? 1.8 : 1) * (T < 20 ? 1.3 : 1); if ((Next -= Dt * Haste) < 0) { Errors++; const double Which = Dice.Any(); Kind = Which < .42 ? 0 : Which < .62 ? 1 : Which < .84 ? 2 : 3; Slip = Kind == 2 ? Dice.In(.3, .9) : Dice.In(1.1, 2.8); if (Kind == 2) Lost = Slip; } } // too late on the brakes; asleep; a missed shift; off the line
		H.Grip = Clamp(Grip, .5, 1.16);
	}
	void Racecraft::Change(Input& In, double Dt) { if (Lost > 0) { Lost -= Dt; In.Throttle = 0; } }
}
