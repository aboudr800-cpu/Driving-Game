#include "Game/RideTest.h"
#include "Engine/Engine.h"
#include "Game/RideSpeed.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderCore.h"
#include "RHI.h"

void FRideTest::Set(const TCHAR* Name, float To) { if (IConsoleVariable* const V = IConsoleManager::Get().FindConsoleVariable(Name)) { Before.Add({V, V->GetFloat()}); V->Set(To, ECVF_SetByConsole); } else Trial.NotHere(); }
void FRideTest::Back(int32 Keep) { while (Before.Num() > Keep) { const TPair<IConsoleVariable*, float> Last = Before.Pop(); Last.Key->Set(Last.Value, ECVF_SetByConsole); } }

void FRideTest::Begin(const Ride::RideMap& Map, const FString& What)
{
	bAsked = false; Said = 9; TArray<FString> News; FFileHelper::LoadFileToStringArray(News, *(FPaths::ProjectDir() / TEXT("Data/News.txt"))); FString Of; for (const FString& N : News) if (N.StartsWith(TEXT("#"))) { Of = N.Mid(1).TrimStartAndEnd(); break; } // the newest news: which version this is
	Head = FString::Printf(TEXT("%s  version %s; %s; %dx%d; %s"), *FDateTime::Now().ToString(), Of.IsEmpty() ? TEXT("?") : *Of, *What, GSystemResolution.ResX, GSystemResolution.ResY, *FRideSpeed::Get().Card()); FRideSpeed::Get().HealthEvery = 2;
	Before.Reset(); Set(TEXT("r.VSync"), 0); Set(TEXT("t.MaxFPS"), 0); Always = Before.Num(); const Ride::SpeedTrial::Act First = Trial.Begin(Map); Do(First);
}
void FRideTest::Do(Ride::SpeedTrial::Act What)
{
	using A = Ride::SpeedTrial::Act; if (What == A::None) return; if (What == A::Done) { Finish(); return; }
	if (What == A::Place)
	{
		const Ride::SpeedTrial::Leg& L = Trial.Is(); Show(L.Hour, L.Weather, L.bSeat); Put(Trial.StartOf(), L.Fast);
		if (Trial.Trying()) { Set(TEXT("Ride.Thrift"), 0); Set(TEXT("r.DynamicRes.OperationMode"), 0); Set(TEXT("r.ScreenPercentage"), float(Ride::SpeedTrial::Pixels)); Always = Before.Num(); FRideSpeed::Get().bStill = true; } return; // from here on nothing may save by itself, or it would hide what things cost
	}
	Back(Always); Cars(true); const Ride::SpeedTrial::Cost& C = Trial.Out(); if (FCStringAnsi::Strcmp(C.What, "traffic") == 0) Cars(false); else if (C.What[0]) Set(UTF8_TO_TCHAR(C.What), float(C.To));
}
void FRideTest::Step(float Seconds, int32 Point, double Kmh)
{
	const FRideSpeed& S = FRideSpeed::Get(); Ride::SpeedTrial::Reading R; R.Ms = double(Seconds) * 1000; R.Card = double(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())); R.Game = double(FPlatformTime::ToMilliseconds(GGameThreadTime)); R.Draw = double(FPlatformTime::ToMilliseconds(GRenderThreadTime)); R.Used = S.Now().Used; R.Budget = S.Now().Budget; R.Kmh = Kmh; R.Point = Point; R.bFront = FApp::HasFocus(); R.State = S.Health();
	if ((Said += double(Seconds)) > .5 && GEngine) { Said = 0; GEngine->AddOnScreenDebugMessage(7707, .7f, FColor::White, FString::Printf(TEXT("Speed test: %s   %d of %d seconds   %s   (F7 stops it)"), UTF8_TO_TCHAR(Trial.Doing()), int32(Trial.Gone()), int32(Ride::SpeedTrial::Length()), UTF8_TO_TCHAR(S.Now().Line().c_str()))); }
	Do(Trial.Step(double(Seconds), R));
}
void FRideTest::Stop(bool bGone) { if (!Trial.On()) return; Trial.Stop(); Finish(bGone); }
void FRideTest::Finish(bool bGone)
{
	Back(0); Always = 0; FRideSpeed::Get().HealthEvery = 10; FRideSpeed::Get().bStill = false; if (Over) Over(bGone); const FString Says = UTF8_TO_TCHAR(Trial.Report(TCHAR_TO_UTF8(*Head)).c_str()), To = FPaths::ProjectSavedDir(); const auto Utf = FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM;
	FFileHelper::SaveStringToFile(Says, *(To / TEXT("SpeedTest.txt")), Utf); FFileHelper::SaveStringToFile(Head + TEXT("  ") + UTF8_TO_TCHAR(Trial.Short().c_str()) + LINE_TERMINATOR, *(To / TEXT("SpeedTests.txt")), Utf, &IFileManager::Get(), FILEWRITE_Append); UE_LOG(LogTemp, Display, TEXT("The speed test:\n%s"), *Says);
	if (GEngine && !bGone) { GEngine->AddOnScreenDebugMessage(7707, 40, FColor::White, TEXT("The speed test is over. All of it is in Saved/SpeedTest.txt")); for (const std::string& F : Trial.Found()) GEngine->AddOnScreenDebugMessage(-1, 40, FColor::White, UTF8_TO_TCHAR(F.c_str())); } if (bQuit) { bQuit = false; FPlatformMisc::RequestExit(false); }
}
