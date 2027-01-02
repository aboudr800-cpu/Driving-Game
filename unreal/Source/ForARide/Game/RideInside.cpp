#include "Game/RideInside.h"
#include "UI/Pace.h"
#include "Async/Async.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Game/RideMood.h"
#include "Game/RideParty.h"
#include "Game/RideUnits.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformApplicationMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/RideSound.h"

static FString Own() { return FString(FPlatformProcess::UserDir()) / TEXT("For a Ride/Music"); } static FString Links() { return FPaths::ProjectSavedDir() / TEXT("Music.txt"); }
void FRideInside::Open(AActor* Owner, UStaticMeshComponent* InBody, UStaticMeshComponent* Glass, UStaticMeshComponent* InWheel, UStaticMeshComponent* DoorL, UStaticMeshComponent* DoorR, Ride::Choices& Mine, URideSound* InEars)
{
	Kept = &Mine; Ears = InEars; Body = InBody; Wheel = InWheel; Door[0] = DoorL; Door[1] = DoorR; Cabin.Open(Owner, InBody, Glass, InWheel, DoorL, DoorR); Dash.Music = &Box; Dash.Lights = &State; Dash.Window = &Pane; Dash.Tone = &Mine.Tone; Dash.Do = [this](const std::string& What) { if (Do) Do(What); };
	Dash.Add = [this](const std::string& Tab) { Dash.Tell(AddTape(Tab)); }; // a link that has been copied is all it takes
	Tube.Open(Owner->GetWorld()); Theirs.Open(Owner->GetWorld()); Box.Luck = uint32(FMath::Rand()) | 1; Box.Volume = Mine.Music; { FString Old; FFileHelper::LoadFileToString(Old, *Links()); Box.Read(TCHAR_TO_UTF8(*Old)); } Box.Keep = [this] { if (Kept) Kept->Music = Box.Volume; FFileHelper::SaveStringToFile(FString(UTF8_TO_TCHAR(Box.Text().c_str())), *Links(), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM); };
	Box.Out = [this](Ride::Jukebox::Tell_ What, const Ride::Track& T, double V) { using W = Ride::Jukebox::Tell_; if (!Ears.IsValid()) return; Ride::Radio& R = Ears->Music()->Mine; if (What == W::File) { R.bOn = true; LoadTape(UTF8_TO_TCHAR(T.File.c_str())); } else if (What == W::Video || What == W::Stop || What == W::Pause) R.bOn = false; else if (What == W::Resume) R.bOn = Box.Source != Ride::From::Tube; else if (What == W::Seek && Box.Source != Ride::From::Tube) R.Seek(V);
		const bool bTube = Box.Source == Ride::From::Tube; if (What == W::File) Tube.Stop(); else if (What == W::Video) Tube.Play(T.Id, T.Id.empty() ? T.List : std::string()); else if (What == W::Stop) Tube.Stop(); else if (bTube && (What == W::Pause || What == W::Resume)) Tube.Pause(What == W::Pause); else if (bTube && What == W::Seek) Tube.Seek(V); else if (What == W::NextVideo) Tube.Skip(1); else if (What == W::LastVideo) Tube.Skip(-1); };
}
void FRideInside::Close() { Cabin.Close(); Tube.Close(); Theirs.Close(); Kept = nullptr; Box.Out = nullptr; Box.Keep = nullptr; Ears = nullptr; Body = Wheel = Door[0] = Door[1] = nullptr; }
void FRideInside::Fit(const FString& Folder, const FString& CarId, const Ride::Doors& Doors)
{
	CarId_ = TCHAR_TO_UTF8(*CarId); if (Kept) State.Take(CarId_, Kept->Cabins[size_t(Kept->Car)]); Cabin.Fit(Folder, CarId, Doors, true); const Ride::CabinPlaces* const P = Cabin.Places(); Hand.Fit(P); Glow.Fit(P); Dash.Fit(CarId_, P && P->bRight); Look = 0; Bend = 0; Pane = Ride::PowerWindow(); Pads = Ride::PaddlePair(); Miles = 0; CoverOf.clear();
}

std::string FRideInside::AddTape(const std::string& Tab) { if (Tab == "mine") { FPlatformProcess::ExploreFolder(*Own()); bFound = false; return "Put your MP3s in there"; } FString Text; FPlatformApplicationMisc::ClipboardPaste(Text); return Box.AddLink(TCHAR_TO_UTF8(*Text)) ? "Added" : "Copy a YouTube link first"; }
// The player's songs and the ones that come with the game.
void FRideInside::Find()
{
	bFound = true; IFileManager::Get().MakeDirectory(*Own(), true); const auto From = [](const FString& Dir, std::vector<Ride::Track>& Into) { const std::vector<Ride::Track> Old = MoveTemp(Into); Into.clear(); TArray<FString> All; IFileManager::Get().FindFiles(All, *(Dir / TEXT("*.mp3")), true, false); All.Sort(); for (const FString& F : All) { const Ride::Song S = Ride::SongFrom(TCHAR_TO_UTF8(*F)); Ride::Track T; T.Title = S.Title; T.Artist = S.Artist; T.File = TCHAR_TO_UTF8(*(Dir / F)); for (const Ride::Track& O : Old) if (O.File == T.File) T = O; Into.push_back(T); } }; From(Own(), Box.Mine); From(FPaths::ProjectDir() / TEXT("Import/Music"), Box.Radio); Box.Touch();
}
void FRideInside::LoadTape(const FString& File) { const TSharedPtr<Ride::Radios> All = Ears->Music(); int32 Nr; { const FScopeLock L(&Queue->Door); Nr = ++Queue->Newest; } Loads = Async(EAsyncExecution::ThreadPool, [All, File, Nr, Of = Queue]() { TArray64<uint8> B; const bool bRead = FFileHelper::LoadFileToArray(B, *File); const FScopeLock L(&Of->Door); if (Of->Newest != Nr) return true; return bRead && All->Mine.Load({B.GetData(), B.GetData() + B.Num()}); }); } // off the game's own thread: a song is several MB. Whoever skips quickly has several on the way, and only the last one counts
// A party at the player's own house: the music that is on goes on there, or the next song; only what their friends can be sent, so no video.
void FRideInside::Dance(bool bNext)
{
	if (Box.Source == Ride::From::Tube || !Box.Started()) { const Ride::From S = !Box.Radio.empty() ? Ride::From::Radio : Ride::From::Mine; if (!Box.Of(S).empty()) Box.Play(S, S == Ride::From::Radio && Kept ? Kept->Song % int(Box.Radio.size()) : 0); } else if (bNext) Box.Go(1); else if (!Box.bPlays) Box.Toggle();
}
void FRideInside::Tunes(const FNow& N)
{
	if (!bFound) { Find(); if (!Box.Started() && Kept) Box.Index = Box.Radio.empty() ? 0 : Kept->Song % int(Box.Radio.size()); } const TSharedPtr<Ride::Radios> All = Ears->Music(); Ride::Radio& R = All->Mine; const bool bTube = Box.Source == Ride::From::Tube, bLoads = Loads.IsValid() && !Loads.IsReady(); R.Volume = Box.Volume;
	if (!bTube) { if (!bLoads) { Box.Time = R.Seconds(); Box.Length = R.Length(); } if (Loads.IsValid() && !bLoads) { if (!Loads.Get()) { Loads = {}; Box.Fail(); } else if (Box.bPlays && R.Ended()) { Loads = {}; if (R.Length() < .5) Box.Fail(); else Box.Ended(); } } if (Kept && Box.Source == Ride::From::Radio) Kept->Song = Box.Index; }
	{ bool bTheirs = false, bFirst = false; if (N.Room && N.Room->Room()) for (const auto& F : N.Room->Room()->All()) if (F->bHouse && F->bHere) { bTheirs = true; bFirst = bFirst || F->Id < N.Room->Room()->Me(); } if (Band.Step(N.bCasino, Box.bPlays, bTheirs, bFirst, double(N.Seconds))) Box.Toggle(); } // one player's music at a time in the casino
	Films(N); Ride::Tags Is; std::vector<uint8_t> Pic; const bool bNews = R.Take(Is, Pic); if (bNews && !bTube) { auto& L = Box.Of(Box.Source); if (size_t(Box.Index) < L.size() && !Is.Title.empty()) { L[size_t(Box.Index)].Title = Is.Title; if (!Is.Artist.empty()) L[size_t(Box.Index)].Artist = Is.Artist; Box.Touch(); } } const std::string Title = Box.Now().Title; if (bNews || Title != CoverOf) { CoverOf = Title; if (!Title.empty()) Cabin.Cover(Title, bNews && !Pic.empty() ? &Pic : nullptr); Dash.Cover = Title.empty() ? -1 : 1; }
	// What others hear of it, and oneself beside the car.
	const Ride::CarPhysics& C = *N.Car; const Ride::Vec To = Ride::FromUnreal(Ride::ToUnreal(N.bParty ? N.Booth : C.Pos) - N.Camera->GetComponentLocation()), Right = Ride::FromUnreal(N.Camera->GetRightVector() * 100); Ride::StereoAt S; S.Right = To.Dot(Right); S.Ahead = To.X * Right.Z - To.Z * Right.X; S.Far = To.Length(); const double L = To.Dot(C.Fwd) / FMath::Max(1.0, S.Far); S.Side = FMath::Sqrt(FMath::Max(0.0, 1 - L * L)); S.Open = FMath::Max3(Pane.At, Ajar[0], Ajar[1]); if (N.bParty) { S.Side = 1; S.Open = .2; } R.Set(N.bParty ? N.bAtParty : !N.bFoot, S, 1); // a house lets out the bass and little else
	{ Ride::SpeakersNow Q; Q.Id = CarId_; Q.bInside = N.bSeat; Q.Open = Pane.At; Q.Strength = Kept->Tone.Speakers; Q.Speed = C.Vel.Length(); Q.Tone = {Kept->Tone.Sub, Kept->Tone.Bass, Kept->Tone.Mids, Kept->Tone.Treble, Kept->Tone.Balance, Kept->Tone.SpeedLoud}; R.Cabin.Set(Q); } Ride::Party* const Them = N.Room ? N.Room->Room() : nullptr; if (Them) { if (N.bParty) Them->Booth = N.Booth; else Them->Booth.reset(); } R.bSends = Them && Them->Near(); std::vector<uint8_t> B; while (R.Piece(B)) if (Them) Them->Play(R.Volume, B);
}

void FRideInside::Films(const FNow& N)
{
	Tube.Tick(double(N.Seconds)); Theirs.Tick(double(N.Seconds)); const bool bTube = Box.Source == Ride::From::Tube && Tube.On(); const FVector Eye = N.Camera->GetComponentLocation(); const bool bIn = !N.bFoot || Band.Mine(); Left += ((bTube && bIn && Box.bPlays && Tube.Runs() ? Ride::BesideTube(Box.Volume) : 1) - Left) * (1 - FMath::Exp(-double(N.Seconds) * 5)); /* the engine and the wind make way for a video that runs */ const auto Beside = [](double Far, double Open) { const double K = FMath::Max(0.0, Far - 3); return FMath::Clamp(1 - K / 87, 0.0, 1.0) / FMath::Pow(1 + K / 8, 1.35) * (.8 + .2 * Open); }; // its player only has a volume: halved by every few metres, and gone at the end of its reach
	if (bTube)
	{
		if (Tube.bBlocked) { Box.Blocked("YouTube did not answer. Check the internet connection, then try again."); return; } Box.Time = Tube.Time; Box.Length = Tube.Length; const double Shut = FMath::Max3(Pane.At, Ajar[0], Ajar[1]); Tube.Loud(bMute || !FApp::HasFocus() ? 0 : Ride::Heard(Kept ? Kept->Volume : 1) * Ride::TubeLoud(Box.Volume) * (bIn ? 1 : Beside((Ride::ToUnreal(N.Car->Pos) - Eye).Size() / 100, Shut)));
		TArray<FRideTube::FNews> All = MoveTemp(Tube.News); Tube.News.Reset(); for (const FRideTube::FNews& W : All) { if (W.Error) Box.Refused(W.Error); else { if (!W.Title.empty()) Box.Learn(W.Id, W.Title, W.Artist); if (!W.Songs.empty()) Box.Listed(W.Songs, W.At); if (W.bEnded && Box.bPlays) Box.Ended(); } }
	}
	Ride::Party* const Them = N.Room ? N.Room->Room() : nullptr; const bool bPlays = bTube && Box.bPlays, bHouse = Band.Mine() && Box.bPlays; if (Them && (bPlays != bFilmWas || bHouse != bHouseWas || (bPlays && Tube.What() != FilmWas) || ((bPlays || bHouse) && Time_ - FilmSaid > 3))) { FilmSaid = Time_; bFilmWas = bPlays; bHouseWas = bHouse; FilmWas = Tube.What(); Them->Film(bPlays ? Tube.What() : std::string(), Tube.Time, bPlays, Box.Volume, bHouse); }
	// The nearest friend whose car plays one: the same video, at the same place, as loud as it is from here.
	const Ride::Friend* Best = nullptr; double Least = 90; if (Them) for (const auto& F : Them->All()) if (F->bFilm && F->Visible()) { Ride::Vec Desk; bool bWith = false; const bool bDesk = Booth && Booth(F->Id, Desk, bWith, Eye); const double Far = bWith ? 0 : (Ride::ToUnreal(bDesk ? Desk : F->Car->Pos) - Eye).Size() / 100; if (Far < Least) { Least = Far; Best = F.get(); } }
	if (!Best) { if (Theirs.On()) Theirs.Stop(); Watches = 0; return; } const double Goes = Best->FilmAt + N.Room->Now() - Best->FilmT; if (Watches != Best->Id || Shows != Best->Film || !Theirs.On()) { Watches = Best->Id; Shows = Best->Film; Theirs.Play(Best->Film, "", Goes); Theirs.Seek(Goes); } else if (Theirs.bLive && FMath::Abs(Theirs.Time - Goes) > 4 && Theirs.Length > 0 && Goes < Theirs.Length) Theirs.Seek(Goes);
	const double Open = FMath::Max3(Best->Last.Window, Best->Door.At(0), Best->Door.At(1)); Theirs.Loud(bMute || !FApp::HasFocus() ? 0 : Ride::Heard(Kept ? Kept->Volume : 1) * Best->FilmLoud * (N.bFoot && Least < 1.6 ? 1 : Beside(Least, Open) * (N.bSeat ? .35 + .65 * Pane.At : 1))); Theirs.News.Reset();
}

// ---- the hand
Ride::Vec FRideInside::In(const FVector& W) const { return FRideCabin::Off(Body->GetComponentTransform().InverseTransformPosition(W) / 100); } Ride::Vec FRideInside::InWay(const FVector& W) const { return FRideCabin::Off(Body->GetComponentTransform().InverseTransformVectorNoScale(W)); }
bool FRideInside::KeyAt(int32 K, Ride::Vec& At, Ride::Vec& Facing) const
{
	const Ride::CabinPlaces& P = *Cabin.Places(); const Ride::CabinKey& B = P.Keys[size_t(K)]; At = B.At; Facing = B.N; if (B.Door && Ajar[B.Door - 1] > .02) return false; // the small buttons of a door that stands open are out of reach
	// Behind the rim, the spokes or the middle of the steering wheel.
	if (!Wheel.IsValid()) return true; const Ride::Vec Eye = In(Eyes), Mid = In(Wheel->GetComponentLocation()), Axis = InWay(Wheel->GetForwardVector()); const double A = Axis.Dot(Eye - Mid), C = Axis.Dot(At - Mid); if (A * C >= 0) return true; const double R = (Eye + (At - Eye) * (A / (A - C)) - Mid).Length(), Grip = Wheel->GetStaticMesh() ? double(Wheel->GetStaticMesh()->GetBounds().BoxExtent.Y) / 100 : .18; return FMath::Abs(R - Grip) >= .016 && R >= .085;
}
void FRideInside::Touch(int32 K)
{
	const std::string D = Cabin.Places()->Keys[size_t(K)].Do; Hand.Press(K); if (Click) Click(uint8(Ride::Little::Tap)); if (const auto L = Ride::LitOf(D)) State.Next(*L); else if (D.starts_with("color")) State.Set(Ride::Lit::Color, Ride::LedColors[size_t(D[5] - '1')].Rgb); else if (D == "window") { Pane.Press(); bWindowKey = true; } else if (D == "screen") Dash.Sleep(); else if (D == "home" || (D == "music" && CarId_ != "nascar")) Dash.SetPage(D); else if (D == "music") Box.Toggle(); else if (D == "volume") { Dragged = K; Turned = 0; } else if (D == "mute") bMute = !bMute; else if (Do) Do(D);
}
void FRideInside::Mouse(const FNow& N)
{
	Tag.clear(); if (!N.P || !Cabin.Places() || !Body.IsValid() || !N.bSeat || N.bBusy || N.bPhone) { bCursor = false; Hand.Over = -1; Dash.Point(nullptr); if (bOnDash) { Dash.Release(); bOnDash = false; } Hand.Release(); Dragged = -1; return; }
	float X = 0, Y = 0, Dx = 0, Dy = 0; N.P->GetInputMouseDelta(Dx, Dy); N.P->GetMousePosition(X, Y); const bool bMoved = FMath::Abs(Dx) + FMath::Abs(Dy) > .05f || (FVector2D(X, Y) - Mouse_).Size() > 1; Mouse_ = FVector2D(X, Y); Still = bMoved ? 0 : Still + double(N.Seconds); bCursor = Still < 3 || (Look != 0 && Still < 8) || bOnDash || Dragged >= 0; const bool bDown = N.P->IsInputKeyDown(EKeys::LeftMouseButton), bHit = N.P->WasInputKeyJustPressed(EKeys::LeftMouseButton); FVector From, Way; if (!bCursor || !N.P->GetMousePosition(X, Y) || !N.P->DeprojectScreenPositionToWorld(X, Y, From, Way)) { Hand.Over = -1; Dash.Point(nullptr); return; }
	// Unreal answers with the camera of the picture before this one, while the car has already driven on: at 100 km/h the mouse would point half a metre beside what one sees under it. So the same ray, seen from where the camera is now.
	if (N.P->PlayerCameraManager) { const FMinimalViewInfo& Was = N.P->PlayerCameraManager->GetCameraCacheView(); const FTransform Then(Was.Rotation, Was.Location), Is(N.Camera->GetComponentQuat(), N.Camera->GetComponentLocation()); From = Is.TransformPosition(Then.InverseTransformPosition(From)); Way = Is.TransformVectorNoScale(Then.InverseTransformVectorNoScale(Way)); }
	const Ride::Vec Eye = In(From), Dir = InWay(Way).Unit(); const Ride::CabinPlaces& P = *Cabin.Places(); double Sx = 0, Sy = 0; bool bOn = Ride::OnScreen(P, Eye, Dir, Sx, Sy); const bool bHolds = !bMoved && N.Car && N.Car->Vel.Length() > 2; if (bHolds && Hand.Over < 0 && (bOn || bOnDash) == bRested) { Sx = Rested.X; Sy = Rested.Y; } else if (bHolds && bRested && !bOn) { bOn = true; Sx = Rested.X; Sy = Rested.Y; } Rested = {Sx, Sy}; bRested = bOn || bOnDash; /* the head shakes at speed, a hand that rests on a button goes along with it: while the mouse lies still it keeps what it is on */ const Ride::ScreenShape& Sh = Dash.Shape(); const Ride::Spot2 At{Sx * Sh.Wide - Sh.PadX, Sy * Sh.High - Sh.PadY}; Dash.Point(bOn || bOnDash ? &At : nullptr);
	if (bOnDash) { if (!bDown) { Dash.Release(); bOnDash = false; } } else if (bOn && bHit) { Dash.Press(At); bOnDash = true; if (Click) Click(uint8(Ride::Little::Tap)); } const int32 Roll = (N.P->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : 0) - (N.P->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1 : 0); if (Roll && bOn) Dash.Wheel(Roll);
	if (Dragged >= 0) { if (!bDown) { Dragged = -1; if (Turned < .012) Box.Toggle(); /* pressed and not turned: play or pause */ } else if (const double By = double(Dx + Dy) * .01; By != 0) { Turned += FMath::Abs(By); Box.SetVolume(Box.Volume + By); Hand.Spin(Dragged, By * 6); Playing.Loud(Box.Volume); } }
	int32 K = -1; if (!bOn && Dragged < 0) K = Hand.Find(Eye, Dir, N.Car && N.Car->Vel.Length() > 2 ? .024 : .015, [this](int I, Ride::Vec& Where, Ride::Vec& Facing) { return KeyAt(I, Where, Facing); }); else if (Dragged >= 0) K = Dragged; if (bHolds && K < 0 && !bOn && Hand.Over >= 0) K = Hand.Over; Hand.Over = K; if (K >= 0) { const std::string D = P.Keys[size_t(K)].Do; if (bHit) Touch(K); if (Roll && D == "volume") { Box.SetVolume(Box.Volume - Roll * .05); Hand.Spin(K, -Roll * .4); } Tag = Ride::KeyName(CarId_, D); const auto L = Ride::LitOf(D); TagSays = L ? State.Say(*L) : D == "volume" ? std::to_string(FMath::RoundToInt(Box.Volume / Ride::Loudest * 100)) : D == "window" ? Pane.At < .02 ? "Shut" : Pane.At > .98 ? "Open" : std::to_string(FMath::RoundToInt(Pane.At * 100)) + "%" : D == "mute" ? bMute ? "On" : "Off" : D == "wipers" ? Ride::WiperName(Wipe.Mode) : ""; TagAt = {double(X), double(Y)}; } if (!bDown) { Hand.Release(); }
}

void FRideInside::Keys(const Ride::KeyWatch& K, const FNow& N)
{
	using J = Ride::Job; if (N.bBusy) return; const auto Card = [this] { const Ride::Track T = Box.Now(); if (T.Title.empty()) Playing.Song("No music yet", "Put MP3s into Documents / For a Ride / Music", false); else Playing.Song(T.Title, T.Artist, Box.bPlays); };
	if (K.Hit(J::PlayMusic) && !(N.bTable && K.bPadLast) /* the cross plays the cards there */) { if (!Band.Brings(Box.bPlays)) { if (!Box.bPlays) Band.Starts(); Box.Toggle(); } Card(); } if (K.Hit(J::NextSong)) { Band.Starts(); Box.Go(1); Card(); } if (K.Hit(J::LastSong)) { Band.Starts(); Box.Go(-1); Card(); } if (const double By = (K.Down(J::Louder) ? .5 : 0) - (K.Down(J::Quieter) ? .5 : 0); By != 0) { Box.SetVolume(Box.Volume + FMath::Max(.006, double(N.Seconds) * FMath::Abs(By)) * FMath::Sign(By)); Card(); Playing.Loud(Box.Volume); } if (K.Hit(J::Mute)) bMute = !bMute; if (N.bFoot) { Look = 0; return; }
	const auto Flick = [this](Ride::Lit L) { if (State.Has(L)) { State.Next(L); Dash.Tell(std::string(Ride::LitName(L)) + ": " + State.Say(L)); if (Click) Click(uint8(Ride::Little::Tap)); } }; if (K.Hit(J::Dome)) Flick(Ride::Lit::Dome); if (K.Hit(J::MapLight)) Flick(Cabin.Places() && Cabin.Places()->bRight ? Ride::Lit::MapR : Ride::Lit::MapL); if (K.Hit(J::Leds)) Flick(Ride::Lit::Ambient); if (K.Hit(J::LedColor)) Flick(Ride::Lit::Color); if (K.Hit(J::LedBright)) Flick(Ride::Lit::Bright); if (K.Hit(J::Stars)) Flick(Ride::Lit::Stars); if (K.Hit(J::Hazard)) Flick(Ride::Lit::Hazard);
	if (K.Down(J::Horn) && Time_ > HornFor) { HornFor = Time_ + .42; Ears->Passing()->Horn(0, 1.6, CarId_ == "trackhawk", .35); } // one's own horn sounds in front of one's feet, as long as the key is held
	if (K.Hit(J::Window)) Pane.Press(); bWindowKey = bWindowKey || K.Down(J::Window); if (Do) { if (K.Hit(J::Wipers)) Do("wipers"); if (K.Hit(J::Gearbox)) Do("gearbox"); if (K.Hit(J::Lights)) Do("headlights"); } if (!N.bSeat) { Look = 0; return; }
	if (K.Hit(J::Glance) && !N.bHands) { Look = Look == 1 ? 0 : 1; if (Look) Aim = 1; } if (K.Hit(J::LookUp)) { Look = Look == 2 ? 0 : 2; if (Look) Aim = 2; } Dash.Lean(Look == 1); if (Look != 1 || !N.P) return;
	// Leaning over: the cross, one button to press and one to go back; holding a direction repeats it.
	static const FKey Pad[6][3] = {{EKeys::Gamepad_DPad_Up, EKeys::Up, EKeys::Up}, {EKeys::Gamepad_DPad_Down, EKeys::Down, EKeys::Down}, {EKeys::Gamepad_DPad_Left, EKeys::Left, EKeys::Left}, {EKeys::Gamepad_DPad_Right, EKeys::Right, EKeys::Right}, {EKeys::Gamepad_FaceButton_Bottom, EKeys::Enter, EKeys::Enter}, {EKeys::Gamepad_FaceButton_Right, EKeys::Escape, EKeys::Escape}};
	for (int32 I = 0; I < 6; I++) { const bool bDown = N.P->IsInputKeyDown(Pad[I][0]) || (I >= 4 && N.P->IsInputKeyDown(Pad[I][1])); bool bDo = false; if (bDown && !bPadWas[I]) { bDo = true; PadFor[I] = .42; } else if (bDown && I < 4 && (PadFor[I] -= double(N.Seconds)) < 0) { bDo = true; PadFor[I] = .11; } bPadWas[I] = bDown; if (!bDo) continue; if (I == 4) Dash.Choose(); else if (I == 5) { if (!Dash.Back()) Look = 0; } else Dash.Move(I == 2 ? -1 : I == 3 ? 1 : 0, I == 0 ? -1 : I == 1 ? 1 : 0); }
}

// ---- once a picture
void FRideInside::Show(const FNow& N)
{
	if (!Kept || !N.Car || !N.Camera || !Ears.IsValid()) return; Eyes = N.Camera->GetComponentLocation(); for (int32 S = 0; S < 2; S++) Ajar[S] = N.Doors ? N.Doors->At(S) : 0; const Ride::CarPhysics& C = *N.Car; const double Dt = FMath::Min(double(N.Seconds), .1), Speed = C.Vel.Length(), Dark = double(RideMood::Dark()); Time_ += Dt; if (!N.bSeat) Look = 0; Dash.Lean(Look == 1); Bend += ((Look ? 1 : 0) - Bend) * (1 - FMath::Exp(-Dt * 9)); Mouse(N); Tunes(N);
	State.Look = &Kept->Cabins[size_t(Kept->Car)]; Wipe.Mode = Ride::WiperMode(Kept->Wiping); const double Falls = FMath::Max(N.Rain, N.Snow) * (1 - N.Covered); const bool bWet = Wipe.Water > 0; Wipe.Step(Dt, Falls, N.Snow > N.Rain, Speed); if (bWet && Wipe.Water <= 0 && Wipe.Mode == Ride::WiperMode::Off) Kept->Wiping = 0; /* switched off for this shower, not for ever */ Pane.Step(Dt, bWindowKey); bWindowKey = bWindowKey && N.P && N.P->IsInputKeyDown(EKeys::LeftMouseButton); Pads.Step(Dt, C.Gear, C.Taps != Taps, C.TapWay); Taps = C.Taps; if (Pads.bClicked) { Pads.bClicked = false; if (Click && N.bSeat) Click(uint8(Ride::Little::Tick)); }
	if (N.bSeat && !bSat && Dark > .35 && Speed < 2 && Time_ - Greeted > 90) { Greeted = Time_; Glow.Greet(); } bSat = N.bSeat; // the lights come up for whoever gets in after dark
	const double Bass = Box.bPlays && Box.Source != Ride::From::Tube ? Beat.Follow(Ears->Music()->Mine.Bass(), Dt) : Box.bPlays ? Ride::CalmBeat(Time_) : Beat.Rest(Dt); Glow.bOpenDoor = N.Doors && Dark > .4 && (N.Doors->At(0) > .02 || N.Doors->At(1) > .02); Glow.Step(Dt, State, Speed, Bass, Dark); Hand.Step(Dt, State, Dark, Time_); if (Hazard()) { const int32 R = Ride::HazardRelay(Time_); if (R != Relayed && N.bSeat && Click) Click(uint8(Ride::Little::Tick)); Relayed = R; }
	Miles += Speed * Dt / 1609.34; Dash.Went(Speed, Dt); Dash.Car.Fuel = N.Fuel; Dash.Car.Wipers = Ride::WiperName(Wipe.Mode); Dash.Car.Headlights = Kept->Headlights == 1 ? "On" : Kept->Headlights == 2 ? "Off" : "Auto"; Dash.Car.Gearbox = C.bManual ? "Manual" : "Automatic"; const std::string Gear = C.Gear < 0 ? "R" : C.Gear == 0 ? "N" : std::to_string(C.Gear);
	FRideCabin::FNow V; { int32 H, M; if (N.Hour >= 0) { H = int32(N.Hour) % 24; M = int32(FMath::Frac(N.Hour) * 60); } else { const FDateTime T = FDateTime::Now(); H = T.GetHour(); M = T.GetMinute(); } V.Clock = FString::Printf(TEXT("%d:%02d"), H % 12 ? H % 12 : 12, M); V.Half = H < 12 ? TEXT("AM") : TEXT("PM"); } Dials = {C.EngineRpm, C.S.Redline, FMath::Abs(C.Speed()) * 2.23694, C.Throttle, C.SlideSound, Time_, N.Fuel, Miles, Gear, TCHAR_TO_UTF8(*V.Clock)};
	int32 Wx = 0, Wy = 0; if (N.P) N.P->GetViewportSize(Wx, Wy); V.Mouse = FMath::Max(1.0, Wy / 1080.0); V.Seconds = N.Seconds; V.Time = Time_; V.Speed = Speed; V.Dark = Dark; V.White = double(RideMood::White()); V.Rain = Falls; V.Window = Pane.At; V.Covered = N.Covered; V.bSeat = N.bSeat || N.bPeeks; V.bNear = true; V.Glow = &Glow; V.Hand = &Hand; V.Wipe = &Wipe; V.Pads = &Pads; V.Doors = N.Doors; if (V.bSeat) { V.Dash = &Dash; V.Dials = &Dials; if (Box.Source == Ride::From::Tube && !N.bBusy) V.Film = Tube.Film(); } Cabin.Show(V); Hear(N);
}
void FRideInside::Hear(const FNow& N)
{
	const Ride::CarPhysics& C = *N.Car; const Ride::CarClips* Set = &Ride::Clips()[0]; for (const Ride::CarClips& K : Ride::Clips()) if (K.Id == CarId_) Set = &K; const Ride::CarClips& Clips = *Set; Ride::Shell Around; Around.bInside = N.bSeat; Around.Open = Ride::Shell::HeardOpen(Clips.Airy, Pane.At, FMath::Max(Ajar[0], Ajar[1])); Around.Sealed = Clips.Sealed; Around.Covered = N.Covered; const TSharedPtr<Ride::AirSound> Air = Ears->Air(); Ride::AirNow A; A.Car = Around; A.Town = N.Town; A.Gust = 3 + 5 * N.Rain; A.Speed = C.Vel.Length(); A.Window = Pane.At; A.Side = Cabin.Places() && Cabin.Places()->bRight ? 1 : -1; A.bWinding = Pane.bMoves; Air->Set(A); if (Wipe.Strokes != Strokes) { Strokes = Wipe.Strokes; if (N.bSeat) Air->Wipe(Wipe.Water, Wipe.Length); }
	Ears->Passing()->Set(N.Others, Around); if (N.bRocks && N.Land) Ears_.Look([&N](double X, double Z) { return N.Land->Sample(X, Z).Height; }, C.Pos); const Ride::Vec Right = Ride::FromUnreal(N.Camera->GetRightVector() * 100); Ears->Echo()->Set({Ears_.Walls, Right.X, Right.Z, N.bRocks ? Kept->Echo : 0, Around});
}

void FRideInside::Lean(FVector& At, FQuat& Turn, float& Wide, double Shape) const
{
	const Ride::CabinPlaces* const P = Cabin.Places(); if (Bend < .002 || !P || !Body.IsValid()) return; const FTransform T = Body->GetComponentTransform(); Ride::Vec Mid, Out, Up{0, 1, .15}; double W = .34, H = .2; if (Aim == 1) { Mid = P->Screen + P->Across * .5 + P->Up * .5; Out = P->Across.Cross(P->Up).Unit(); Up = P->Up.Unit(); W = P->Across.Length(); H = P->Up.Length(); } else { int32 Many = 0; for (const Ride::CabinKey& K : P->Keys) { const std::string D = K.Do; if ((D == "dome" || D == "mapL" || D == "mapR" || D == "stars") && K.N.Y < -.3) { Mid += K.At; Out += K.N; Many++; } } if (!Many) return; Mid *= 1.0 / Many; Out = Out.Unit(); }
	const double Tan = FMath::Tan(FMath::DegreesToRadians(double(Wide) / 2)), Far = FMath::Max(W / 2 / Tan, H / 2 / (Tan / FMath::Max(.5, Shape))) * (Aim == 1 ? 1.16 : 1.6), K = Bend * Bend * (3 - 2 * Bend); const FVector To = T.TransformPosition(FRideCabin::On(Mid + Out * FMath::Max(Far, .16)) * 100), Way = T.TransformVectorNoScale(FRideCabin::On(-Out)), Upright = T.TransformVectorNoScale(FRideCabin::On(Up)); const FQuat Straight = FRotationMatrix::MakeFromXZ(Way, Upright).ToQuat(); At = FMath::Lerp(At, To, K); Turn = FQuat::Slerp(Turn, Straight, K);
}

void FRideInside::Draw(Ride::Sheet& S, float Seconds)
{
	Playing.Draw(S, double(Seconds)); if (Tag.empty() || !bCursor) return; const double U = S.High / 100, Px = 1.9 * U, W1 = Ride::Sheet::Width(Ride::Face::Plain, Px, Tag), W2 = TagSays.empty() ? 0 : Ride::Sheet::Width(Ride::Face::Strong, Px, TagSays) + 1.2 * U, W = W1 + W2 + 2.4 * U, X = FMath::Min(TagAt.X + 1.6 * U, S.Wide - W - U), Y = TagAt.Y + 1.8 * U; S.Fade = 1; S.Box(X, Y, W, 3.5 * U, {.02, .024, .03, .78}, .7 * U); S.Text(Ride::Face::Plain, X + 1.2 * U, Y + 2.4 * U, Px, Tag, {1, 1, 1, .9}); if (W2 > 0) S.Text(Ride::Face::Strong, X + W - 1.2 * U, Y + 2.4 * U, Px, TagSays, {1, .42, .10, 1}, 1);
}
