// What the casino costs, and how to find out: which of its lamps burn and throw shadows, what the room asks of the graphics card, and the console's Ride.CasinoTest, which switches one thing after the other off and writes down what each of them costs.
#include "Components/LocalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/RideCasino.h"
#include "Game/RideUnits.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderCore.h"
#include "RHI.h"

static TAutoConsoleVariable<int32> CasinoShades(TEXT("Ride.CasinoShades"), 5, TEXT("How many of the casino's lamps throw shadows at once")), CasinoThrift(TEXT("Ride.CasinoThrift"), 1, TEXT("1: where the graphics card cannot keep up in the casino, the room asks for less by itself; 0: it always asks for everything")), CasinoTest(TEXT("Ride.CasinoTest"), 0, TEXT("1: stand still in the casino for a minute and a half; what each thing in the room costs is then in Saved/CasinoTest.txt"));

void FRideCasino::FindLamps(AActor* Owner)
{
	LampSet.Reset(); LampsAre.clear(); LampsNow = Ride::Casino::Burns_(); BurntAt = -9; for (TActorIterator<AActor> A(Owner->GetWorld()); A; ++A)
	{
		ULocalLightComponent* const C = A->ActorHasTag(TEXT("RideCasino")) ? A->FindComponentByClass<ULocalLightComponent>() : nullptr; if (!C) continue; const Ride::Vec W = Ride::FromUnreal(A->GetActorLocation()), P = House->ToHouse(W);
		Ride::Casino::Lamp_ L; L.X = P.X; L.Y = P.Y; L.Z = P.Z; L.Power = C->Intensity; L.Reach = C->AttenuationRadius / 100; L.bIn = House->Inside(W); L.bFront = !L.bIn && C->IsA<USpotLightComponent>(); L.bCan = C->CastShadows; LampsAre.push_back(L); LampSet.Add({C, L.bCan, C->VolumetricScatteringIntensity});
		if (L.bIn) C->SetVolumetricScatteringIntensity(0); // there is no mist in the hall, and every lamp in it was worked into the mist all the same
	}
}
void FRideCasino::Burn(const FVector& Eye, double Far)
{
	if (LampSet.IsEmpty() || Time - BurntAt < .2) return; BurntAt = Time; const Ride::Vec W = Ride::FromUnreal(Eye), P = House->ToHouse(W); const bool bDark = Trying == ETry::Lamps; Ride::Casino::Burn(LampsAre, P.X, P.Y, P.Z, House->Inside(W), Far, House->Is.DoorsZ, Trying == ETry::Shades ? 0 : Trying != ETry::Not ? CasinoShades.GetValueOnGameThread() : Saves.Shades(CasinoShades.GetValueOnGameThread()), LampsNow);
	for (int32 K = 0; K < LampSet.Num(); K++) if (ULocalLightComponent* const C = LampSet[K].Lamp.Get())
	{
		const bool bOn = LampsNow.On[size_t(K)] && !(bDark && LampsAre[size_t(K)].bIn) && !(Trying == ETry::Ceiling && LampsAre[size_t(K)].bIn && LampsAre[size_t(K)].Y > 4.8), bShade = LampsNow.Shade[size_t(K)]; if (C->GetVisibleFlag() != bOn) C->SetVisibility(bOn); if (bool(C->CastShadows) != bShade) C->SetCastShadows(bShade);
	}
}
void FRideCasino::LampsBack() { for (const FLit& L : LampSet) if (ULocalLightComponent* const C = L.Lamp.Get()) { C->SetVisibility(true); C->SetCastShadows(L.bCan); C->SetVolumetricScatteringIntensity(L.Mist); } LampSet.Reset(); LampsAre.clear(); FRidePerson::Crowded(false); if (Trying != ETry::Not) Try(ETry::Not); TriedFor = 0; TryText.Reset(); }

// What the room asks for, on top of what the level asks for: mirrors in every glass and bottle are the dearest thing here that nobody misses.
void FRideCasino::Cheap(FPostProcessSettings& P)
{
	P.bOverride_LumenFrontLayerTranslucencyReflections = true; P.LumenFrontLayerTranslucencyReflections = false; P.bOverride_LumenMaxRoughnessToTraceReflections = true; P.LumenMaxRoughnessToTraceReflections = .3f;
	P.bOverride_bMegaLights = true; P.bMegaLights = true; // all lamps of the hall in one go: it looks the same and takes 3 ms less than one shadow after the other
}

// Where the card cannot keep up: fewer shadows, coarser mirrors and bounced light, step by step (Casino/Burns.h, Thrift). The engine draws fewer pixels first, at 13 ms; this begins where that is not enough.
void FRideCasino::Save(float Seconds, bool bHere)
{
	if (!bHere || Trying != ETry::Not) return; const int Was = Saves.Is; if (CasinoThrift.GetValueOnGameThread() == 0) Saves = {}; else Saves.Step(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), double(Seconds), 14.5);
	UPostProcessComponent* const C = Pupil.Get(); if (!C || (Was == Saves.Is && C->Settings.bOverride_LumenFinalGatherQuality)) return; FPostProcessSettings& P = C->Settings; P.bOverride_LumenFinalGatherQuality = P.bOverride_LumenReflectionQuality = true; P.LumenFinalGatherQuality = Saves.Bounce(); P.LumenReflectionQuality = Saves.Mirror(); P.LumenMaxRoughnessToTraceReflections = Saves.Rough();
	if (Was != Saves.Is) UE_LOG(LogTemp, Display, TEXT("The casino saves: step %d of %d, the card took %.1f ms."), Saves.Is, Ride::Casino::Thrift::Most, Saves.Mean);
}

// ---- Ride.CasinoTest: the resolution is held where it is, or the engine would hide the difference by drawing fewer pixels.
static const TCHAR* const TryNames[] = {TEXT("as it is"), TEXT("without guests"), TEXT("without anybody"), TEXT("without shadows"), TEXT("without the ceiling's lamps"), TEXT("without lamps"), TEXT("without mist"), TEXT("without mirroring floors"), TEXT("without bounced light"), TEXT("lamps one by one"), TEXT("as it is, again")};
void FRideCasino::TrySet(const TCHAR* Name, float To) { if (IConsoleVariable* const V = IConsoleManager::Get().FindConsoleVariable(Name)) { TryBefore.Add({V, V->GetFloat()}); V->Set(To, ECVF_SetByConsole); } }
void FRideCasino::Try(ETry What)
{
	for (int32 K = TryBefore.Num() - 1; K >= 0; K--) TryBefore[K].Key->Set(TryBefore[K].Value, ECVF_SetByConsole); TryBefore.Reset(); Trying = What; BurntAt = -9; if (What == ETry::Not) return;
	TrySet(TEXT("r.DynamicRes.OperationMode"), 0); TrySet(TEXT("r.ScreenPercentage"), 70); TrySet(TEXT("r.VSync"), 0); TrySet(TEXT("t.MaxFPS"), 0);
	if (What == ETry::Mist) TrySet(TEXT("r.VolumetricFog"), 0); else if (What == ETry::Mirrors) TrySet(TEXT("r.Lumen.Reflections.Allow"), 0); else if (What == ETry::Bounce) TrySet(TEXT("r.Lumen.DiffuseIndirect.Allow"), 0); else if (What == ETry::Mega) TrySet(TEXT("r.MegaLights.Allowed"), 0);
}
void FRideCasino::Trial(float Seconds)
{
	if (Trying == ETry::Not) { if (CasinoTest.GetValueOnGameThread() != 1) return; CasinoTest->Set(0, ECVF_SetByConsole); TryText = TEXT("One thing after the other left out, at 70 of 100 pixels a side. Milliseconds: the whole picture, the game's own share, the drawing thread's.\n"); TrySum[0] = TrySum[1] = TrySum[2] = 0; TryPictures = 0; TriedFor = 0; Try(ETry::All); return; }
	TriedFor += double(Seconds); if (TriedFor < 4) return; TrySum[0] += double(Seconds) * 1000; TrySum[1] += double(FPlatformTime::ToMilliseconds(GGameThreadTime)); TrySum[2] += double(FPlatformTime::ToMilliseconds(GRenderThreadTime)); TryPictures++; if (TriedFor < 8) return; // four seconds until it has settled, four that count
	TryText += FString::Printf(TEXT("%-28s %6.2f %6.2f %6.2f\n"), TryNames[int32(Trying) - 1], TrySum[0] / TryPictures, TrySum[1] / TryPictures, TrySum[2] / TryPictures); TrySum[0] = TrySum[1] = TrySum[2] = 0; TryPictures = 0; TriedFor = 0; if (Trying != ETry::Again) { Try(ETry(int32(Trying) + 1)); return; }
	Try(ETry::Not); FFileHelper::SaveStringToFile(TryText, *(FPaths::ProjectSavedDir() / TEXT("CasinoTest.txt"))); UE_LOG(LogTemp, Display, TEXT("The casino, tried:\n%s"), *TryText); TryText.Reset();
}
