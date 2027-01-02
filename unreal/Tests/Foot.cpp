// On foot without a picture: doors, walls, trees, rails, hills, the phone, the big camera and what it all sounds like.   foot <map.ride> [seed] [sounds.wav]
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <random>
#include "Foot/Camera.h"
#include "Foot/Steps.h"
#include "Driving/Traffic.h"
#include "World/RidePlants.h"
using namespace Ride;
static int Bad = 0, Checks = 0; static void Must(bool bOk, const char* What, double A = 0, double B = 0) { Checks++; if (!bOk && Bad++ < 14) std::printf("  WRONG %s: %.3f %.3f\n", What, A, B); }
static bool Within(const CarShape& C, const Vec& P, double R) // the person's middle nearer than R to the car's outline, or inside
{
	const Vec D = P - C.Pos; const double X = D.Dot(C.Right), Z = -D.Dot(C.Fwd); bool bIn = false; double Best = 1e9; for (size_t I = 0, J = C.Hull.size() - 1; I < C.Hull.size(); J = I++) { const auto &A = C.Hull[J], &B = C.Hull[I]; if ((B[1] > Z) != (A[1] > Z) && X < (A[0] - B[0]) * (Z - B[1]) / (A[1] - B[1]) + B[0]) bIn = !bIn; const double Ex = B[0] - A[0], Ez = B[1] - A[1], T = Clamp(((X - A[0]) * Ex + (Z - A[1]) * Ez) / std::max(1e-9, Ex * Ex + Ez * Ez), 0, 1); Best = std::min(Best, std::hypot(X - A[0] - Ex * T, Z - A[1] - Ez * T)); } return bIn || Best < R;
}

// A walker with one car, whose doors move along with every step.
struct Man : Walker
{
	Doors D; const CarSpec* Of = nullptr; using Walker::Walker; using Walker::Step;
	void Step(const WalkInput& In, const CarPhysics& C, const std::vector<CarShape>& All) { if (Of != &C.S) { Of = &C.S; D = Doors(DoorsOf(C.S.Id)); } D.Step(StepTime, C.Vel.Length()); const NearCar N = NearOf(C, &D); if (All.empty() || (D.At(0) == 0 && D.At(1) == 0)) { Walker::Step(In, {N}, All); return; } std::vector<CarShape> S = All; if ((S[0].Pos - C.Pos).Length() < .1) S[0].Leaves = ShapeOf(N).Leaves; Walker::Step(In, {N}, S); }
	bool AtDoor(const CarPhysics& C) { return Offers({NearOf(C, &D)}) == Offer::GetIn; }
};

int main(int Count, char** Names)
{
	if (Count < 2) return 2;
	std::ifstream F(Names[1], std::ios::binary); const std::vector<char> Raw((std::istreambuf_iterator<char>(F)), {}); RideMap M; if (!M.Read(reinterpret_cast<const uint8_t*>(Raw.data()), Raw.size())) { std::puts("the map cannot be read"); return 1; }
	std::mt19937 Rnd(Count > 2 ? unsigned(std::atoi(Names[2])) : 3); const auto U = [&](double A, double B) { return A + (B - A) * double(Rnd()) / 4294967296.0; }; const Country Land = std::strstr(Names[1], "forest") ? Country::Forest : std::strstr(Names[1], "canyon") ? Country::Canyon : Country::Highway; const RideMesh Shapes(M); const RidePlants Plants(M, Shapes, Land);
	// The trees that are really drawn there, a square at a time.
	std::unordered_map<int64_t, CellPlants> Grown; const auto Trees = [&](double X, double Z, double Far, std::vector<Round>& Out) { for (int I = int(std::floor((X - Far) / 64)); I <= int(std::floor((X + Far) / 64)); I++) for (int J = int(std::floor((Z - Far) / 64)); J <= int(std::floor((Z + Far) / 64)); J++) { const auto [At, bNew] = Grown.try_emplace(int64_t(I) * 100003 + J); if (bNew) Plants.Build(I, J, true, At->second); TrunksOf(At->second, X, Z, Far, Out); } };
	double Most = 0, Cost = 0, Walked = 0; long Steps_ = 0; int Outs = 0, Blocked = 0, Vaults = 0, Falls = 0, Ins = 0;
	for (int Trip = 0; Trip < 24; Trip++)
	{
		const int At = int(Rnd() % M.Points().size()); CarPhysics Car(Cars()[size_t(Trip) % Cars().size()].Fitted({}), M); Car.PutAt(M.OnRoad(At, Trip % 2 ? 2 : 1)); Input Held; Held.bHandbrake = true; for (int K = 0; K < 200; K++) Car.Step(Held);
		Man W(M); W.Things = Trees; W.Ground = [&](double X, double Z) { return Plants.Woods(X, Z) > .4 ? Sole::Needles : Sole::Dirt; }; std::vector<CarShape> All = {ShapeOf(Car)}; WalkInput Use; Use.bUse = true; if (!NearOf(Car, nullptr).bStands) { Must(false, "a parked car can be left", Trip); continue; }
		W.Step(Use, Car, All); if (!W.OnFoot()) { Blocked++; continue; } Outs++; Vec Eye = W.Eyes().At; double Quick = 0; for (int K = 0; K < 240 * 4; K++) { W.Step({}, Car, All); const Vec E = W.Eyes().At; Quick = std::max(Quick, (E - Eye).Length() / StepTime); Eye = E; } Most = std::max(Most, Quick); Must(Quick < 3.4, "the head jumps while getting out", Quick); Must(W.Now() == Doing::Walking, "out of the car"); Must(!Within(All[0], W.Pos, .24), "stands inside the car"); W.D.Heard.clear();
		// Someone who presses anything, for a minute and a half.
		WalkInput In; Vec Was = W.Pos; int Near = 0; Eye = W.Eyes().At; double LastPhase = W.Phase, Gone = 0; int Feet = 0; W.Heard.clear(); const auto T0 = std::chrono::steady_clock::now(); Doing Before = W.Now();
		for (int K = 0; K < 240 * 90; K++)
		{
			if (K % 90 == 0) { In.Along = U(-1, 1) < .75 ? 1 : U(-1, 1); In.Across = U(0, 1) < .3 ? U(-1, 1) : 0; In.bRun = U(0, 1) < .5; In.bSlow = U(0, 1) < .1; In.bCrouch = U(0, 1) < .1; In.TurnBy = U(0, 1) < .5 ? U(-1, 1) * .012 : 0; if (K > 240 * 50) { const Vec D = Car.Pos - W.Pos; In.TurnBy = std::remainder(W.Yaw - std::atan2(-D.X, -D.Z), 2 * Pi) / 90; In.Along = 1; } } // later on back to the car, and into it
			In.bJump = K % 130 == 7; In.LookBy = .002 * std::sin(K * .01); const double Going = W.Vel.Length(); W.Step(In, Car, All); Steps_++;
			const double H = M.Sample(W.Pos.X, W.Pos.Z).Height, L = std::hypot(W.Pos.X - Was.X, W.Pos.Z - Was.Z); Walked += L; Must(std::isfinite(W.Pos.X + W.Pos.Y + W.Pos.Z), "a broken number"); Must(W.Pos.Y > H - .02 || W.Now() == Doing::Vaulting, "under the ground", W.Pos.Y - H); Must(W.bAir || W.Now() == Doing::Vaulting || W.Pos.Y < H + .02, "hangs in the air", W.Pos.Y - H); Must(L < .045 || W.Now() == Doing::Vaulting, "jumps sideways", L);
			if (Within(All[0], W.Pos, .2) && std::abs(W.Pos.Y - Car.Pos.Y) < 1.5) Near++;
			const Vec E = W.Eyes().At; if ((E - Eye).Length() / StepTime > 8 + std::max(Going, W.Vel.Length()) && Bad < 9) std::printf("  before %d air %d speed %.1f low %.2f y %.3f eye %.3f\n", int(Before), W.bAir, W.Speed, W.Low, W.Pos.Y - Was.Y, E.Y - Eye.Y);
			Must((E - Eye).Length() / StepTime < 8 + std::max(Going, W.Vel.Length()), "the head jumps", (E - Eye).Length() / StepTime, double(W.Now())); Eye = E; if (W.Now() == Doing::Vaulting && Before != Doing::Vaulting) Vaults++;
			if (W.Now() == Doing::Walking && Before == Doing::Walking && !W.bAir && W.Speed > 1) Gone += L;
			for (const Footfall& S : W.Heard) Feet += !S.bLanding;
			W.Heard.clear(); Before = W.Now(); Was = W.Pos;
		}
		Cost += std::chrono::duration<double>(std::chrono::steady_clock::now() - T0).count(); Must(Near < 3, "inside the car", Near); if (Feet > 20) Must(Gone / Feet > .3 && Gone / Feet < 1.9, "length of a step", Gone / Feet); (void)LastPhase;
		// Put beside the door, back in.
		if (W.Now() == Doing::Walking) { Man Again(M); Again.Things = Trees; Again.Step(Use, Car, All); for (int K = 0; K < 960; K++) Again.Step({}, Car, All); if (Again.Now() == Doing::Walking) { Must(Again.AtDoor(Car), "the door is right there"); Again.Step(Use, Car, All); Eye = Again.Eyes().At; Quick = 0; for (int K = 0; K < 1000 && Again.OnFoot(); K++) { Again.Step({}, Car, All); if (!Again.OnFoot()) break; const Vec E = Again.Eyes().At; Quick = std::max(Quick, (E - Eye).Length() / StepTime); Eye = E; } Must(!Again.OnFoot(), "back in the car"); Must(Quick < 4, "the head jumps while getting in", Quick); Ins++; } }
	}
	std::printf("%d times out (%d with no room at any door), %d in, %.1f km on foot, over %d rails, %.1f us a step; the head at most %.1f m/s getting out\n", Outs, Blocked, Ins, Walked / 1000, Vaults, Cost / double(std::max(1L, Steps_)) * 1e6, Most); Must(Blocked < 5, "too often no way out", Blocked);
	// Every car's doors on an open stretch: handle, door, feet, and the door falls shut behind one; back in from different places; and along with a friend.
	{
		for (size_t Which = 0; Which < Cars().size(); Which++)
		{
			const CarSpec Spec = Cars()[Which].Fitted({}); CarPhysics Car(Spec, M), Pal(Spec, M); const int At = 300 + int(Which) * 23; const Place P0 = M.OnRoad(At, 1); Car.PutAt(P0); Pal.PutAt(M.OnRoad(M.StepAlong(At, 11), 1)); Input H; H.bHandbrake = true; for (int K = 0; K < 200; K++) { Car.Step(H); Pal.Step(H); }
			Doors D(DoorsOf(Spec.Id)), E(DoorsOf(Spec.Id)); const bool bDoors = DoorsOf(Spec.Id) != nullptr; Walker W(M); std::vector<NearCar> C; std::vector<CarShape> S; bool bPal = true; Vec Eye; double Quick = 0, Speed0 = 0, Tall_ = -9; const auto Go = [&](const WalkInput& In, double Seconds, const Input& Drives) { WalkInput Now = In; for (int K = 0; K < int(Seconds * 240); K++) { Pal.Step(Drives); D.Step(StepTime, 0); E.Step(StepTime, Pal.Vel.Length()); C = {NearOf(Car, &D, 7)}; if (bPal) C.push_back(NearOf(Pal, &E, 9)); S.clear(); for (const NearCar& N : C) S.push_back(ShapeOf(N)); W.Step(Now, C, S); Now.bUse = Now.bDoor = false; Now.TurnBy = Now.LookBy = 0; const Vec Is = W.Eyes().At; if (W.OnFoot()) { if (Eye.X != 0) Quick = std::max(Quick, std::abs((Is - Eye).Length() / StepTime - Pal.Vel.Length() * (W.InCar() == 9))); Eye = Is; if (bDoors && (W.Now() == Doing::GettingOut || W.Now() == Doing::GettingIn)) { const NearCar& N = C[W.InCar() == 9 ? 1 : 0]; const DoorLeaf& L = DoorsOf(Spec.Id)->Leaf[W.DoorSide() > 0]; const Vec Q = Is - N.Pos; const double X = std::abs(Q.Dot(N.Right)), Z = -Q.Dot(N.Fwd) - Spec.Wheelbase * (Spec.FrontWeight - .5), Y = Q.Dot(N.Up) + Spec.CgHeight + Spec.Drop; if (X < Spec.Width / 2 - .08 && X > Spec.Width / 2 - .45) { Must(Z < L.Rear - .08 && Z > L.Hinge.Z, "the head goes through the pillar", Z, double(Which)); } if (X < Spec.Width / 2 - .2) Tall_ = std::max(Tall_, Y - Spec.Height); } } else Eye = {}; Speed0 = std::max(Speed0, W.Speed); } };
			const WalkInput Use{.bUse = true}; const auto Heard = [](Doors& Q) { std::string T; for (const auto& [X, K] : Q.Heard) T += "hlstdr"[int(X)]; Q.Heard.clear(); return T; }; const char* const Name = Spec.Id.c_str();
			Go(Use, .35, H); Must(W.Now() == Doing::GettingOut && W.Hand() > .9, "the hand is at the handle", W.Hand()); if (bDoors) Must(D.Pulled(W.DoorSide() > 0, true) > .1, "it pulls the handle", D.Pulled(W.DoorSide() > 0, true)); Go({}, 3.2, H); if (W.Now() != Doing::Walking) { Must(false, Name, double(W.Now())); continue; } const int Side = W.DoorSide(); if (bDoors) { Must(D.Share(Side > 0) > .98, "the door stands open", D.Share(Side > 0)); const std::string T = Heard(D); Must(T == "hlsrt" || T == "hlstr", T.c_str()); }
			Must(Quick < 3.4, "the head jumps while getting out", Quick); W.Yaw = std::atan2(-Car.Right.X * Side, -Car.Right.Z * Side); WalkInput Off; Off.Along = 1; Go(Off, .9, H); Go({}, 2, H); if (bDoors) { Must(D.At(Side > 0) == 0, "it falls shut behind one", D.At(Side > 0)); Must(Heard(D) == "d", "and one hears it"); } W.Yaw = std::remainder(W.Yaw + Pi, 2 * Pi); Go(Off, .8, H); Must(W.Offers(C) == Walker::Offer::GetIn, "get in", double(W.Offers(C)), double(Which));
			Quick = 0; Must(Tall_ < .04, "the head goes through the roof getting out", Tall_, double(Which)); Tall_ = -9; Go(Use, .1, H); Go({}, 4.9, H); Must(Tall_ < .04, "the head goes through the roof getting in", Tall_, double(Which)); Must(W.Driving(), "sits at the wheel again", double(W.Now()), double(Which)); Must(Quick < 3.6, "the head jumps while getting in", Quick, double(Which)); if (bDoors) { const std::string T = Heard(D); Must(T == "hlsrd" || T == "hlsrtd" || T == "hlstrd", T.c_str(), double(Which)); Must(D.At(0) + D.At(1) == 0, "both shut"); }
			// Over to the friend's car: round it to the passenger's door.
			Go(Use, .1, H); Go({}, 3.5, H); const int Theirs = Spec.Eye[0] < 0 ? 1 : -1; W.Pos = Pal.Pos + Pal.Right * (Theirs * (Spec.Width / 2 + .75)) - Pal.Fwd * .2; W.Pos.Y = M.Sample(W.Pos.X, W.Pos.Z).Height; Go({}, .2, H); if (NearOf(Pal, &E, 9).Seats() < 2) { Must(W.Offers(C) == Walker::Offer::None, "a race car has one seat"); continue; }
			Must(W.Offers(C) == Walker::Offer::RideAlong, "ride along", double(W.Offers(C)), double(Which)); Eye = {}; Quick = 0; Heard(E); Go(Use, .1, H); Go({}, 4.5, H); Must(W.Riding() && W.InCar() == 9 && W.HandsFree(), "sits beside the friend", double(W.Now()), double(Which)); Must(E.At(0) + E.At(1) == 0, "shut again"); Must(Quick < 3.6, "the head jumps while getting in there", Quick);
			Quick = 0; Input Gas; Gas.Throttle = 1; for (int K = 0; K < 120; K++) { WalkInput Turn; Turn.TurnBy = .01; Go(Turn, .0045, Gas); } Go({}, 4, Gas); const Gaze G = W.Eyes(); Must(Pal.Vel.Length() > 8, "off they go", Pal.Vel.Length()); const Vec Off_ = G.At - Pal.Pos; Must(Off_.Length() < 1.6 && Off_.Dot(Pal.Right) * Theirs > .1, "the eyes stay at their seat", Off_.Length(), Off_.Dot(Pal.Right)); Must(std::abs(std::remainder(G.Yaw - std::atan2(-Pal.Fwd.X, -Pal.Fwd.Z) + 1.2, 2 * Pi)) < .05, "looking out of the side"); Must(Quick < 1.5, "the head flies about", Quick, double(Which)); Must(W.Offers(C) == Walker::Offer::None, "not out of a moving car"); Go(Use, .1, Gas); Must(W.Riding(), "stays seated"); { const Afoot B = Unpack(Pack(Afoot{.What = Doing::Sitting, .Ride = 10, .Seat = 3})); Must(B.What == Doing::Sitting && B.Ride == 10 && B.Seat == 3, "friends know where one sits"); }
			// Over the seats: each free one in turn, never the driver's, never one that is taken, and gently.
			if (const int Many = SeatsIn(Spec); true) { const WalkInput Hop{.bJump = true}; const auto Once = [&] { Quick = 0; Eye = {}; for (int K = 0; K < 400; K++) { C = {NearOf(Car, &D, 7), NearOf(Pal, &E, 9)}; C[1].Taken = 4; S.clear(); for (const NearCar& N : C) S.push_back(ShapeOf(N)); Pal.Step(Gas); W.Step(K ? WalkInput{} : Hop, C, S); const Vec Is = W.Eyes().At - Pal.Pos; if (K) Quick = std::max(Quick, (Is - Eye).Length() / StepTime); Eye = Is; } Eye = {}; }; Once(); Must(W.SeatNr() == (Many > 2 ? 3 : 1), "over to the free seat", W.SeatNr(), Many); const Vec At_ = W.Eyes().At - Pal.Pos; if (Many > 2) Must(At_.Dot(Pal.Fwd) < -.2 && At_.Dot(Pal.Right) * Theirs < -.1 && Quick < 8, "the eyes are behind the driver", At_.Dot(Pal.Fwd), Quick); Once(); Must(W.SeatNr() == 1, "and back beside the driver", W.SeatNr()); Quick = 0; }
			if (Which % 2) { bPal = false; Go({}, .5, Gas); Must(W.Now() == Doing::Walking && !Within(S[0], W.Pos, .2) && std::abs(W.Pos.Y - M.Sample(W.Pos.X, W.Pos.Z).Height) < .05, "the friend is gone: on the road, unhurt", double(W.Now())); }
			else { Input Stop; Stop.Brake = 1; Go({}, 4, Stop); Go({}, 1, H); if (W.Offers(C) == Walker::Offer::GetOut) { Go(Use, .1, H); Go({}, 4, H); Must(W.Now() == Doing::Walking && !Within(S[1], W.Pos, .2), "out beside the friend's car", double(W.Now()), double(Which)); } }
		}
		std::puts("every car's doors tried, and a ride along in each");
	}
	// Rails hold whoever does not climb, and let over who does. A tunnel's wall lets nobody through.
	{
		int Tried = 0, Leaked = 0, Got = 0, Low = 0; CarPhysics Car(Cars()[0].Fitted({}), M); for (int N = 0; N < 4000 && Tried < 60; N++)
		{
			const RoadPoint& P = M.Points()[Rnd() % M.Points().size()]; const int S = Rnd() % 2 ? 1 : -1; const bool bWall = P.Kind != RoadKind::Ground; if (!bWall && !RideMap::Stands(S > 0 ? P.GuardRight : P.GuardLeft)) continue; const int Nr_ = int(&P - M.Points().data()); if (bool bEnds = false; !bWall) { for (int D = -2; D <= 2; D++) { const RoadPoint& O = M.Points()[size_t(M.StepAlong(Nr_, D))]; bEnds |= !RideMap::Stands(S > 0 ? O.GuardRight : O.GuardLeft); } if (bEnds) continue; } /* where a rail ends one walks round it */
			const double E = double(S > 0 ? P.Right : P.Left), Nx = double(-P.Dz) * S, Nz = double(P.Dx) * S; Car.PutAt(M.OnRoad(0, 1)); Car.Pos.X += 5000; Tried++; Low += !bWall;
			for (const bool bClimb : {false, true})
			{
				CarPhysics Bus(Cars()[0].Fitted({}), M); Bus.PutAt({double(P.X) + Nx * (E - 2.6), double(P.Z) + Nz * (E - 2.6), std::atan2(-double(P.Dx), -double(P.Dz))}); Input H; H.bHandbrake = true; for (int K = 0; K < 120; K++) Bus.Step(H);
				Man W(M); WalkInput Use; Use.bUse = true; W.Step(Use, Bus, {}); for (int K = 0; K < 960; K++) W.Step({}, Bus, {}); if (W.Now() != Doing::Walking) continue;
				// Straight at it for five seconds. Over means: from the road's side of this very rail or wall to the far side of it.
				W.Yaw = std::atan2(-Nx, -Nz); WalkInput In; In.Along = 1; In.bRun = true; bool bOver = false, bWasIn = false; for (int K = 0; K < 240 * 5 && !bOver; K++)
				{
					In.bJump = bClimb && K % 20 == 0; W.Step(In, Bus, {}); const RoadSpot Q = M.Road(W.Pos.X, W.Pos.Z); if (Q.Index < 0) break;
					const RoadPoint& O = M.Points()[size_t(Q.Index)]; if ((O.Kind != RoadKind::Ground) != bWall || !(bWall || RideMap::Stands(S > 0 ? O.GuardRight : O.GuardLeft))) { bWasIn = false; continue; }
					const double Beyond = Q.Lat * S - double(S > 0 ? O.Right : O.Left); if (Beyond > .3 && bWasIn) bOver = true; if (Beyond < 0) bWasIn = true;
				}
				if (bClimb && !bWall) Got += bOver; else if (bOver) { Leaked++; std::printf("  through at point %d side %d kind %d edge %.1f\n", int(&P - M.Points().data()), S, int(P.Kind), E); }
			}
		}
		std::printf("%d rails and walls run into: %d let someone through; %d of %d rails climbed\n", Tried, Leaked, Got, Low); Must(Leaked == 0, "through a rail", Leaked); if (Low > 10) Must(Got > Low / 3, "rails can be climbed", Got, Low);
	}
	// Hit by a car: over one goes, and up again, never under the ground.
	for (const double V : {3., 8., 20., 40.}) { CarPhysics Car(Cars()[0].Fitted({}), M); Car.PutAt(M.OnRoad(300, 1)); Input H; H.bHandbrake = true; for (int K = 0; K < 200; K++) Car.Step(H); Man W(M); WalkInput Use; Use.bUse = true; W.Step(Use, Car, {ShapeOf(Car)}); for (int K = 0; K < 960; K++) W.Step({}, Car, {ShapeOf(Car)}); CarShape C = ShapeOf(Car); C.Vel = C.Right * (W.DoorSide() * V); C.Pos += C.Right * (-W.DoorSide() * std::min(6., V * .7)); bool bFell = false; for (int K = 0; K < 240 * 6; K++) { if (K < 240) C.Pos += C.Vel * StepTime; else C.Vel = {}; W.Step({}, Car, {C}); bFell |= W.Now() == Doing::Fallen; Must(W.Pos.Y > M.Sample(W.Pos.X, W.Pos.Z).Height - .02, "knocked under the ground"); } Falls += bFell; Must(bFell == (V > 2.5), "knocked over", V); Must(W.Now() == Doing::Walking, "gets up again", V); }
	// Someone stands on the road, in the lane, now here and now there: drivers stop in front of them.
	{
		int Hit = 0, Stood = 0, Waited = 0; for (int N = 0; N < 5; N++)
		{
			CarPhysics Car(Cars()[1].Fitted({}), M); const int At = int(Rnd() % M.Points().size()); Car.PutAt(M.OnRoad(At, 1)); std::mt19937 Dice(unsigned(N) + 5); auto T = Traffic::For(M, [&Dice] { return double(Dice()) / 4294967296.0; }); Input H; H.bHandbrake = true; for (int K = 0; K < 240 * 6; K++) { Car.Step(H); T->Step(StepTime, Car); }
			const Place P = M.OnRoad(M.StepAlong(At, 12), 1); Vec W{P.X, 0, P.Z}; W.Y = M.Sample(W.X, W.Z).Height; Car.PutAt({P.X, P.Z + 3000, 0}); Car.PutAt(M.OnRoad(M.StepAlong(At, 30), 2)); T->Leave(W.X, W.Z, 45); T->OnFeet = {W}; bool bHit = false, bWait = false; for (int K = 0; K < 240 * 60; K++) { Car.Step(H); T->Step(StepTime, Car); std::vector<CarShape> By; T->Around(W.X, W.Z, 9, By); for (const CarShape& C : By) { bWait |= C.Vel.Length() < .3; if (Within(C, W, .27)) bHit = true; } } Stood++; Hit += bHit; Waited += bWait;
		}
		std::printf("standing in the lane %d times for a minute: run over %d times, someone waited %d times\n", Stood, Hit, Waited); Must(Hit == 0, "drivers run over people", Hit);
	}
	// Over the network and back.
	for (int N = 0; N < 2000; N++) { Afoot A{float(U(-9000, 9000)), float(U(-5, 900)), float(U(-9000, 9000)), float(U(-3, 3)), float(U(-1.4, 1.4)), float(U(-3, 3)), float(U(0, 8)), float(U(0, 2)), float(U(0, 1)), Doing(Rnd() % 6), uint8_t(Rnd() % 3)}; const Afoot B = Unpack(Pack(A)); Must(std::abs(A.X - B.X) < .004f && std::abs(A.Y - B.Y) < .004f && std::abs(A.Z - B.Z) < .004f && std::abs(std::remainder(double(A.Yaw - B.Yaw), 2 * Pi)) < 2e-4 && std::abs(A.Pitch - B.Pitch) < .01f && std::abs(A.Speed - B.Speed) < .03f && std::abs(std::remainder(double(A.Phase - B.Phase), 2)) < 1e-3 && A.What == B.What && A.Hand == B.Hand, "over the network", N); Must(Pack(B) == Pack(Unpack(Pack(B))), "twice over the network"); }
	// Lenses, against what is printed on real ones.
	{ const Depth D = SharpFrom(50, 2.8, 5); Must(std::abs(D.Near - 4.29) < .03 && std::abs(D.Far - 6.0) < .05, "50 mm at f/2.8 on 5 m", D.Near, D.Far); Must(SharpFrom(24, 11, 5).Far < 0, "a wide lens stopped down reaches the horizon"); Must(std::abs(FieldOfView(50, 1e4) - 39.6) < .1 && FieldOfView(50, .5) < FieldOfView(50, 50) - 2, "fields of view", FieldOfView(50, 1e4), FieldOfView(50, .5)); Must(PictureName("2026-12-29 14.03", "GT2 RS", "Joe's: <Stop>", 2) == "For a Ride 2026-12-29 14.03 GT2 RS Joe's- -Stop- 2", "a name for the file"); }
	// The phone and the big camera.
	{
		CarPhysics Car(Cars()[4].Fitted({}), M); Car.PutAt(M.OnRoad(500, 1)); Input H; H.bHandbrake = true; for (int K = 0; K < 200; K++) Car.Step(H); const std::vector<CarShape> All = {ShapeOf(Car)}; Man W(M); WalkInput Use; Use.bUse = true; W.Step(Use, Car, All); for (int K = 0; K < 960; K++) W.Step({}, Car, All); Must(W.OnFoot(), "out for a picture"); const Vec Side = Car.Right * W.DoorSide(); W.Yaw = std::atan2(-Side.X, -Side.Z); WalkInput Off; Off.Along = 1; for (int K = 0; K < 240; K++) W.Step(Off, Car, All); for (int K = 0; K < 120; K++) W.Step({}, Car, All); W.Yaw = std::remainder(W.Yaw + Pi, 2 * Pi); W.Pitch = -.28;
		Phone P; PhoneInput In; Must(!P.Step({false, true, false, false, false, 0, 0}, W, 5, StepTime), "no picture with the phone put away"); In.bShow = true; const auto Look_ = [&] { const Shot S = P.Picture(W); return Ahead(M, S.At, WayOf(S.Yaw, S.Pitch), All, {}); }; P.Step(In, W, 5, StepTime); In = {}; for (int K = 0; K < 240; K++) P.Step(In, W, Look_(), StepTime); Must(P.Up() && P.Close() == 0, "the phone is up", P.Raise());
		const double Off_ = Look_(); Must(Off_ > .5 && Off_ < 6, "it focuses on the car", Off_, P.Picture(W).Focus); Must(std::abs(P.Picture(W).Focus - Off_) < .4, "and gets there", P.Picture(W).Focus, Off_); In.bShoot = true; int Got = 0; for (int K = 0; K < 240; K++) Got += P.Step(In, W, Off_, StepTime); Must(Got >= 1 && Got <= 9, "one picture at a time", Got); In = {}; In.Zoom = 1; P.Step(In, W, Off_, StepTime); In = {}; for (int K = 0; K < 200; K++) P.Step(In, W, Off_, StepTime); Must(P.LensName() == "2x" && std::abs(P.Picture(W).Mm - 48) < .5, "zoom", P.Picture(W).Mm);
		In.bFlip = true; P.Step(In, W, Off_, StepTime); In = {}; for (int K = 0; K < 240; K++) P.Step(In, W, Off_, StepTime); Must(P.Selfie() && P.Hand() == 2, "turned round"); const Shot S = P.Picture(W); const Gaze G = W.Eyes(.35); const Vec To = G.At - S.At, D = WayOf(S.Yaw, S.Pitch); const double Off2 = std::acos(Clamp(To.Dot(D) / To.Length(), -1, 1)) * 180 / Pi; Must(Off2 > 2 && Off2 < 24 && To.Length() > .45 && To.Length() < .8, "the face is in it, beside the middle", Off2, To.Length()); Must(D.Dot(WayOf(G.Yaw, 0)) < -.8, "it looks back"); P.bTimer = true; In.bShoot = true; Must(!P.Step(In, W, 1, StepTime), "the timer waits"); In = {}; int When = 0; for (int K = 0; K < 1200 && !When; K++) if (P.Step(In, W, 1, StepTime)) When = K; Must(std::abs(When * StepTime - 3) < .02, "three seconds", When * StepTime); std::printf("the selfie: %.2f m from the face, %.0f degrees beside the middle\n", To.Length(), Off2);
		PhotoCamera C; C.Open(Car.Pos + Vec{4, 1.2, 3}, .8, -.1, 42, Car.Pos); CameraInput Ci; double Low = 9; for (int K = 0; K < 60 * 240; K++) { if (K % 100 == 0) { Ci = {U(-1, 1), U(-1, 1), U(-1.4, .6), U(-.02, .02), U(-.01, .01), U(-1, 1), U(0, 1) < .4, U(0, 1) < .3}; C.On = Dial(Rnd() % uint32_t(Dial::Count)); C.Turn(Rnd() % 2 ? 1 : -1); for (int D2 = 0; D2 < int(Dial::Count); D2++) Must(!C.Value(Dial(D2)).empty() && !C.NameOn(Dial(D2)).empty(), "a dial without words"); } C.Step(Ci, M, All, {G.At}, StepTime); const Shot N = C.Picture(); Must(std::isfinite(N.At.X + N.Yaw + N.Pitch + N.Focus + N.Mm), "a broken picture"); Low = std::min(Low, N.At.Y - M.Sample(N.At.X, N.At.Z).Height); Must((N.At - Car.Pos).Length() < 61, "flown away", (N.At - Car.Pos).Length()); if (N.At.Y < Car.Pos.Y + All[0].Top - .1 && N.At.Y > Car.Pos.Y + All[0].Low + .1) Must(!Within(All[0], N.At, 0), "inside the car"); Must(N.Focus > .1 && N.Focus < 500 && N.Mm >= 14 && N.Mm <= 300, "a dial past its end", N.Focus, N.Mm); } Must(Low > .07, "under the ground", Low);
	}
	// What it sounds like: loud enough, never too loud, each ground its own, and silent again.
	{
		std::vector<float> Out; StepSound S(48000); const auto Hear = [&](double Seconds) { const size_t From = Out.size(); Out.resize(From + size_t(Seconds * 48000) * 2); const auto A = std::chrono::steady_clock::now(); for (size_t I = From; I < Out.size(); I += 512) S.Add(&Out[I], int(std::min<size_t>(512, Out.size() - I) / 2)); (void)A; double Top = 0, Sum = 0; for (size_t I = From; I < Out.size(); I++) { Top = std::max(Top, std::abs(double(Out[I]))); Sum += double(Out[I]) * double(Out[I]); } return std::pair{Top, std::sqrt(Sum / double(Out.size() - From))}; }; static const char* const N[] = {"asphalt", "concrete", "needles", "dirt", "gravel", "metal"};
		for (int G = 0; G < 6; G++) { double Top = 0, Rms = 0; for (int I = 0; I < 6; I++) { S.Tell(Footfall{Sole(G), I < 3 ? .45 : 1, I % 2 == 0, false}, G == 0 && I > 3 ? 1 : 0); const auto [T, R] = Hear(I < 3 ? .5 : .32); Top = std::max(Top, T); Rms = std::max(Rms, R); } std::printf("%s %.2f/%.3f  ", N[G], Top, Rms); Must(Top > .03 && Top < .95, "how loud a step is", Top, G); } for (const Little L : {Little::DoorOpens, Little::DoorShuts, Little::PhoneOut, Little::Tick, Little::Shutter}) { S.Tell(L); const auto [T, R] = Hear(.7); std::printf("%.2f ", T); Must(T > .004 && T < .98 && R > 0, "a little sound", T, double(L)); } std::puts(""); Hear(1); Must(Hear(.2).first < 1e-4, "silent again");
		if (Count > 3) { std::ofstream W_(Names[3], std::ios::binary); const auto Int = [&](uint32_t V, int Many) { for (int I = 0; I < Many; I++) W_.put(char(V >> (8 * I))); }; const uint32_t Bytes = uint32_t(Out.size() * 2); W_ << "RIFF"; Int(36 + Bytes, 4); W_ << "WAVEfmt "; Int(16, 4); Int(1, 2); Int(2, 2); Int(48000, 4); Int(192000, 4); Int(4, 2); Int(16, 2); W_ << "data"; Int(Bytes, 4); for (const float X : Out) Int(uint32_t(uint16_t(int16_t(std::lround(Clamp(double(X), -1, 1) * 32767)))), 2); }
	}
	std::printf("%d checks, %d wrong\n", Checks, Bad); return Bad ? 1 : 0;
}
