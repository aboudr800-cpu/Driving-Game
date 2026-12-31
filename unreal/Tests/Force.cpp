// Force feedback without a wheel: a rim on a motor, with the delays of a real one, a car and hands. Checks that nothing shakes, whips round or goes on pushing, that a corner grows heavy and then light, and that each effect can be felt.
//   force            all checks
//   force loop       starts the real loop beside the wheel for two seconds and says what it found; on Windows, or here with Wine
//   force play       reads "limit damp rub smooth low spring lock end v stiff late jank lag" and then lines "dt pull angle speed", and writes the force of each: for tools/unreal/match_force.mjs
#include <cstdio>
#include <cstring>
#include <deque>
#include <random>
#include <chrono>
#include <thread>
#include "Force/WheelLoop.h"
using namespace Ride;

struct Flat : Ground { double Wet = 1; bool bSoft = false; Surface Sample(double, double, double) const override { return {0, !bSoft}; } Vec Normal(double, double, double) const override { return {0, 1, 0}; } double Slick() const override { return Wet; } RoadSpot Road(double, double, double) const override { return {0, 0}; } };
static int Bad = 0, Checks = 0; static void Must(bool bOk, const char* What, double A = 0, double B = 0) { Checks++; if (!bOk) { Bad++; std::printf("  WRONG %s: %.3f %.3f\n", What, A, B); } }

struct Hands { double Stiff = 0, Slow = 0; double To = 0; }; // newton metres a radian and a radian a second; where they want the rim, degrees
struct Moment { double T, Angle, Speed, Nm, Car, Ease, Fine, Tyres; };
struct Drive { std::string Id = "m4"; double Mph = 70, Fps = 95, J = .04, Late = 6, Seconds = 4, Kick = 0, Freeze = 1e9; WheelTaste Taste = TasteFor({"", 15, BaseKind::Direct}); double Way = 1; bool bSoft = false; std::function<Hands(double)> Hold = [](double) { return Hands{}; }; std::function<void(double, const CarPhysics&, Input&)> Feet = [](double, const CarPhysics&, Input& In) { In.Throttle = .3; }; };
// Late: milliseconds in all between the rim and the motor, there and back, on top of the loop's own beat. The loop runs every millisecond, the game once a picture.
static std::vector<Moment> Run(const Drive& D)
{
	Flat World; World.bSoft = D.bSoft; CarPhysics Car((*FindCar(D.Id)).Fitted({}), World); if (D.Mph > 0) Car.Launch({0, 0, 0}, D.Mph / 2.23694); Feel F; WheelPlayer P; P.Hand.Lag = (D.Late + 3) / 1000; std::vector<Moment> Log; std::deque<std::pair<double, double>> In, Out; const RealWheel Real{0, D.Taste.Catch, 1, 1, false, false};
	double A = D.Kick, W = 0, Tq = 0, Seen = D.Kick, Left = 0, Next = 0; RimTrack Tr; std::vector<Beat> Beats;
	for (int Ms = 0; Ms < D.Seconds * 1000; Ms++)
	{
		const double T = Ms / 1000.0; if (T >= Next && T < D.Freeze) { const double Gap = 1 / D.Fps; Next += Gap; Left += Gap; Beats.clear(); Input I; I.Steer = Clamp(Seen / (D.Taste.Turns / 2), -1, 1); I.Wheel = Real; D.Feet(T, Car, I); while (Left >= StepTime) { Car.Hit = 0; Car.Step(I); Beats.push_back(F.Step(Car, D.Taste, Seen)); Left -= StepTime; } P.Hear(Beats.data(), Beats.size(), F.Wants(Car, D.Taste), D.Taste, T); }
		In.push_back({T + D.Late / 2000, A}); while (!In.empty() && In.front().first <= T) { Seen = std::round(In.front().second * 65536 / 900) * 900 / 65536; In.pop_front(); } Tr.See(Seen, T); Out.push_back({T + D.Late / 2000, P.Update(.001, T, Tr.Angle, Tr.Speed) * D.Way}); while (!Out.empty() && Out.front().first <= T) { Tq = Out.front().second; Out.pop_front(); }
		const Hands H = D.Hold(T); W += (Tq - H.Stiff * (A - H.To) * Pi / 180 - H.Slow * W - std::tanh(W * 8) * .12) / D.J * .001; A += W * 180 / Pi * .001; Log.push_back({T, A, W * 180 / Pi, Tq, Car.Beta, P.Hand.Trust, P.Fine, P.Pull + P.Ahead});
	}
	return Log;
}
static double Spread(const std::vector<Moment>& L, double From) { double Lo = 1e9, Hi = -1e9; for (const Moment& M : L) if (M.T > From) { Lo = std::min(Lo, M.Angle); Hi = std::max(Hi, M.Angle); } return Hi - Lo; }
static double Mean(const std::vector<Moment>& L, double From) { double S = 0; int N = 0; for (const Moment& M : L) if (M.T > From) { S += M.Nm; N++; } return S / N; }
static double Rough(const std::vector<Moment>& L, double From, double To = 1e9) { double Slow = 0, S = 0; int N = 0; for (const Moment& M : L) { Slow += (M.Nm - Slow) * .02; if (M.T > From && M.T < To) { S += (M.Nm - Slow) * (M.Nm - Slow); N++; } } return std::sqrt(S / N); }
static std::function<Hands(double)> Grip(std::function<double(double)> To) { return [To](double T) { return Hands{60, 1.5, To(T)}; }; }
// Held straight until the forces are all there, pulled aside, and let go.
static Hands Flick(double T, double By) { return T < 1.9 ? Hands{60, 1.5, 0} : T < 2.2 ? Hands{60, 1.5, By} : Hands{}; }
static void Cruise(double V, Input& In, const CarPhysics& C) { In.Throttle = Clamp((V - C.Vel.Length()) * .3 + .4, 0, 1); } // a steady foot

int main(int Count, char** Names)
{
	if (Count > 1 && !std::strcmp(Names[1], "play")) { RimWants O; Rim R; if (std::scanf("%lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf %lf", &O.Limit, &O.Damp, &O.Rub, &O.Smooth, &O.Low, &O.Spring, &O.Lock, &O.End, &O.V, &O.Stiff, &O.Late, &O.Jank, &R.Lag) != 13) return 2; double Dt, P, A, S; while (std::scanf("%lf %lf %lf %lf", &Dt, &P, &A, &S) == 4) std::printf("%.12g\n", R.Update(Dt, P, A, S, O)); return 0; }
	if (Count > 1 && !std::strcmp(Names[1], "loop"))
	{
		WheelLoop L; L.Start(); Flat World; CarPhysics Car((*FindCar("m4")).Fitted({}), World); Car.Launch({0, 0, 0}, 25); Feel F; const WheelTaste T; for (int K = 0; K < 120; K++) { std::vector<Beat> B; for (int I = 0; I < 4; I++) { Car.Step({}); B.push_back(F.Step(Car, T, 0)); } L.Hear(B, F.Wants(Car, T), T, true, std::nullopt); std::this_thread::sleep_for(std::chrono::milliseconds(16)); }
		const WheelNews N = L.News(); std::printf("wheel %d '%s', %zu devices, %.0f loops a second, %.2f N m, %.2f ms a force, %s\n", N.bWheel, N.Name.c_str(), L.Parts().size(), N.Rate, N.Nm, N.Took, N.Trouble.c_str()); L.Stop(); L.Start(); L.Stop(); std::puts("stopped, started and stopped again"); return 0;
	}
	// Let go of at speed, the rim comes to rest in the middle, at any frame rate, with a quick base and a slow one.
	double Worst = 0; for (const char* Id : {"m4", "gt2rs", "trackhawk"}) for (const double Mph : {40., 80., 120., 180.}) for (const double Fps : {45., 95.}) for (const double Late : {4., 16.}) for (const double Quick : {0., 1.}) for (const double Nm : {8., 15.}) { Drive D; D.Taste.Quick = Quick; D.Id = Id; D.Mph = Mph; D.Fps = Fps; D.Late = Late; D.Taste.Nm = Nm; D.Seconds = 6.2; D.Hold = [Mph](double T) { return Flick(T, 25 * std::pow(std::min(1.0, 60 / Mph), 1.6)); }; D.Feet = [Mph](double, const CarPhysics& C, Input& In) { Cruise(Mph / 2.23694, In, C); }; const double S = Spread(Run(D), 5.2); Worst = std::max(Worst, S); Must(S < 20, "weaves with the hands off", S, Mph); }
	std::printf("hands off at speed: at most %.2f degrees to and fro\n", Worst); Worst = 0;
	// Standing still, held or loose, light or heavy, turned from the middle: no shaking.
	for (const double Late : {4., 16., 40.}) for (const double J : {.015, .04, .065}) for (const double Stiff : {0., 4., 20.}) for (const double Nm : {4., 8., 15.}) { Drive D; D.Mph = 0; D.Late = Late; D.J = J; D.Taste.Nm = Nm; D.Kick = 25; D.Feet = [](double, const CarPhysics&, Input&) {}; D.Hold = [Stiff](double) { return Hands{Stiff, Stiff / 16, 0}; }; const double S = Spread(Run(D), 3); Worst = std::max(Worst, S); Must(S < 3, "a parked wheel shakes", S, Late); }
	std::printf("standing still: at most %.2f degrees\n", Worst);
	// The pull grows with the corner, is heaviest just before the front tyres let go, and then goes light.
	for (const char* Id : {"m4", "gt2rs"}) for (const double Mph : {40., 80., 140.}) { double Pulls[7], Top = 0; int Where = 0, N = 0; for (const double Deg : {5., 15., 30., 45., 60., 90., 250.}) { Drive D; D.Id = Id; D.Mph = Mph; D.Seconds = 1.6; D.Hold = Grip([Deg](double T) { return Deg * std::min(1.0, T * 2); }); D.Feet = [Mph](double, const CarPhysics& C, Input& In) { Cruise(Mph / 2.23694, In, C); }; Pulls[N] = -Mean(Run(D), 1.1); if (Pulls[N] > Top) { Top = Pulls[N]; Where = N; } N++; } std::printf("%s at %3.0f mph, 5 to 250 degrees:", Id, Mph); for (const double P : Pulls) std::printf(" %.1f", P); std::printf(" N m\n"); Must(Pulls[0] > .25 && Pulls[1] > Pulls[0] * 1.6, "too light in the middle", Pulls[0], Pulls[1]); Must(Top > 2.9 && Top <= 8, "strength", Top); Must(Where > 0 && Where < 6 && Pulls[6] < Top * .75, "does not go light", Pulls[6], Top); }
	// How soon the hands are answered, whatever the frame rate: the tyres' pull next to that of a game that draws 960 pictures a second, while the rim is worked to and fro. Lateness is how far the one has to be moved to lie on the other.
	for (const double Fps : {30., 60., 95.}) { double Late[2], Off[2]; for (int Q = 0; Q < 2; Q++) { Drive D; D.Mph = 80; D.Seconds = 4; D.Late = 4; D.Taste.Quick = Q; D.Taste.Road = 0; D.Hold = [](double T) { return Hands{400, 6, 14 * std::sin(T * 9) + 6 * std::sin(T * 23)}; }; D.Fps = Fps; const auto L = Run(D); D.Fps = 960; D.Taste.Quick = 0; const auto Best = Run(D); double Least = 1e9; for (int By = 0; By < 60; By++) { double E = 0; for (size_t K = 1500; K < 3900; K++) { const double X = L[K].Tyres - Best[K - size_t(By)].Tyres; E += X * X; } E = std::sqrt(E / 2400); if (E < Least) { Least = E; Late[Q] = By; } if (By == 0) Off[Q] = E; } } std::printf("%2.0f pictures a second: the tyres' answer comes %.0f ms late and is %.2f N m off; without working ahead %.0f ms and %.2f\n", Fps, Late[1], Off[1], Late[0], Off[0]); Must(Late[1] < Late[0] * .5 && Off[1] < Off[0], "working ahead gains too little", Late[1], Off[1]); }
	// Each effect is there, none of them drowns the steering, and its slider turns it off.
	const auto Felt = [](Drive D, double From, const char* What, double Lo, double Hi, std::function<void(WheelTaste&)> Off) { const double A = Rough(Run(D), From); Off(D.Taste); const double B = Rough(Run(D), From); std::printf("%-22s %.2f N m, %.2f without\n", What, A, B); Must(A > Lo && A < Hi, What, A); Must(B < A * .75, "its slider does nothing", A, B); };
	{ Drive D; D.Mph = 70; D.Hold = Grip([](double) { return 0; }); Felt(D, 1.5, "asphalt", .02, .4, [](WheelTaste& T) { T.Road = 0; }); D.bSoft = true; D.Mph = 45; Felt(D, 1, "soft ground", .1, 1.4, [](WheelTaste& T) { T.Road = 0; }); }
	{ Drive D; D.Mph = 60; D.Seconds = 1.8; D.Hold = Grip([](double T) { return 260 * std::min(1.0, T * 2); }); Felt(D, 1, "front tyres sliding", .08, 1.4, [](WheelTaste& T) { T.Slip = 0; }); }
	{ Drive D; D.Mph = 100; D.Seconds = 1.8; D.Hold = Grip([](double) { return 0; }); D.Feet = [](double T, const CarPhysics&, Input& In) { In.Brake = T > .4 ? 1 : 0; }; Felt(D, .8, "anti-lock brakes", .08, 1.2, [](WheelTaste& T) { T.Slip = 0; }); }
	{ Drive D; D.Mph = 0; D.Seconds = 2; D.Feet = [](double, const CarPhysics&, Input&) {}; D.Hold = Grip([](double T) { return T < .5 ? 0. : std::min(90.0, (T - .5) * 180); }); const double A = -Mean(Run(D), 1.2); D.Taste.Park = 0; const double B = -Mean(Run(D), 1.2); std::printf("turning it parked      %.1f N m, %.1f without\n", A, B); Must(A > 1.5 && A < 5 && B < A * .5, "parked weight", A, B); }
	// Frozen or closed: it lets go within a quarter of a second, and never goes on pushing.
	{ Drive D; D.Freeze = 1; D.Seconds = 1.8; D.Hold = Grip([](double) { return 40; }); double Before = 0, After = 0; for (const Moment& M : Run(D)) { if (M.T > .8 && M.T < 1) Before = std::max(Before, std::abs(M.Nm)); if (M.T > 1.26) After = std::max(After, std::abs(M.Nm)); } Must(Before > 2 && After < .05, "a frozen game lets go", Before, After); }
	// Forces the wrong way round never whip the rim up.
	for (const double J : {.03, .06}) for (const double Nm : {4., 8., 15.}) { Drive D; D.J = J; D.Way = -1; D.Kick = 10; D.Taste.Nm = Nm; double Top = 0; for (const Moment& M : Run(D)) Top = std::max(Top, std::abs(M.Speed)); Must(Top < 2000, "whipped up the wrong way", Top, Nm); }
	// The direction check, for wheels that push either way, held or loose.
	{
		std::mt19937 Rnd(5); std::uniform_real_distribution<double> U(0, 1); int Wrong = 0, Unsure = 0, Runs = 0; double Top = 0, LagLow = 1, LagHigh = 0;
		for (const double Most : {15., 5.}) for (const double Way : {1., -1.}) for (const double Hold : {0., .5, 1.5}) for (int R = 0; R < 25; R++)
		{
			const double J = .03 + U(Rnd) * .04, Late = 10 + U(Rnd) * 12, Amp = Hold > 0 ? 70 * U(Rnd) : 0, Hz = .3 + U(Rnd) * 1.2, Ph = U(Rnd) * 6; WheelGuard G; RimTrack T; std::deque<std::pair<double, double>> Out; double A = 0, W = 0, Tq = 0, Flip = 1, Sent = 0; bool bDone = false; int Ms = 0;
			for (; Ms < 6000 && !bDone; Ms++) { T.See(A, Ms / 1000.0); double S = 0; if (Ms % 2 == 0) { if (!G.Update(.002, T.Speed, Most, [&] { Flip = -Flip; }, .002, Sent, T.Angle, 450, S)) bDone = true; Sent = S; Out.push_back({Ms + Late, S * Way * Flip}); } while (!Out.empty() && Out.front().first <= Ms) { Tq = Out.front().second * Most; Out.pop_front(); } const double Want = Amp * std::sin(Ms / 1000.0 * Hz * 2 * Pi + Ph) - Amp * std::sin(Ph); W += (Tq - Hold * 4 * (A - Want) * Pi / 180 - Hold * .25 * W - std::tanh(W * 8) * .12) / J * .001; A += W * .0573; if (Hold <= 0) Top = std::max(Top, std::abs(W * 57.3)); }
			Runs++; Must(bDone && Ms > 1000 && Ms < 5200, "the check takes its time", Ms); if (!G.bSure) Unsure++; else { if (Way * Flip != 1) Wrong++; LagLow = std::min(LagLow, G.Lag * 1000 - Late); LagHigh = std::max(LagHigh, G.Lag * 1000 - Late); }
		}
		std::printf("direction check: %d wrong and %d unsure of %d, a loose rim turns %.0f degrees a second at most, the delay is told to within %.0f to %.0f ms\n", Wrong, Unsure, Runs, Top, LagLow, LagHigh); Must(Wrong <= Runs / 100, "the wrong way", Wrong); Must(Unsure <= Runs * .08, "unsure", Unsure); Must(Top < 450, "spun up", Top);
	}
	// Pedals, paddles and the H-shifter: found by asking, read, kept and read back.
	{
		std::vector<GamePart> P(2); P[0].Id = "3670:0501"; P[0].bWheel = true; P[1].Id = "3670:0a02"; P[1].Axes = {0, 0, 0, 0, 0, 0, 0, 0}; WheelControls C = WheelControls::Usual(P[0]); Must(!C.Ready(), "pedals nobody has shown yet"); const auto Foot = [&](Knob K, size_t Axis, float Rest, float Down) { C.Ask(K, P); for (int I = 0; I < 40; I++) { P[1].Axes[Axis] = Rest + (Down - Rest) * float(I) / 39; P[0].Axes[0] = float(I) / 60; Must(!C.Watch(P), "too soon"); } bool bGot = false; for (int I = 0; I < 60 && !bGot; I++) { P[1].Axes[Axis] = Rest + (Down - Rest) * float(std::max(0, 39 - I)) / 39; bGot = C.Watch(P); } Must(bGot, "a pedal is found"); };
		Foot(Knob::Gas, 2, -1, 1); Foot(Knob::Brake, 1, 1, -.8f); C.Ask(Knob::Up, P); P[0].Buttons[13] = true; Must(C.Watch(P), "a paddle is found"); P[0].Buttons[13] = false; Must(C.Ready(), "ready"); WheelTaste T; T.Span = 900; T.Turns = 540; P[0].Axes[0] = .3f; P[1].Axes[2] = 0; P[1].Axes[1] = 1; WheelHands H = C.Read(P, T, false); Must(H.bHere && std::abs(H.Drive.Steer - .5) < .01, "steering", H.Drive.Steer); Must(std::abs(H.Drive.Throttle - .49) < .03 && H.Drive.Brake < .01, "pedals", H.Drive.Throttle, H.Drive.Brake); Must(H.Drive.Wheel.has_value() && !H.Drive.Gate, "a real wheel, no H-shifter");
		P[0].Buttons[13] = true; H = C.Read(P, T, false); Must(H.Pressed.size() == 1 && H.Pressed[0] == Knob::Up, "a paddle counts once"); Must(C.Read(P, T, false).Pressed.empty(), "and only once"); C.Map[size_t(Knob::Third)] = Bind{"3670:0a02", false, 3, 0, 1}; P[1].Buttons[3] = true; Must(C.Read(P, T, false).Drive.Gate == 3, "third gear"); P[1].Buttons[3] = false; Must(C.Read(P, T, false).Drive.Gate == 0, "between gears"); WheelControls D; Must(D.From(C.Write()) && D.Write() == C.Write(), "kept and read back"); Must(!D.From("rubbish\nsteer x axis 99 0 1") && D.Ready(), "rubbish changes nothing"); Must(!C.Read({}, T, false).bHere, "unplugged"); GamePart G; G.Id = "046d:c24f"; Must(WheelControls::Usual(G).Ready(), "a Logitech is ready at once");
		for (const auto& [Name, Most] : std::vector<std::pair<std::string, double>>{{"SIMAGIC Alpha EVO", 12}, {"Simagic Alpha", 15}, {"MOZA R9 Base", 9}, {"Logitech G29 Driving Force Racing Wheel USB", 2.3}, {"FANATEC CSL DD", 8}, {"", 2.3}}) { const WheelBase B = BaseOf(Name); const WheelTaste X = TasteFor(B); Must(std::abs(B.Most - Most) < .01 && X.Nm <= X.Most && X.Nm > 0, "a base by its name", B.Most, Most); }
	}
	Must(BaseOf("USB Joystick", "0483:0522").Most == 15 && TasteFor(BaseOf("Wheel Base", "3670:0500")).Nm == 8, "a Simagic known by its number alone");
	std::printf("%d checks, %d wrong\n", Checks, Bad); return Bad ? 1 : 0;
}
