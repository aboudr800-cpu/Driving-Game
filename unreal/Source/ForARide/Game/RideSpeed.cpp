#include "Game/RideSpeed.h"
#include "Async/Async.h"
#include "Force/CardMemory.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderCore.h"
#include "RHI.h"

static TAutoConsoleVariable<int32> RoadThrift(TEXT("Ride.Thrift"), 1, TEXT("1: where the graphics card cannot keep up on the road, the game asks for less by itself; 0: it always asks for everything"));

FRideSpeed& FRideSpeed::Get() { static FRideSpeed One; return One; }
void FRideSpeed::Write(const FString& Line) { FFileHelper::SaveStringToFile(FDateTime::Now().ToString() + TEXT("  ") + Line + LINE_TERMINATOR, *(FPaths::ProjectSavedDir() / TEXT("Speed.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append); }

Ride::CardState FRideSpeed::Health() const { const FScopeLock Hold(&Healthy->Lock); return Healthy->Is; }
void FRideSpeed::Back() { for (const auto& [V, Was] : Before) V->Set(Was, ECVF_SetByConsole); Before.Reset(); Pool.bNoRays = false; Thrift = {}; Chosen = 0; if (const IConsoleVariable* const V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize"))) Pool.Full = Pool.Is = V->GetInt(); }
void FRideSpeed::Know(const char* What) { if (IConsoleVariable* const V = IConsoleManager::Get().FindConsoleVariable(UTF8_TO_TCHAR(What))) if (!Before.ContainsByPredicate([V](const TPair<IConsoleVariable*, float>& B) { return B.Key == V; })) Before.Add({V, V->GetFloat()}); }
void FRideSpeed::Save(int32 Step)
{
	for (const Ride::Spares& S : Ride::RoadSpares) Know(S.What); for (const Ride::Level& L : Ride::CardLevels) Know(L.What);
	const auto Put = [&](const char* What) { if (IConsoleVariable* const V = IConsoleManager::Get().FindConsoleVariable(UTF8_TO_TCHAR(What))) for (const auto& [Known, Was] : Before) if (Known == V) { const float To = Pool.bNoRays && FCStringAnsi::Strcmp(What, "r.Lumen.HardwareRayTracing") == 0 ? 0.f : float(Ride::Asked(What, double(Was), Chosen, Step)); if (!FMath::IsNearlyEqual(V->GetFloat(), To)) V->Set(To, ECVF_SetByConsole); } };
	for (const Ride::Spares& S : Ride::RoadSpares) Put(S.What); for (const Ride::Level& L : Ride::CardLevels) if (FCStringAnsi::Strcmp(L.What, "r.Streaming.PoolSize") != 0) Put(L.What); // the textures' share is the Pool's
}
void FRideSpeed::Choose(int32 Level)
{
	if (!bOpen || Level == Chosen) return; Chosen = Level; Save(Thrift.Is); Write(FString::Printf(TEXT("graphics: %s"), Level == 0 ? TEXT("best looks") : Level == 1 ? TEXT("balanced") : TEXT("fast")));
	if (Pool.Full > 0) if (IConsoleVariable* const V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize"))) for (const auto& [Known, Was] : Before) if (Known == V) { Pool.Full = Pool.Is = int(Ride::Asked("r.Streaming.PoolSize", double(Was), Chosen, 0)); V->Set(Pool.Is, ECVF_SetByConsole); }
}

void FRideSpeed::Step(float Seconds, bool bRoad, const FVector& Where, double Kmh, const FString& Map)
{
	if (!bOpen)
	{
		bOpen = true; CardName = GRHIAdapterName; bWrong = CardName.Contains(TEXT("Intel(R) UHD")) || CardName.Contains(TEXT("Intel(R) HD")) || CardName.Contains(TEXT("Intel(R) Iris")) || CardName.Contains(TEXT("Basic Render")) || CardName.Equals(TEXT("AMD Radeon(TM) Graphics"));
		const FString File = FPaths::ProjectSavedDir() / TEXT("Speed.txt"); if (IFileManager::Get().FileSize(*File) > 400000) IFileManager::Get().Delete(*File); Write(FString::Printf(TEXT("---- started, drawn by %s"), *CardName)); if (const IConsoleVariable* const V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize"))) Pool.Full = Pool.Is = V->GetInt();
	}
	const double Dt = double(Seconds), CardMs = double(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles())), GameMs = double(FPlatformTime::ToMilliseconds(GGameThreadTime)), DrawMs = double(FPlatformTime::ToMilliseconds(GRenderThreadTime)); Is.Step(Dt, CardMs, GameMs, DrawMs);
	for (size_t K = 0; K < size_t(EPart::Many); K++) { Parts[K] += (Took[K] - Parts[K]) * .05; }
	if ((Asked += Dt) > .5) { Asked = 0; if (!Ride::CardMemory(*CardName, Is.Used, Is.Budget)) Is.Used = Is.Budget = 0; }
	if ((Felt += Dt) > HealthEvery) { Felt = 0; bool bAsk = false; { const FScopeLock Hold(&Healthy->Lock); if (!Healthy->bBusy) Healthy->bBusy = bAsk = true; } if (bAsk) AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [To = Healthy] { Ride::CardState Got; Ride::CardHealth(Got); const FScopeLock Hold(&To->Lock); To->Is = Got; To->bBusy = false; }); } // on another thread: the card's driver may take its time
	const auto Says = [&](const double (&T)[size_t(EPart::Many)]) { return FString::Printf(TEXT("steps %.1f, people %.1f, traffic %.1f, forest %.1f, screen %.1f"), T[0], T[1], T[2], T[3], T[4]); };
	if (Dt > .04 && Dt < 5 && Told < 20) { Told++; Write(FString::Printf(TEXT("%s %.0f %.0f, %.0f km/h: one picture took %.0f ms; card %.1f, game %.1f (%s), drawing %.1f, memory %.1f of %.1f GB. %s%s"), *Map, Where.X / 100, Where.Y / 100, Kmh, Dt * 1000, CardMs, GameMs, *Says(Took), DrawMs, Is.Used, Is.Budget, bRoad ? TEXT("") : TEXT("menu, house or tunnel; "), *Doing)); }
	if (Is.Time > 60) { const Ride::CardState Card_ = Health(); Write(FString::Printf(TEXT("%s %.0f %.0f: %.0f fps over a minute, worst %.0f ms, %d of %d late. %s. Game: %s. Saving %d of %d, textures %d MB, card at %.0f of %.0f MHz, %.0f degrees, %.0f watts%s. %s"), *Map, Where.X / 100, Where.Y / 100, 1000 * Is.Pictures / FMath::Max(1., Is.Sum), Is.Worst, Is.Late, Is.Pictures, UTF8_TO_TCHAR(Is.Line().c_str()), *Says(Parts), Thrift.Is, Ride::Casino::Thrift::Most, Pool.Is, Card_.Clock, Card_.MostClock, Card_.Heat, Card_.Watts, Card_.bHot ? TEXT(", too hot") : Card_.bPower ? TEXT(", held back by power") : TEXT(""), *Doing)); Is.Fresh(); Told = 0; }
	for (double& T : Took) T = 0;
	if (!bStill && Pool.Step(Is, Dt)) if (IConsoleVariable* const V = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Streaming.PoolSize"))) { Know("r.Streaming.PoolSize"); V->Set(Pool.Is, ECVF_SetByConsole); Save(Thrift.Is); Write(FString::Printf(TEXT("the card's memory is %s (%.1f of %.1f GB): textures get %d MB, ray tracing by the card %s"), Is.Tight() ? TEXT("full") : Is.Used > Is.Budget * .9 ? TEXT("almost full") : TEXT("free again"), Is.Used, Is.Budget, Pool.Is, Pool.bNoRays ? TEXT("off") : TEXT("as chosen"))); }
	if (RoadThrift.GetValueOnGameThread() == 0) { if (Thrift.Is) { Thrift = {}; Save(0); } return; } if (bRoad && Thrift.Step(CardMs, Dt, 14.5)) { Save(Thrift.Is); Write(FString::Printf(TEXT("saving, step %d of %d: the card took %.1f ms"), Thrift.Is, Ride::Casino::Thrift::Most, Thrift.Mean)); }
}
