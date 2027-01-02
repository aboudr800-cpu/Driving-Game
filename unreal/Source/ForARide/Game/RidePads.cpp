#include "Game/RidePads.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Misc/App.h"

static bool Strays(const FInputEvent& E, const FKey& K) { return K.IsGamepadKey() && int32(E.GetUserIndex()) != 0; } // a controller's key that belongs to nobody who plays
bool FRidePads::FEars::HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) { if (!Strays(E, E.GetKey())) return false; if (!E.IsRepeat()) Heard.Add({E.GetKey(), false, true, 0}); return true; }
bool FRidePads::FEars::HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& E) { if (!Strays(E, E.GetKey())) return false; Heard.Add({E.GetKey(), false, false, 0}); return true; }
bool FRidePads::FEars::HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& E) { if (!Strays(E, E.GetKey())) return false; Heard.Add({E.GetKey(), true, false, E.GetAnalogValue()}); return true; }

void FRidePads::Open() { if (Ears || !FSlateApplication::IsInitialized()) return; Ears = MakeShared<FEars>(); FSlateApplication::Get().RegisterInputPreProcessor(Ears); Sony.Start(); }
void FRidePads::Close() { if (Ears && FSlateApplication::IsInitialized()) FSlateApplication::Get().UnregisterInputPreProcessor(Ears); Ears.Reset(); Sony.Stop(); }

void FRidePads::Tick()
{
	if (!Ears) return; FSlateApplication& S = FSlateApplication::Get(); const FPlatformUserId Who = IPlatformInputDeviceMapper::Get().GetPrimaryPlatformUser(); const FInputDeviceId Of = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();
	const auto Tell = [&](const FName& Key, bool bAxis, bool bDown, float Value) { if (bAxis) S.OnControllerAnalog(Key, Who, Of, Value); else if (bDown) S.OnControllerButtonPressed(Key, Who, Of, false); else S.OnControllerButtonReleased(Key, Who, Of, false); };
	const TArray<FHeard> Now = MoveTemp(Ears->Heard); Ears->Heard.Reset(); for (const FHeard& H : Now) Tell(H.Key.GetFName(), H.bAxis, H.bDown, H.Value);
	for (const Ride::PadChange& C : Sony.Take(FApp::HasFocus())) Tell(FName(UTF8_TO_TCHAR(C.Key)), C.bAxis, C.bDown, C.Value);
}

std::string FRidePads::Says() const { const Ride::PadNews N = Sony.News(); return N.bOwn ? N.Name + " connected" : N.bXbox ? "Xbox controller connected" : "no controller found"; }
int32 FRidePads::Kind() const { const Ride::PadNews N = Sony.News(); return N.Make == Ride::PadMake::Sony ? 2 : N.Make == Ride::PadMake::Nintendo ? 3 : 1; }
