#include "UI/Binds.h"
#include <algorithm>
#include <map>
#include <set>
#include <sstream>

namespace Ride
{
	const JobInfo& InfoOf(Job J)
	{
		static const JobInfo All[] = {{"throttle", "Accelerate", "Driving", true, 0}, {"brake", "Brake, reverse", "Driving", true, 0}, {"left", "Steer left", "Driving", true, 0}, {"right", "Steer right", "Driving", true, 0}, {"handbrake", "Handbrake", "Driving", true, 0}, {"up", "Shift up", "Driving", false, 0}, {"down", "Shift down", "Driving", false, 0}, {"gearbox", "Automatic or manual", "Driving", false, 0}, {"camera", "Change view", "View", false, 0}, {"back", "Look back", "View", true, 0}, {"glance", "Look at the dash screen", "View", false, 0}, {"lookUp", "Look up at the lights", "View", false, 0}, {"map", "Map", "View", false, .35}, {"minimap", "Mini map on or off", "View", false, .35},
			{"reset", "Back to road", "Car", false, 0}, {"home", "Back to the start", "Car", false, .6}, {"car", "Next car", "Car", false, 0}, {"lights", "Headlights", "Car", false, 0}, {"wipers", "Wipers", "Car", false, 0}, {"window", "Driver’s window", "Car", false, .35}, {"dome", "Dome light", "Cabin", false, 0}, {"mapLight", "Map light on your side", "Cabin", false, 0}, {"leds", "Ambient light", "Cabin", false, .35}, {"ledColor", "Next ambient color", "Cabin", false, 0}, {"ledBright", "Ambient brightness", "Cabin", false, 0}, {"stars", "Starlights", "Cabin", false, 0}, {"hazard", "Hazard lights", "Car", false, 0}, {"horn", "Horn", "Car", true, 0},
			{"music", "Play or pause music", "Sound", false, 0}, {"track", "Next song", "Sound", false, 0}, {"trackBack", "Previous song", "Sound", false, 0}, {"louder", "Music louder", "Sound", true, 0}, {"quieter", "Music quieter", "Sound", true, 0}, {"mute", "Mute", "Sound", false, 0}, {"radio", "Talk to friends", "With friends", true, 0}, {"near", "Talk to cars nearby", "With friends", true, 0}, {"out", "Get out", "Car", false, 0}}; return All[size_t(J)];
	}
	const char* Binds::PresetName(int N) { return N == 0 ? "Default" : N == 1 ? "Forza Horizon" : "My own"; }
	void Binds::Take(int Nr)
	{
		using J = Job; const auto Set = [this](J K, Row Key, Row Btn) { Keys[size_t(K)] = std::move(Key); Pad[size_t(K)] = std::move(Btn); }; const bool bForza = Nr == 1; Preset = Nr;
		Set(J::Throttle, {"W", "Up"}, {"Gamepad_RightTriggerAxis"}); Set(J::Brake, {"S", "Down"}, {"Gamepad_LeftTriggerAxis"}); Set(J::Left, {"A", "Left"}, {}); Set(J::Right, {"D", "Right"}, {}); Set(J::Handbrake, {"SpaceBar"}, {"Gamepad_FaceButton_Bottom"}); Set(J::ShiftUp, {"E"}, {bForza ? "Gamepad_FaceButton_Right" : "Gamepad_RightShoulder"}); Set(J::ShiftDown, {"Q"}, {bForza ? "Gamepad_FaceButton_Left" : "Gamepad_LeftShoulder"}); Set(J::Gearbox, {"X"}, {});
		Set(J::Camera, bForza ? Row{"Tab"} : Row{"C"}, {bForza ? "Gamepad_RightShoulder" : "Gamepad_FaceButton_Top"}); Set(J::LookBack, {"B"}, bForza ? Row{} : Row{"Gamepad_FaceButton_Right"}); Set(J::Glance, {"V"}, {"Gamepad_RightThumbstick"}); Set(J::LookUp, {"End"}, {}); Set(J::FullMap, bForza ? Row{"C"} : Row{"Tab"}, {"Gamepad_DPad_Right"}); Set(J::MiniMap, {"Z"}, {}); Set(J::Reset, {"R"}, {bForza ? "Gamepad_FaceButton_Top" : "Gamepad_Special_Left"}); Set(J::Home, {"Home"}, {"Gamepad_Special_Left"}); Set(J::NextCar, {"PageDown"}, {}); Set(J::Lights, {"L"}, {}); Set(J::Wipers, {"I"}, {}); Set(J::Window, {"O"}, {"Gamepad_DPad_Down"});
		Set(J::Dome, {"Y"}, {}); Set(J::MapLight, {"U"}, {}); Set(J::Leds, {"Comma"}, {"Gamepad_DPad_Left"}); Set(J::LedColor, {"Period"}, {}); Set(J::LedBright, {"Slash"}, {}); Set(J::Stars, {"Apostrophe"}, {}); Set(J::Hazard, {"BackSpace"}, {}); Set(J::Horn, {"H"}, {"Gamepad_LeftThumbstick"}); Set(J::PlayMusic, {"K"}, {"Gamepad_DPad_Down"}); Set(J::NextSong, {"Semicolon"}, {}); Set(J::LastSong, {"J"}, {}); Set(J::Louder, {"Equals"}, {}); Set(J::Quieter, {"Hyphen"}, {}); Set(J::Mute, {"F10"}, {}); Set(J::Voice, {"N"}, bForza ? Row{"Gamepad_LeftShoulder"} : Row{}); Set(J::NearVoice, {"F6"}, {}); Set(J::GetOut, {"F"}, bForza ? Row{} : Row{"Gamepad_FaceButton_Left"});
	}
	void Binds::Bind(Job J, const std::string& Key, bool bPad) { auto& M = bPad ? Pad : Keys; const bool bHeld = bPad && InfoOf(J).Hold > 0; for (size_t I = 0; I < M.size(); I++) if (I != size_t(J) && !(bPad && (InfoOf(Job(I)).Hold > 0) != bHeld)) std::erase(M[I], Key); Row& R = M[size_t(J)]; std::erase(R, Key); if (!R.empty()) R.erase(R.begin()); R.insert(R.begin(), Key); Preset = Own; }
	std::string Binds::Nice(const std::string& K)
	{
		static const std::map<std::string, const char*> N = {{"SpaceBar", "Space"}, {"Hyphen", "-"}, {"Equals", "="}, {"LeftBracket", "["}, {"RightBracket", "]"}, {"Semicolon", ";"}, {"Apostrophe", "’"}, {"Comma", ","}, {"Period", "."}, {"Slash", "/"}, {"Backslash", "\\"}, {"Tilde", "`"}, {"BackSpace", "Backspace"}, {"LeftShift", "Left Shift"}, {"RightShift", "Right Shift"}, {"LeftControl", "Left Ctrl"}, {"RightControl", "Right Ctrl"}, {"LeftAlt", "Left Alt"}, {"RightAlt", "Right Alt"}, {"PageUp", "Page Up"}, {"PageDown", "Page Down"}, {"Up", "Arrow up"}, {"Down", "Arrow down"}, {"Left", "Arrow left"}, {"Right", "Arrow right"}, {"Zero", "0"}, {"One", "1"}, {"Two", "2"}, {"Three", "3"}, {"Four", "4"}, {"Five", "5"}, {"Six", "6"}, {"Seven", "7"}, {"Eight", "8"}, {"Nine", "9"}, {"ThumbMouseButton", "Mouse 4"}, {"ThumbMouseButton2", "Mouse 5"}, {"MiddleMouseButton", "Mouse 3"},
			{"Gamepad_FaceButton_Bottom", "A / Cross"}, {"Gamepad_FaceButton_Right", "B / Circle"}, {"Gamepad_FaceButton_Left", "X / Square"}, {"Gamepad_FaceButton_Top", "Y / Triangle"}, {"Gamepad_LeftShoulder", "LB / L1"}, {"Gamepad_RightShoulder", "RB / R1"}, {"Gamepad_LeftTriggerAxis", "LT / L2"}, {"Gamepad_RightTriggerAxis", "RT / R2"}, {"Gamepad_Special_Left", "View / Create"}, {"Gamepad_LeftThumbstick", "Left stick press"}, {"Gamepad_RightThumbstick", "Right stick press"}, {"Gamepad_DPad_Up", "D-pad up"}, {"Gamepad_DPad_Down", "D-pad down"}, {"Gamepad_DPad_Left", "D-pad left"}, {"Gamepad_DPad_Right", "D-pad right"}}; const auto F = N.find(K); return F == N.end() ? K : F->second;
	}
	std::string Binds::Says(Job J, bool bPad) const { std::string S; for (const std::string& K : (bPad ? Pad : Keys)[size_t(J)]) S += (S.empty() ? "" : " or ") + Nice(K); if (bPad && !S.empty() && InfoOf(J).Hold > 0) S += " (hold)"; return S.empty() ? "–" : S; }
	std::string Binds::Text() const { std::string S = "preset " + std::to_string(Preset) + "\n"; if (Preset == Own) for (size_t I = 0; I < Keys.size(); I++) for (const bool bPad : {false, true}) { S += std::string(bPad ? "pad " : "key ") + InfoOf(Job(I)).Id; for (const std::string& K : (bPad ? Pad : Keys)[I]) S += " " + K; S += "\n"; } return S; }
	void Binds::Read(const std::string& From)
	{
		std::istringstream S(From); int Nr = 0; for (std::string L; std::getline(S, L);) { std::istringstream W(L); std::string A, B; W >> A >> B; if (A == "preset") { Nr = B == "1" ? 1 : B == "2" ? 2 : 0; Take(Nr == 2 ? 0 : Nr); Preset = Nr; continue; } if (A != "key" && A != "pad") continue; for (size_t I = 0; I < Keys.size(); I++) if (B == InfoOf(Job(I)).Id) { Row R; for (std::string K; W >> K && R.size() < 4;) if (K.size() < 40) R.push_back(K); (A == "pad" ? Pad : Keys)[I] = R; } } // what an older file does not know keeps its usual key, unless that has another job by now
		if (Nr != Own) return; for (const bool bPad : {false, true}) { auto& M = bPad ? Pad : Keys; std::set<std::string> Seen; for (size_t I = 0; I < M.size(); I++) { const bool bHeld = bPad && InfoOf(Job(I)).Hold > 0; std::erase_if(M[I], [&](const std::string& K) { return !Seen.insert(K + (bHeld ? "+" : "")).second; }); } }
	}

	void KeyWatch::Step(const Binds& B, double Dt, const std::function<bool(const std::string&)>& Is)
	{
		Hits = {}; Held = {}; const auto Of = [this](const std::string& K) -> One& { for (One& O : Since) if (O.Key == K) return O; Since.push_back({K, -1, false}); return Since.back(); }; std::map<std::string, bool> Now; std::set<std::string> Both; for (const bool bPad : {false, true}) for (size_t I = 0; I < B.Keys.size(); I++) for (const std::string& K : (bPad ? B.Pad : B.Keys)[I]) { Now.emplace(K, false); if (bPad && InfoOf(Job(I)).Hold > 0) Both.insert(K); }
		std::map<std::string, std::pair<double, bool>> Went; for (auto& [K, bDown] : Now) { bDown = Is(K); One& O = Of(K); if (bDown) { if (bFresh) { O.T = 0; O.bUsed = true; } else if (O.T < 0) { O.T = 0; O.bUsed = false; Went[K] = {0, true}; if (K.starts_with("Gamepad")) bPadLast = true; else bPadLast = false; } else O.T += Dt; } } bFresh = false;
		for (const bool bPad : {false, true}) for (size_t I = 0; I < B.Keys.size(); I++) for (const std::string& K : (bPad ? B.Pad : B.Keys)[I])
		{
			const JobInfo& J = InfoOf(Job(I)); One& O = Of(K); const bool bDown = Now[K]; if (J.bSteady) { if (bDown && !(O.bUsed && O.T == 0)) Held[I] = true; continue; } if (bPad && J.Hold > 0) { if (bDown && !O.bUsed && O.T >= J.Hold) { Hits[I] = true; O.bUsed = true; } } else if (bPad && Both.contains(K)) { if (!bDown && O.T >= 0 && !O.bUsed) Hits[I] = true; } else if (bDown && Went.contains(K)) Hits[I] = true; // a button with two jobs does the quick one when it is let go in time
		}
		for (const auto& [K, bDown] : Now) if (!bDown) { One& O = Of(K); O.T = -1; O.bUsed = false; }
	}
}
