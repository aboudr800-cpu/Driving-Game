#include "Patrol.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace Ride
{
	static std::string Clock(double S) { char B[32]; std::snprintf(B, sizeof B, "%d:%02d", int(S) / 60, int(S) % 60); return B; }
	Patrol::Patrol(const RideMap& World, Traffic& Others, CarPhysics& Mine, const std::string& Level) : H(std::make_unique<Chase>(World, Others, Level == "off" ? "medium" : Level)), Car(&Mine) { bOff = Level == "off"; H->bRoam = true; H->Tell = [this](News What, int Id) { Told(What, Id); }; H->Join(Me, Mine); }
	void Patrol::SetCar(CarPhysics& Mine) { if (Alone()) H->Clear(); H->Leave(Me); Car = &Mine; if (!bSpared) H->Join(Me, Mine); bRun = false; bWas = false; Arrest = 0; Wait = 12; }
	void Patrol::SetLevel(const std::string& Id) { bOff = Id == "off"; Arrest = 0; EndFor = 0; if (bOff) { H->Clear(); bRun = false; } else H->SetLevel(Id); }
	void Patrol::Spare(bool bOn) { if (bSpared == bOn) return; bSpared = bOn; Arrest = 0; bRun = false; EndFor = 0; Wait = 12; if (bOn) H->Leave(Me); else H->Join(Me, *Car); }
	void Patrol::Stop() { H->Clear(); Arrest = 0; bRun = false; EndFor = 0; Wait = 30; }

	// ---- several players
	bool Patrol::Alone() const { return std::none_of(H->Seats.begin(), H->Seats.end(), [](const Wanted& W) { return W.Id > Me && W.Active(); }); }
	void Patrol::Over() { if (Alone() && Arrests.empty()) H->Clear(); else Again(Me); } // it is over for the player here: everybody goes home, unless friends are still being chased
	void Patrol::Again(int Id) { const Wanted* W = H->Find(Id); if (!W) return; CarPhysics* C = W->Car; H->Leave(Id); H->Join(Id, *C); }
	void Patrol::Lead(bool bOn) { if (bLed == !bOn) return; bLed = !bOn; std::vector<std::pair<int, CarPhysics*>> Who; for (const Wanted& W : H->Seats) if (W.Id >= 0) Who.push_back({W.Id, W.Car}); H->Clear(); Arrests.clear(); Arrest = 0; bRun = false; Wait = 12; for (const auto& [Id, C] : Who) if (bLed && Id != Me) H->Leave(Id); }
	void Patrol::Hear(const PoliceNews& News, int Mine, double Age)
	{
		if (!bLed) return; H->Hear(News, Age); Wanted* W = H->Find(Me); if (!W) return; HuntNow Now; for (const HuntNow& N : News.Players) if (N.Id == Mine) Now = N;
		W->Hold = Now.Held * H->Level->Hold; if (Now.State == W->State) return; W->State = Now.State; W->Unseen = 0; W->Since = H->Time; if (Now.State == Hunt::Seen) Told(News::Seen, Me); else if (Now.State == Hunt::Lost) Told(News::Lost, Me); else if (Now.State == Hunt::Caught) Told(News::Caught, Me);
	}

	void Patrol::Told(News What, int Id)
	{
		if (What == News::Caught && Id != Me) Arrests[Id] = 0;
		if (Id != Me && What != News::Wreck && What != News::Call) return; if (What == News::Seen && !bRun) { bRun = true; Run = {}; }
		if (What == News::Lost || What == News::Caught) { char B[96]; std::snprintf(B, sizeof B, "%s   %.1f miles   %.0f mph top speed", Clock(Run.Time).c_str(), Run.Way / 1609.34, Run.Top * 2.23694); End.Head = What == News::Lost ? "You got away" : "Busted"; End.Line = bRun ? B : ""; End.Bar = 0; End.How = What == News::Lost ? ChaseWords::Lost : ChaseWords::Caught; EndFor = What == News::Lost ? 7 : Scene + 1; if (Ended && (bRun || What == News::Caught)) Ended(What == News::Caught, H->Level->Id, bRun ? Run.Time : 0); bRun = false; }
		if (What == News::Caught) { Arrest = 1e-3; double Best = 1e18; Turned = 0; for (const auto& U : H->Units) { const Vec D = Car->Pos - U->Car.Pos; if (const double R = D.X * D.X + D.Z * D.Z; R < Best) { Best = R; Turned = std::atan2(D.X, D.Z); } } Turned -= .45; } // from the side away from the nearest police car, so that it is in the picture
		if (What == News::Wreck) Tips.push_back("One of them is out"); if (What == News::Call && H->Units.size() > 1) Tips.push_back("They called for another car");
	}

	bool Patrol::Step(double Dt)
	{
		Time += Dt; EndFor = std::max(0., EndFor - Dt); for (auto A = Arrests.begin(); A != Arrests.end();) if ((A->second += Dt) >= Scene) { const int Id = A->first; A = Arrests.erase(A); Again(Id); } else ++A; if (bOff) { Dark = std::max(0., Dark - Dt * 1.1); return false; }
		if (Arrest > 0) { Arrest += Dt; if (Arrest >= Scene) { Dark = 1.25; Arrest = 0; EndFor = 0; bRun = false; if (!bLed) Over(); bWas = false; Wait = 25; return true; } Dark = std::max(0., (Arrest - Scene + .7) / .7); if (bLed) H->Follow(Dt); else H->Step(Dt); }
		else if (bLed) { Dark = std::max(0., Dark - Dt * 1.1); H->Follow(Dt); if (Wanted* W = H->Find(Me); W && bRun && W->Active()) { if (W->State == Hunt::Search) W->Unseen += Dt; const double V = Car->Vel.Length(); Run.Time += Dt; Run.Way += V * Dt; Run.Top = std::max(Run.Top, V); } }
		else
		{
			Dark = std::max(0., Dark - Dt * 1.1); const double Far = bWas ? std::hypot(Car->Pos.X - Was.X, Car->Pos.Z - Was.Z) : 0; Was = Car->Pos; bWas = true; if (Far > 25 && !bSpared) { Over(); bRun = false; Wait = 12; } // put somewhere else, such as back at the start
			const Wanted* W = H->Find(Me); if (H->Units.empty() && (!W || W->State == Hunt::Off)) { if ((Wait -= Dt) <= 0) { Wait = 5; H->Patrol(); } }
			else { H->Reach = Reach; H->Step(Dt); if (bRun && H->Active(Me)) { const double V = Car->Vel.Length(); Run.Time += Dt; Run.Way += V * Dt; Run.Top = std::max(Run.Top, V); } }
		}
		for (const auto& U : H->Units) Bars[U->Id].Step(U->Kind, Time + U->Id * 1.37, Dt, U->bSiren); if (Bars.size() > H->Units.size()) std::erase_if(Bars, [this](const auto& B) { return std::none_of(H->Units.begin(), H->Units.end(), [&B](const auto& U) { return U->Id == B.first; }); }); return false;
	}

	ChaseWords Patrol::Says() const
	{
		if (EndFor > 0) return End; const Wanted* W = H->Find(Me); ChaseWords S; if (!W || !W->Active() || !bRun) return S; int N = 0; for (const auto& U : H->Units) N += !U->bOut;
		if (W->State == Hunt::Seen) { S.Head = W->Hold > .4 ? "Get moving" : "Police chase"; S.Line = Clock(Run.Time) + "   " + std::to_string(N) + (N == 1 ? " car" : " cars"); S.Bar = W->Hold > .4 ? W->Hold / H->Level->Hold : 0; } else { S.Head = "They lost sight of you"; S.Line = "Stay hidden"; S.Bar = std::max(.001, 1 - W->Unseen / H->Level->GiveUp); S.How = ChaseWords::Search; }
		S.Bar = std::clamp(S.Bar, 0., 1.); return S;
	}
	bool Patrol::Near(double Metres) const { for (const auto& U : H->Units) if (!U->bOut && (U->Car.Pos - Car->Pos).Length() < Metres) return true; return false; }
}
