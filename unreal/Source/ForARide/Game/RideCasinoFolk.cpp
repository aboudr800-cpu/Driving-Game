// The people of the casino who are not at a table, and what a big win does to the room: guests, waiter, guards and valet, the lights, the shout, the rope, the board of the biggest wins and the card. Where everybody is comes from Net/Crowd and the time of day alone, so friends see the same guests in the same places without a word about it.
#include "Components/LocalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/RideCasino.h"
#include "Game/RideStore.h"
#include "Game/RideUnits.h"
#include "HAL/IConsoleManager.h"

static TAutoConsoleVariable<int32> GuestsWanted(TEXT("ride.Guests"), 11, TEXT("How many guests the casino may have, 0 to 11; the waiter is the first of them"));
static double ClockOfGuests() { return double(FDateTime::UtcNow().GetTicks() - FDateTime(2026, 1, 1).GetTicks()) / double(ETimespan::TicksPerSecond); }
static double YawTo(const Ride::Vec& From, const Ride::Vec& To) { return FMath::Atan2(-(To.X - From.X), -(To.Z - From.Z)); }

Ride::Casino::Level FRideCasino::Card() const { return Ride::Casino::LevelOf(Purse ? Purse->Habits.Has.Played : 0); }
std::string FRideCasino::CardText() const { const auto L = Card(); const double Has = Purse->Habits.Has.Played; if (L == Ride::Casino::Level::Black) return "Black card"; return std::string(Ride::Casino::LevelName(L)) + (L == Ride::Casino::Level::Guest ? ", " : " card, ") + Ride::CasinoView::Dollars(int64(FMath::CeilToDouble(Ride::Casino::LevelFrom[size_t(L) + 1] - Has))) + " more in bets to " + Ride::Casino::LevelName(Ride::Casino::Level(uint8(L) + 1)); }
void FRideCasino::Counts(double Sum)
{
	if (!Purse || Sum <= 0) return; const auto Was = Card(); Purse->Habits.Has.Played += Sum; Purse->Earn(0); const auto Now = Card(); if (Now == Was) return; Hall->SetLevel(Now); Shout = std::string("Your card is now ") + Ride::Casino::LevelName(Now) + ": " + Ride::Casino::LevelGives(Now); Shouted = Time; if (Ears_) Ears_->Tell(Ride::Little::Win);
}
bool FRideCasino::Playing(int Machine) const { for (const auto& G : There) if (G.Machine == Machine) return true; return false; }

// Where the room looks: the machine, the table or the wheel of whoever has just won.
Ride::Vec FRideCasino::CheersAt() const
{
	const auto& Is = House->Is; if (Hall->CheerAt >= 0 && size_t(Hall->CheerAt) < Is.Machines.size()) { const auto& M = Is.Machines[size_t(Hall->CheerAt)]; return {M.X, M.Y + 1.4, M.Z}; } if (const int T = Hall->CheerAt - int(Is.Machines.size()); T >= 0 && size_t(T) < Is.Tables.size()) { const auto& Q = Is.Tables[size_t(T)]; return {Q.X, Q.Y + 1.3, Q.Z}; } if (CheerOn >= Ride::Casino::OnWheel) return {Is.Fortune.X, Is.Fortune.Y, Is.Fortune.Z}; return {Is.Stage.X, 1.5, Is.Stage.Z};
}

FRidePerson* FRideCasino::Bring(FSoul& S, int32 Nr, bool bGirl, int32 Suit)
{
	const bool bSoon = S.Body && S.Body->Soon(); if (S.bTried && !bSoon) return S.Body && *S.Body ? S.Body.Get() : nullptr; if (!bSoon) { if (Time - Brought < .35) return nullptr; Brought = Time; S.bTried = true; } // one after the other: a new person costs a moment
	if (!bSoon) S.Body = MakeUnique<FRidePerson>(); Ride::Self As; As.bGirl = bGirl; auto& Of = As.Is().Of; const auto Any = [Nr](int Of_, int Many) { uint32 H = uint32(Nr * 7919 + Of_ * 104729 + 77); H ^= H << 13; H ^= H >> 17; H ^= H << 5; return int(H % uint32(Many)); };
	if (Suit == 0) { static const int Tops[] = {0, 1, 3, 4, 0, 2}; Of = {Any(0, 6), Any(1, bGirl ? 6 : 4), Any(2, 6), bGirl ? 1 + Any(3, 2) : Any(3, 4), Any(4, 3) ? 3 : 4 /* long sleeves or a sweater, as for an evening out */, Tops[Any(5, 6)], Any(6, 2), bGirl ? 0 : Any(7, 2) * 2, 3 + Any(8, 3)}; }
	else Of = {Any(0, 6), bGirl ? 3 /* a bun */ : Any(1, 2), Any(2, 4), bGirl ? 1 : 0, 3, 0, 0, 0, Suit == 2 ? 7 : 4}; // the house wears black; its guards are tall
	return S.Body->Bring(Mine->GetWorld(), As, 40 + Nr) && *S.Body ? S.Body.Get() : nullptr;
}
void FRideCasino::Place(FRidePerson& Body, const Ride::Poser& Pose, const Ride::Vec& World, double Yaw) const { const double Cs = FMath::Cos(Yaw), Sn = FMath::Sin(Yaw); Ride::Frame3 B; B.At = World; B.Right = {Cs, 0, -Sn}; B.Up = {0, 1, 0}; B.Out = {Sn, 0, Cs}; Body.Show(true); Body.Headless(false); Body.Move(Pose, B); }

void FRideCasino::Folk(float Seconds, const FVector& Eye)
{
	const auto& Is = House->Is; const Ride::Vec Me = Ride::FromUnreal(Eye); const double Far = House->Far(Me), Hour = ClockOfGuests(), Dt = double(Seconds); There.clear(); if (Far > 60) { for (FSoul& S : Souls) S = FSoul(); for (FSoul& S : GuardBody) S = FSoul(); ValetBody = FSoul(); Fewer = 0; Slow = 0; House->Company({}, Me); return; }
	// Too many people for this computer: after a while below 57 pictures a second one guest fewer, though never less than four of them.
	if (Dt > 0 && Dt < .2) Pace += (Dt - Pace) * .03; const int32 Wanted = FMath::Clamp(GuestsWanted.GetValueOnGameThread(), 0, int32(Crowd->Count())); if (Far < 40 && Pace > 1 / 57. && Trying == ETry::Not) Slow += Dt; else Slow = FMath::Max(0., Slow - Dt); if (Slow > 6) { Slow = 2; if (Wanted - Fewer > 4) Fewer++; } const int32 Many = FMath::Max(FMath::Min(Wanted, 4), Wanted - Fewer);
	const double Cheer = Hall->Cheer < 6 ? FMath::Clamp(FMath::Min(Hall->Cheer - .35, 6 - Hall->Cheer) / .6, 0., 1.) : 0; const Ride::Vec Won = CheersAt(), Eyes = House->ToHouse(Me); if (Souls.Num() < int32(Crowd->Count())) Souls.SetNum(int32(Crowd->Count())); std::vector<Ride::Vec> Stand; // what follows is in the house's measure
	for (int32 K = 0; K < Souls.Num(); K++)
	{
		FSoul& S = Souls[K]; if (K >= Many || Trying == ETry::Guests || Trying == ETry::People) { if (S.Body) S.Body->Show(false); continue; } Ride::Casino::Service::Now_ Brings; if (Waits && K == int32(Crowd->Waiter())) Brings = Waits->At(Hour); Ride::Casino::Guest G = Brings.bOn ? Brings.G : Crowd->At(size_t(K), Hour);
		if (G.Machine >= 0 && Hall->At(size_t(G.Machine)).Who) { const double B = .85 * G.Down; G.At = G.At + Ride::Vec{FMath::Sin(G.Yaw) * B, 0, FMath::Cos(G.Yaw) * B}; G.Down = 0; G.Machine = -1; G.Is = Ride::Casino::Doing_::Stands; } // a player sits there: the guest stands behind the chair and watches
		There.push_back(G); if (G.Speed < .05 && G.Down < .05) Stand.push_back(House->ToWorld(G.At)); const Ride::Vec At = House->ToWorld(G.At); const double Away = (Ride::ToUnreal(At) - Eye).Size() / 100; if (Away > 55) { if (S.Body) S.Body->Show(false); continue; } FRidePerson* Body = Bring(S, K, K % 2 == 1, G.bWaiter ? 1 : 0); if (!Body) continue;
		const bool bStill = G.Speed < .05 && G.Down < .05 && !G.bWaiter; double Yaw = G.Yaw; S.Turns = FMath::FInterpTo(S.Turns, bStill && Cheer > 0 ? FMath::Clamp(FMath::UnwindRadians(YawTo(G.At, Won) - G.Yaw), -1.3, 1.3) : 0., Dt, 3.5); if (bStill) Yaw += S.Turns; // whoever stands turns towards it, the others turn their heads
		Ride::Vec Look{.9 * FMath::Sin(Time * .21 + K * 2.1), 1.45, -3}; const auto Seen = [&](const Ride::Vec& P) { const Ride::Vec D = P - G.At; const double Cs = FMath::Cos(Yaw), Sn = FMath::Sin(Yaw); return Ride::Vec{D.X * Cs - D.Z * Sn, D.Y, D.X * Sn + D.Z * Cs}; }; if (G.Machine >= 0) Look = {0, 1.32, -1}; const Ride::Vec Mine_ = Seen(Eyes); if (G.Machine < 0 && G.Speed < .3 && Mine_.Z < -.3 && Mine_.Length() < 2.6 && FMath::Sin(Time * .5 + K) > -.3) Look = Mine_; if (Cheer > 0) { const Ride::Vec W = Seen(Won); Look = Look + (W - Look) * Cheer; }
		Ride::Poser Pose(*Body->Rest()); const Ride::Frame3 Held = Ride::PoseIn(Pose, Ride::InRoom(uint8(G.Is)), {G.Phase, G.Speed, 0, 0}, G.Down, Hour + K * 7.3, G.bWaiter ? Brings.Reach : Cheer, Look); Place(*Body, Pose, At, House->Is.Yaw + Yaw); if (G.bWaiter) { Lips[size_t(Speaker::Waiter)] = {At + Ride::Vec{0, 1.6, 0}, true}; Body->Talk(Mouth(Speaker::Waiter, Eye)); } if (G.Is != Ride::Casino::Doing_::Glass && G.Is != Ride::Casino::Doing_::Tray) continue;
		const double T = House->Is.Yaw + Yaw, Cs = FMath::Cos(T), Sn = FMath::Sin(T); const auto Out = [&](const Ride::Vec& V) { return Ride::Vec{V.X * Cs + V.Z * Sn, V.Y, V.Z * Cs - V.X * Sn}; }; const auto Lay_ = [&](FMany& M, const Ride::Vec& P, const Ride::Frame3& F, double Size = 1) { M.At.Add(FTransform(FMatrix(-Ride::WayToUnreal(Out(F.Out)), Ride::WayToUnreal(Out(F.Right)), Ride::WayToUnreal(Out(F.Up)), FVector::ZeroVector).ToQuat(), Ride::ToUnreal(At + Out(P)), FVector(Size))); M.Which.Add(0); };
		if (G.Is == Ride::Casino::Doing_::Glass) Lay_(Glasses, Held.At, Held, .88 /* as wide as the hand holds it */); else { Ride::Frame3 F; F.Right = {1, 0, 0}; F.Up = {0, 1, 0}; F.Out = {0, 0, 1}; Lay_(Trays, Held.At, F); for (int I = 0; I < 3; I++) Lay_(Glasses, Held.At + Ride::Vec{.095 * FMath::Cos(I * 2.1 + .4), .005, .095 * FMath::Sin(I * 2.1 + .4)}, F); if (const int B = Brings.Carries; B >= 1 && B <= 6) { const Ride::Frame3 H = Ride::Offered(Pose); Lay_(Served[B - 1], Brings.bHands ? H.At - Ride::Vec{0, B < 4 ? .045 : 0., 0} : Held.At + Ride::Vec{0, .005, 0}, F); } }
	}
	for (size_t K = 0; K < Is.Guards.size() && K < 4; K++)
	{
		const auto& W = Is.Guards[K]; const Ride::Vec P{W.X, W.Y, W.Z}, At = House->ToWorld(P); Stand.push_back(At); if (Trying == ETry::People) { if (GuardBody[K].Body) GuardBody[K].Body->Show(false); continue; } FRidePerson* Body = Bring(GuardBody[K], 20 + int32(K), false, 2); if (!Body) continue; const double Cs = FMath::Cos(W.Turn), Sn = FMath::Sin(W.Turn); const auto Seen = [&](const Ride::Vec& O) { const Ride::Vec D = O - P; return Ride::Vec{D.X * Cs - D.Z * Sn, D.Y, D.X * Sn + D.Z * Cs}; };
		Ride::Vec Look{1.6 * FMath::Sin(Time * .17 + double(K) * 2), 1.55, -3}; if (const Ride::Vec M = Seen(Eyes); M.Z < 0 && M.Length() < 5) Look = M; Ride::Poser Pose(*Body->Rest()); Ride::PoseIn(Pose, Ride::InRoom::Guard, {}, 0, Time + double(K) * 5, 0, Look); Place(*Body, Pose, At, Is.Yaw + W.Turn); GuardLips[K] = {At + Ride::Vec{0, 1.66, 0}, true}; Body->Talk(int(K) == GuardTalks ? Mouth(Speaker::Guard, Eye) : 0);
	}
	if (Is.bValet) // at the desk outside, on the way to a car or from it, or behind its wheel
	{
		using N = Ride::Casino::Valet::Now_; const N Now = Valet.Now(); const Ride::Vec Desk{Is.Valet.X, Is.Ground, Is.Valet.Z}; const double Home = Is.Valet.Turn + Ride::Pi; Ride::Vec P = Desk; double Yaw = Home, Fast = 0; bool bHere = !bTheirs && !Valet.Drives(); const auto Goes = [&](const Ride::Vec& From, const Ride::Vec& To, double Of, double Long) { const double Q = FMath::Clamp(Of / Long, 0., 1.), L = (To - From).Length(); P = From + (To - From) * (Q * Q * (3 - 2 * Q)); Fast = 6 * Q * (1 - Q) * L / Long; if (L > .1 && Fast > .15) Yaw = YawTo(From, To); };
		if (Now == N::Walks || Now == N::Back) { Ride::Vec Door = House->ToHouse(CarDoor); Door.Y = Is.Ground; const bool bFar = (Door - Desk).Length() > 14; if (bFar) { Door = Desk + (Door - Desk).Unit() * 13; Door.Y = Is.Ground; } if (Now == N::Back) Goes(Door, Desk, Valet.Since, 2); else Goes(Desk, Door, Valet.Since, bFar ? 4.5 : 3.2); }
		else if (Now == N::Parked && Valet.Since < Returns) { bHere = Valet.Since > Returns - 5; Goes(Desk + Ride::Vec{House->ToHouse(CarAt).X < 0 ? -10. : 10., 0, 3}, Desk, Valet.Since - Returns + 5, 5); } // back on foot from where the car stands
		Paces += Fast * Dt / (.4 + .245 * FMath::Max(Fast, .5)); if (bHere && Fast < .05) Stand.push_back(House->ToWorld(P)); if (!bHere) { if (ValetBody.Body && !Valet.Drives() && !bTheirs) ValetBody.Body->Show(false); }
		else if (FRidePerson* Body = Bring(ValetBody, 30, false, 1)) { const double Cs = FMath::Cos(Yaw), Sn = FMath::Sin(Yaw); const Ride::Vec D = Eyes - P; const Ride::Vec M{D.X * Cs - D.Z * Sn, D.Y, D.X * Sn + D.Z * Cs}; Ride::Poser Pose(*Body->Rest()); Ride::PoseIn(Pose, Fast > .15 ? Ride::InRoom::Walks : Ride::InRoom::Guard, {Paces, Fast, 0, 0}, 0, Time, 0, Fast < .15 && M.Z < 0 && M.Length() < 7 ? M : Ride::Vec{.6 * FMath::Sin(Time * .23), 1.5, -4}); Place(*Body, Pose, House->ToWorld(P), Is.Yaw + Yaw); Lips[size_t(Speaker::Valet)] = {House->ToWorld(P) + Ride::Vec{0, 1.6, 0}, true}; Body->Talk(Mouth(Speaker::Valet, Eye)); }
	}
	House->Company(Stand, Me);
}

// ---- The waiter at the table (Net/Service): he asks, one chooses with the wheel, he brings it, and it is paid as it is handed over.
double FRideCasino::Costs(int What) const { static constexpr double Bar[] = {9, 9, 8, 14, 16, 15}; return What == Ride::Casino::Service::Smokes ? 15 : What < 1 || What > 6 || Card() >= Ride::Casino::Level::Silver ? 0 : Bar[What - 1]; }
void FRideCasino::Hand(int What)
{
	Ride::Pockets& Has = Purse->Habits.Has; const double Sum = Costs(What); if (Has.Cash < Sum) return; Purse->Earn(-Sum); if (What == Ride::Casino::Service::Smokes) { Has.Cigarettes += 20; Has.bLighter = true; if (Ears_) Ears_->Tell(Ride::Little::Paper); return; }
	Purse->Habits.Served(What - 1); Purse->Reach(); if (Ears_) Ears_->Tell(What > 3 ? Ride::Little::Glass : Ride::Little::BottleOut, .7);
}
void FRideCasino::Waiting(double Dt)
{
	if (!Waits || !Purse) return; using S = Ride::Casino::Service; const double T = ClockOfGuests(); const Ride::Habits& H = Purse->Habits; Waits->Me(Hall->Me(), bDesk ? House->Table() : -1, FMath::Max(0, House->Chair()), !(H.There().bGlass && H.There().Left > .02) && H.InHand() != 1); if (bCalls && bDesk && !Waits->Comes()) Waits->Call(); bCalls = false;
	bOrders = Waits->Asks(T); if (bOrders) { Order = ((Order + OrderBy) % 8 + 8) % 8; if (bYes || bNo) { const int What = bNo ? S::No : Order + 1; if (What < S::No && Purse->Habits.Has.Cash < Costs(What)) { if (Ears_) Ears_->Tell(Ride::Little::Beep); } else { Waits->Say(What, T); bOrders = false; } } } OrderBy = 0; bYes = bNo = false;
	Waits->Step(T, Dt); for (const S::Event& E : Waits->Out) switch (E.What) { case S::Is::Asks: Tells(Speaker::Waiter, "ask", 5); break; case S::Is::Goes: Tells(Speaker::Waiter, "bring", 3); break; case S::Is::NoOne: Tells(Speaker::Waiter, "no", 3); break; case S::Is::Here: Tells(Speaker::Waiter, "here", 3); break; case S::Is::Gives: if (E.bMine) Hand(E.Answer); break; } Waits->Out.clear();
}

// ---- What they say
void FRideCasino::Counted(int Which, double Bet_, double Ends) { if (!Purse) return; class Ride::Casino::Tally T; T.Read(Purse->Habits.Has.Tally); if (Bet_ >= 0) T.Bets(Which, Bet_); if (Ends != 0) T.Ends(Which, Ends); Purse->Habits.Has.Tally = T.Text(); Purse->Earn(0); }
double FRideCasino::Mouth(Speaker S, const FVector& Eye) const { return Mouths && Lips[size_t(S)].bHere && (Ride::ToUnreal(Lips[size_t(S)].At) - Eye).SizeSquared() < 900 * 900 ? Mouths->Mouth(size_t(S)) : 0; } // from further off nobody sees lips
void FRideCasino::Chat(float Seconds, const FVector& Eye, const FVector& Right)
{
	if (!Banter || !Mouths) return; const auto Away = [&](const FLips& L) { return L.bHere && bWalks_ ? FMath::Sqrt(FMath::Square(L.At.X - Feet.X) + FMath::Square(L.At.Z - Feet.Z)) + 2 * FMath::Max(0., FMath::Abs(L.At.Y - 1.6 - Feet.Y) - 1) : 99.; }; using N = Ride::Casino::Valet::Now_; const N Now = Valet.Now();
	if (!Seated()) { Banter->Meets(Speaker::Bar, Away(Lips[size_t(Speaker::Bar)]), 2.4); Banter->Meets(Speaker::Cash, Away(Lips[size_t(Speaker::Cash)]), 2.4); Banter->Meets(Speaker::Waiter, Away(Lips[size_t(Speaker::Waiter)]), 1.7); if (Now == N::Free) Banter->Meets(Speaker::Valet, Away(Lips[size_t(Speaker::Valet)]), 3.6); }
	if (Now != ValetWas) { if (Now == N::Back && ValetWas == N::Fetches) Tells(Speaker::Valet, "back", 4); ValetWas = Now; }
	// The guard by the rope knows who may go in; the others only say hello.
	int Rope = -1; double Best = 5; const auto& Is = House->Is; for (int K = 0; K < int(Is.Guards.size()) && K < 4; K++) if (const double D = FMath::Sqrt(FMath::Square(Is.Guards[size_t(K)].X - .5 * (Is.GateX0 + Is.GateX1)) + FMath::Square(Is.Guards[size_t(K)].Z - Is.GateZ)); Is.GateX1 > Is.GateX0 && D < Best) { Best = D; Rope = K; }
	if (!Seated()) for (int K = 0; K < int(Is.Guards.size()) && K < 4; K++) Banter->Meets(Speaker::Guard, House->Behind(Feet) ? 99. : Away(GuardLips[K]), K == Rope ? 2.2 : 2.8, K, K == Rope ? (House->bGate ? "gold" : "rope") : "hello");
	Banter->Step(*Tables, double(Seconds)); for (const Ride::Casino::Banter::Said& O : Banter->Out)
	{
		if (O.By == Speaker::Guard) GuardTalks = O.Where & 3; const FLips& From = O.By == Speaker::Guard ? GuardLips[GuardTalks] : Lips[size_t(O.By)]; if (!From.bHere) continue; if (O.By == Speaker::Guard) Lips[size_t(O.By)] = From; const double Far = (Ride::ToUnreal(From.At) - Eye).Size() / 100; if (Far > 20) continue; Mouths->Say(size_t(O.By), Lines_->Take(O.Line));
		const bool bTable = O.By <= Speaker::Craps, bMine = bTable && Seated() && Slot() < 0 && House->Table() == O.Where; if (Seated() ? bMine || (O.By == Speaker::Waiter && Waits && Waits->Comes()) : Far < (bTable ? 2.6 : 3.8) && O.By != Speaker::Valet) { const auto& L = Lines_->Lines[size_t(O.Line)]; Speaks = Ride::Casino::SpeakerTitle(O.By); Words_ = L.Words; Spoke = Time; SpokeFor = L.Long; } // what the valet says stands on the screen anyway
	}
	Banter->Out.clear(); for (size_t K = 0; K < size_t(Speaker::Count); K++) if (Mouths->Talks(K)) { const FVector To = Ride::ToUnreal(Lips[K].At) - Eye; Mouths->Place(K, To.Size() / 100, FVector::DotProduct(To.GetSafeNormal(), Right)); } for (FLips& L : Lips) L.bHere = false; for (FLips& L : GuardLips) L.bHere = false;
}

// ---- The car one came in. The player's own car is driven by its own driving model all the while; only the hands are the valet's.
void FRideCasino::CarIs(const Ride::CarPhysics& Own, const std::vector<Ride::NearCar>& Theirs, bool bWalks) { Car_ = &Own; CarAt = Own.Pos; CarDoor = Own.Pos + Own.Right * (Own.S.Eye[0] < 0 ? -1.35 : 1.35); Cars_.clear(); for (const Ride::NearCar& N : Theirs) Cars_.push_back(N.Pos); bWalks_ = bWalks; if (!bWalks && Valet.Has()) Valet.Off(); }
bool FRideCasino::Valets(Ride::Input& In, const Ride::CarPhysics& Own)
{
	if (!House || !Valet.Has()) return false; if (!bWalks_ || House->Far(Own.Pos) > 130) { Valet.Off(); return false; } std::vector<Ride::Vec> Way = Cars_; Way.insert(Way.end(), Feet_.begin(), Feet_.end()); In = Valet.Step(*House, Own, Way, Ride::StepTime); return Valet.Drives();
}
FRidePerson* FRideCasino::ValetFor(bool bFriend, const Ride::Vec& Car) { if (!House || !House->Is.bValet || House->Far(Car) > 130) return nullptr; if (bFriend) { bTheirs = !Valet.Has(); return bTheirs ? Bring(ValetBody, 30, false, 1) : nullptr; } bTheirs = false; return Valet.Drives() ? Bring(ValetBody, 30, false, 1) : nullptr; }
void FRideCasino::AskValet()
{
	using N = Ride::Casino::Valet::Now_; const auto Says = [this](const char* What, const char* Aloud) { ValetSays = What; ValetSaid = Time; Tells(Speaker::Valet, Aloud); }; if (!Car_ || bTheirs || (Valet.Has() && Valet.Now() != N::Parked) || (Valet.Now() == N::Parked && Valet.Since < Returns)) { Says("One moment, please", "moment"); return; }
	if (Valet.Now() == N::Parked) { if (Valet.Fetch(*House, *Car_, Cars_)) { if (Ears_) Ears_->Tell(Ride::Little::Keys); Says("Your car is on its way", "coming"); } else Says("Something stands in the way of your car", "blocked"); return; }
	if (const char* Not = Ride::Casino::Valet::May(*House, *Car_); *Not) { Says(Not, "no"); return; } const bool bBlack = Card() == Ride::Casino::Level::Black; if (!Valet.Take(*House, *Car_, bBlack, Cars_)) { Says("There is no room to turn your car just now", "noroom"); return; } if (Ears_) Ears_->Tell(Ride::Little::Keys); Says(bBlack ? "Your place by the door is ready" : "We take good care of it", bBlack ? "black" : "takes");
}

// ---- Somebody has won a lot: the lights around the place beat, the lamp over it flashes, everybody hears of it.
void FRideCasino::Feast(float Seconds, const FVector& Eye, const FVector& Right)
{
	const double T = Hall->Cheer; const bool bOn = T < 6; if (bOn && !bGlows) { bGlows = true; const Ride::Vec W = House->ToWorld(CheersAt()); for (FGlow& G : Glows) G.bNear = (G.At - W).Length() < 8; if (Flash) { Flash->SetWorldLocation(Ride::ToUnreal(W + Ride::Vec{0, 1.1, 0})); Flash->SetVisibility(true); } }
	if (!bGlows) return; const double Fades = FMath::Clamp(6 - T, 0., 1.), Beat = Fades * (.5 - .5 * FMath::Cos(T * 2 * Ride::Pi * 1.6)); for (FGlow& G : Glows) if (G.bNear) if (ULocalLightComponent* L = G.Lamp.Get()) L->SetIntensity(bOn ? G.Was * float(1 + .9 * Beat - .25 * Fades) : G.Was); // slower than three times a second, so that it hurts nobody
	if (Flash) { Flash->SetIntensity(float(bOn ? 260 * Beat : 0)); if (!bOn) Flash->SetVisibility(false); } if (!bOn) bGlows = false;
	if (bOn && T < 2.5 && Time - Claps > .11) { Claps = Time; const int32 K = FMath::RandRange(0, FMath::Max(0, int32(There.size()) - 1)); if (There.size() && !There[size_t(K)].bWaiter && There[size_t(K)].Speed < .3) Tell(Ride::Little::Clap, There[size_t(K)].At + Ride::Vec{0, 1.2, 0}, Eye, Right, .9); } // hands that clap, here and there
}
void FRideCasino::Ropes(bool bFirst)
{
	const bool bOpen = Hall->Best() >= Ride::Casino::Level::Gold || (bWalks_ && House->Behind(Feet)); if (!bFirst && bOpen == House->bGate) return; House->bGate = bOpen; for (const auto& A : Shut) if (AActor* O = A.Get()) O->SetActorHiddenInGame(bOpen); for (const auto& A : Loose) if (AActor* O = A.Get()) O->SetActorHiddenInGame(!bOpen); // a friend with a gold card who leaves shuts nobody in
}
void FRideCasino::WinRows(double Far)
{
	const auto& W = House->Is.Wins; if (!House->Is.bWins || Far > 32) return; const double Cs = FMath::Cos(W.Turn), Sn = FMath::Sin(W.Turn);
	const auto Say = [&](const std::string& Text, double X, double Y, double Wide) { for (size_t I = 0; I < Text.size(); I++) { const char C = Text[I] >= 'a' && Text[I] <= 'z' ? char(Text[I] - 32) : Text[I]; const int Is = C == '$' ? 47 : C == ',' ? 48 : C >= '0' && C <= '9' ? 37 + C - '0' : C >= 'A' && C <= 'Z' ? 50 + C - 'A' : C == '.' ? 76 : C == '-' ? 77 : -1; if (Is < 0) continue; const double Q = X + double(I) * Wide; Put(Tiles, {W.X + Q * Cs + .118 * Sn, Y, W.Z - Q * Sn + .118 * Cs}, W.Turn, Wide, Is); } };
	const auto& Best = Hall->Board.Best; for (size_t K = 0; K < Best.size() && K < 8; K++) { const double Y = W.Y + 1.62 - .435 - double(K) * .139; std::string Sum = "$" + std::to_string(Best[K].Sum); for (int I = int(Sum.size()) - 3; I > 1; I -= 3) Sum.insert(size_t(I), ","); const double Wide = Sum.size() > 11 ? .8 / double(Sum.size()) : .08; const size_t Room = size_t(FMath::Max(3., (1.62 - double(Sum.size()) * Wide) / .08)); Say(Best[K].Name.substr(0, FMath::Min(Room, size_t(12))), -1.18, Y, .08); Say(Sum, .52 - double(Sum.size()) * Wide, Y, Wide); Say(Ride::Casino::WinName(Best[K].On), .62, Y, .07); }
}
void FRideCasino::OpenFolk(AActor* Owner)
{
	Crowd = std::make_unique<Ride::Casino::Crowd>(*House); Waits = std::make_unique<Ride::Casino::Service>(*House, *Crowd); bOrders = bYes = bNo = bCalls = false; OrderBy = 0;
	Waits->Tell = [this](const Ride::Casino::Visit& V) { Hall->Serve([&V](Ride::Packer& P) { P.Whole(uint64_t(V.Table), 1); P.Whole(uint64_t(V.Chair), 1); P.Whole(uint64_t(V.Answer), 1); P.Exact(V.Begin); P.Exact(V.AnswerAt); }); }; Hall->OnServe = [this](uint64_t Who, Ride::Reader& R) { Ride::Casino::Visit V; V.Who = Who; V.Table = int(R.Whole(1)); V.Chair = int(R.Whole(1)); V.Answer = int(R.Whole(1)); V.Begin = R.Exact(); V.AnswerAt = R.Exact(); if (R.Done() && Waits) Waits->Heard(Who, V, ClockOfGuests()); };
	Hall->Board.Read(Purse->Habits.Has.Wins); KnownWins = Hall->Board.Best; Hall->SetLevel(Card()); Souls.SetNum(int32(Crowd->Count())); // the guests keep their ways whether the rope is off or not
	Hall->OnBig = [this](const Ride::Casino::BigWin& W, int M) { CheerOn = W.On; const bool bPot = M >= 0 && size_t(M) < Hall->Count() && Hall->At(size_t(M)).Pot > 0; Shout = (bOwn ? std::string("You") : W.Name) + (W.On >= Ride::Casino::OnCar ? std::string(" won the ") + Ride::Casino::WinName(W.On) + "!" : (bPot ? " hit the jackpot, " : " won ") + Ride::CasinoView::Dollars(W.Sum)) + (bPot || W.On >= Ride::Casino::OnCar ? "" : std::string(" ") + (W.On == Ride::Casino::OnWheel ? "on the big wheel" : W.On == Ride::Casino::OnSlots ? "on the slots" : "at " + std::string(Ride::Casino::WinName(W.On)))); Shouted = Time; if (Banter && M >= int(Hall->Count()) && size_t(M) < Hall->Count() + Tables->Count()) Tells(Banter->At(size_t(M) - Hall->Count()), "big", 7); if (!bOwn && Ears_ && House->Inside(Feet)) Ears_->Tell(W.Sum >= Ride::Casino::WinCheered ? Ride::Little::WinBig : Ride::Little::Win, .5); };
	Hall->Decided = [this](size_t K, Ride::Casino::Chips Bet_, Ride::Casino::Chips Sum) { Counted(Ride::Casino::Tally::AtSlots, double(Bet_), double(Sum - Bet_)); Counts(double(Bet_)); Wins(Sum, Ride::Casino::OnSlots, int(K)); }; Tables->Played = [this](size_t K, Ride::Casino::Chips Sum) { Counted(int(Tables->Kind(K)), double(Sum), 0); Counts(double(Sum)); }; Tables->Ends = [this](size_t K, Ride::Casino::Chips Sum) { Counted(int(Tables->Kind(K)), -1, double(Sum)); }; Tables->Won = [this](size_t K, Ride::Casino::Chips Sum) { Wins(Sum, uint8(Tables->Kind(K)), int(Hall->Count() + K)); };
	for (TActorIterator<AActor> A(Owner->GetWorld()); A; ++A)
	{
		if (!A->ActorHasTag(TEXT("RideCasino"))) continue; if (A->ActorHasTag(TEXT("CasinoGateShut"))) Shut.Add(*A); if (A->ActorHasTag(TEXT("CasinoGateOpen"))) Loose.Add(*A); if (ULocalLightComponent* L = A->FindComponentByClass<ULocalLightComponent>()) { const Ride::Vec At = Ride::FromUnreal(A->GetActorLocation()); if (House->Inside(At)) Glows.Add({L, L->Intensity, At, false}); }
	}
	Flash = NewObject<UPointLightComponent>(Owner); Flash->SetupAttachment(Owner->GetRootComponent()); Flash->SetUsingAbsoluteLocation(true); Flash->SetIntensityUnits(ELightUnits::Candelas); Flash->SetIntensity(0); Flash->SetAttenuationRadius(700); Flash->SetSourceRadius(12); Flash->SetUseTemperature(true); Flash->SetTemperature(2900); Flash->SetCastShadows(false); Flash->SetVisibility(false); Flash->RegisterComponent(); FindLamps(Owner); Ropes(true);
}
void FRideCasino::Wins(Ride::Casino::Chips Sum, uint8 On, int Machine) { bOwn = true; Hall->Tell(Sum, On, Today(), Machine); bOwn = false; }
void FRideCasino::ShutFolk()
{
	LampsBack(); for (FGlow& G : Glows) if (ULocalLightComponent* L = G.Lamp.Get(); L && bGlows) L->SetIntensity(G.Was); Glows.Reset(); bGlows = false; if (Flash) { Flash->DestroyComponent(); Flash = nullptr; } Souls.Reset(); for (FSoul& S : GuardBody) S = FSoul(); ValetBody = FSoul(); Valet.Off(); if (Hall) Hall->OnServe = nullptr; Waits.reset(); Crowd.reset(); There.clear(); Shut.Reset(); Loose.Reset(); Shout.clear(); ValetSays.clear(); Car_ = nullptr; Cars_.clear(); Feet_.clear(); bTheirs = false; Fewer = 0; Slow = 0;
}
void FRideCasino::ShowFolk(float Seconds, const FVector& Eye, const FVector& Right, double Far)
{
	if (Hall->Board.Best != KnownWins) { KnownWins = Hall->Board.Best; Purse->Habits.Has.Wins = Hall->Board.Text(); Purse->Earn(0); } Ropes(false); if (Far < 60) Waiting(double(Seconds)); Folk(Seconds, Eye); if (Far < 60) Feast(Seconds, Eye, Right); WinRows(Far); bTheirs = false; // a friend's car says so again with the next picture
}
