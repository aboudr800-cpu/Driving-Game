#include "Game/RideMood.h"
#include "Game/RideUnits.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "World/RideForest.h"
#include "World/Weather.h"

static TWeakObjectPtr<UExponentialHeightFogComponent> Mist; static TWeakObjectPtr<ARideForest> Woods; static float MistFull = 0, MistNow = -1, PostsNow = 0; float RideMood::Posts() { return PostsNow; } static float EvNow = 5; float RideMood::White() { return 1.2f * FMath::Pow(2.f, EvNow); } 
// What the living sky is made of, while it is there. Nothing of it is in the level itself, so that the moods that stand still stay exactly as they are.
struct FRideSky
{
	bool bOn = false, bLacks = false; uint32 Round = 0; float Dark = 0, Bolt = 0; FVector Eye = FVector::ZeroVector; TWeakObjectPtr<UWorld> World; TWeakObjectPtr<UDirectionalLightComponent> Sun, Moon; TWeakObjectPtr<USkyAtmosphereComponent> Sphere; TWeakObjectPtr<UVolumetricCloudComponent> Heaps; TWeakObjectPtr<UStaticMeshComponent> Ball; TWeakObjectPtr<APostProcessVolume> Look; TWeakObjectPtr<UMaterialInstanceDynamic> Behind, Cloud; TWeakObjectPtr<UMaterialParameterCollection> All; FVector SunAt = FVector::ZeroVector, MoonAt = FVector::ZeroVector; float SunSoft = -1; TMap<FName, float> Told;
	bool Open(UWorld* W); void Close(); bool News(const TCHAR* Name, float V, float Least) { float& Old = Told.FindOrAdd(FName(Name), 1e30f); if (FMath::Abs(V - Old) <= Least) return false; Old = V; return true; } // News: whether something has changed enough to be worth telling the graphics card
};
static TAutoConsoleVariable<float> Smear(TEXT("Ride.ShadeSmear"), .05f, TEXT("How much softer shade gets with speed, degrees for every metre a second; 0: not at all"));
static TAutoConsoleVariable<float> SunStep(TEXT("Ride.SunStep"), .015f, TEXT("How far sun and moon move on at a time while one stands or rolls, degrees; 0: with every picture, which costs 2 ms of every one"));
static FRideSky Living; float RideMood::Dark() { return Living.bOn ? Living.Dark : FMath::Clamp(PostsNow / 1.2f, 0.f, 1.f); } float RideMood::Brakes() { return FMath::Lerp(6.f, 1.f, FMath::SmoothStep(0.f, .4f, Dark())); }
static TWeakObjectPtr<USkyLightComponent> Dome; static TWeakObjectPtr<UMaterialInstanceDynamic> Above; static TWeakObjectPtr<UExponentialHeightFogComponent> Air; static FLinearColor AirTint; static float DomeFull = 0, AboveFull = 0, RainNow = 0, StormNow = 0; float RideMood::Rain() { return RainNow; } float RideMood::Storm() { return StormNow; }
// Behind clouds the sun is a wide, soft light. Its picture must not show in wet asphalt and windows: there would be a pale disc as big as the car.
static float Mirrored(float Soft) { return 1 - FMath::SmoothStep(1.5f, 8.f, Soft); }

void RideMood::Flash(float F)
{
	if (Living.bOn) { Living.Bolt = F; if (UMaterialInstanceDynamic* M = Living.Behind.Get()) M->SetScalarParameterValue(FName(TEXT("Bolt")), F * White() * 1.6f); if (Air.IsValid()) Air->SetFogInscatteringColor(AirTint + FLinearColor(.55f, .62f, .80f) * (F * White() * .5f)); return; } // at night there is nothing that could be made twice as bright: it brings light of its own
	if (Dome.IsValid()) Dome->SetIntensity(DomeFull * (1 + F * 2.2f)); if (Above.IsValid()) Above->SetScalarParameterValue(FName(TEXT("Level")), AboveFull * (1 + F * 1.8f)); if (Air.IsValid()) Air->SetFogInscatteringColor(AirTint * (1 + F * 2.4f));
}

void RideMood::Lift(UWorld* World, const FVector& Eye)
{
	Living.Eye = Eye; if (!Mist.IsValid() || Mist->GetWorld() != World) { Mist = nullptr; MistNow = -1; Woods = nullptr; for (TActorIterator<ARideForest> F(World); F; ++F) { Woods = *F; break; } for (TActorIterator<AActor> A(World); A; ++A) if (UExponentialHeightFogComponent* F = A->FindComponentByClass<UExponentialHeightFogComponent>()) { Mist = F; if (!(MistFull > 0)) MistFull = F->FogDensity; break; } }
	double Left = FMath::Lerp(1., .22, FMath::SmoothStep(400., 620., Eye.Z / 100)); const Ride::Vec G = Ride::FromUnreal(Eye);
	if (Woods.IsValid()) for (const FVector4& A : Woods->Air) if (const double Far = FMath::Sqrt(FMath::Square(G.X - A.X) + FMath::Square(G.Z - A.Y)); Far < A.Z) Left = FMath::Min(Left, FMath::Lerp(A.W, 1., FMath::SmoothStep(A.Z * .3, A.Z, Far)));
	const float Want = MistFull * float(Left); if (Mist.IsValid() && FMath::Abs(Want - MistNow) > MistFull * .004f) { MistNow = Want; Mist->SetFogDensity(Want); }
}

double RideMood::Apply(UWorld* World, const FString& Name)
{
	FString Text; TSharedPtr<FJsonObject> All; if ((!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectConfigDir() / TEXT("Moods.json"))) && !FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/Moods.json")))) || /* the second is where a packaged game has it */ !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), All) || !All->HasField(Name)) return 1;
	Living.Close(); const TSharedPtr<FJsonObject> M = All->GetObjectField(Name); const auto Of = [&M](const TCHAR* K) { return float(M->GetNumberField(K)); }; const auto At = [&M](const TCHAR* K, int32 I) { return float(M->GetArrayField(K)[I]->AsNumber()); };
	PostsNow = M->HasField(TEXT("posts")) ? Of(TEXT("posts")) : 0; RainNow = M->HasField(TEXT("rain")) ? Of(TEXT("rain")) : 0; StormNow = M->HasField(TEXT("storm")) ? Of(TEXT("storm")) : 0; Dome = nullptr; Above = nullptr; Air = nullptr;
	UMaterialInterface* Sky = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/World/Materials/MI_Sky_%s.MI_Sky_%s"), *Name, *Name)); float Level = Of(TEXT("level")); UTexture* Photo = nullptr; if (Sky) { Sky->GetScalarParameterValue(FName(TEXT("Level")), Level); Sky->GetTextureParameterValue(FName(TEXT("Photo")), Photo); }
	if (double Mean = 0; Sky && M->TryGetNumberField(TEXT("mean"), Mean) && Mean > 0) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Sky, World); Level = float(Of(TEXT("level")) / Mean); D->SetScalarParameterValue(FName(TEXT("Level")), Level); D->SetScalarParameterValue(FName(TEXT("Turn")), Of(TEXT("turn"))); Sky = D; } // a sky whose light follows the file
	if (Sky && StormNow > 0) { UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(Sky); if (!D) { D = UMaterialInstanceDynamic::Create(Sky, World); Sky = D; } Above = D; AboveFull = Level; }
	const TArray<TSharedPtr<FJsonValue>>* Local = nullptr; const bool bLocal = M->TryGetArrayField(TEXT("local"), Local) && Local->Num() > 1; const TArray<TSharedPtr<FJsonValue>>* Glow = nullptr; const bool bGlow = M->TryGetArrayField(TEXT("glow"), Glow) && Glow->Num() > 3; const auto Lit = [&](int32 I) { return bGlow ? float((*Glow)[I]->AsNumber()) : 0.f; };
	for (TActorIterator<AActor> A(World); A; ++A)
	{
		if (const ADirectionalLight* Shines = Cast<ADirectionalLight>(*A)) { if (A->ActorHasTag(TEXT("Moon"))) continue; UDirectionalLightComponent* Sun = CastChecked<UDirectionalLightComponent>(Shines->GetLightComponent()); /* only the level's own: the player's car carries lightning */ Sun->SetIntensity(Of(TEXT("sun"))); Sun->SetVisibility(Of(TEXT("sun")) >= 1); /* one that has set still costs shadows */ Sun->SetLightSourceAngle(Of(TEXT("soft"))); Sun->SetSpecularScale(Mirrored(Of(TEXT("soft")))); Sun->SetTemperature(Of(TEXT("warm"))); A->SetActorRotation(FRotator(-Of(TEXT("high")), 200, 0)); }
		else if (USkyLightComponent* Light = A->FindComponentByClass<USkyLightComponent>()) { Dome = Light; DomeFull = Level; Light->SetIntensity(Level); Light->SourceCubemapAngle = Of(TEXT("turn")); if (UTextureCube* C = Cast<UTextureCube>(Photo)) Light->SetCubemap(C); Light->RecaptureSky(); }
		else if (UExponentialHeightFogComponent* Fog = A->FindComponentByClass<UExponentialHeightFogComponent>()) { const float L = Of(TEXT("level")) * .55f; MistFull = At(TEXT("fog"), 0); MistNow = -1; Mist = Fog; Fog->SetFogDensity(MistFull); Fog->SetFogHeightFalloff(At(TEXT("fog"), 1)); Air = Fog; AirTint = FLinearColor(At(TEXT("tint"), 0) * L, At(TEXT("tint"), 1) * L, At(TEXT("tint"), 2) * L); Fog->SetFogInscatteringColor(AirTint); Fog->SetDirectionalInscatteringColor(FLinearColor(Lit(0), Lit(1), Lit(2)) * Of(TEXT("level"))); Fog->SetDirectionalInscatteringExponent(bGlow ? Lit(3) : 4.f); }
		else if (APostProcessVolume* V = Cast<APostProcessVolume>(*A)) { FPostProcessSettings& S = V->Settings; S.AutoExposureMinBrightness = At(TEXT("ev"), 0); S.AutoExposureMaxBrightness = At(TEXT("ev"), 1); EvNow = (S.AutoExposureMinBrightness + S.AutoExposureMaxBrightness) / 2; const double Sa = double(Of(TEXT("saturation"))), Co = double(Of(TEXT("contrast"))); S.ColorSaturation = FVector4(Sa, Sa, Sa, 1); S.ColorGain = FVector4(1, 1, 1, 1); S.ColorContrast = FVector4(Co, Co, Co, 1); S.bOverride_LocalExposureHighlightContrastScale = S.bOverride_LocalExposureShadowContrastScale = bLocal; if (bLocal) { S.LocalExposureHighlightContrastScale = float((*Local)[0]->AsNumber()); S.LocalExposureShadowContrastScale = float((*Local)[1]->AsNumber()); } }
		else if (AStaticMeshActor* B = Cast<AStaticMeshActor>(*A); B && Sky) { UStaticMeshComponent* C = B->GetStaticMeshComponent(); UMaterialInterface* Has = C->GetMaterial(0); if (Has && (Has->GetName().StartsWith(TEXT("MI_Sky")) || Has->GetMaterial()->GetName() == TEXT("M_Sky"))) C->SetMaterial(0, Sky); }
	}
	if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/World/Materials/MPC_Ride.MPC_Ride"))) UKismetMaterialLibrary::SetScalarParameterValue(World, C, FName(TEXT("Wet")), Of(TEXT("wet"))), UKismetMaterialLibrary::SetScalarParameterValue(World, C, FName(TEXT("Rain")), RainNow), UKismetMaterialLibrary::SetScalarParameterValue(World, C, FName(TEXT("Lamps")), M->HasField(TEXT("lamps")) ? Of(TEXT("lamps")) : 1.f), UKismetMaterialLibrary::SetScalarParameterValue(World, C, FName(TEXT("Tubes")), Dark() * White() * .13f); // signs and tubes shine as much as real ones beside that much daylight
	return double(Of(TEXT("grip")));
}

bool FRideSky::Open(UWorld* W)
{
	if (bOn && World.Get() == W && Sun.IsValid() && Behind.IsValid()) return true; if (World.Get() != W) *this = FRideSky(); World = W; if (bLacks) return false; Told.Reset(); Round = 0; UMaterialInterface* Far = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_SkyLive.M_SkyLive"), nullptr, LOAD_NoWarn | LOAD_Quiet); if (!Far) { bLacks = true; UE_LOG(LogTemp, Warning, TEXT("M_SkyLive is missing: run tools/unreal/unreal_weather.py in the editor")); return false; } // whatever mood there is stays
	UDirectionalLightComponent* S = nullptr; for (TActorIterator<AActor> A(W); A; ++A)
	{
		if (const ADirectionalLight* L = Cast<ADirectionalLight>(*A)) { if (!A->ActorHasTag(TEXT("Moon"))) S = CastChecked<UDirectionalLightComponent>(L->GetLightComponent()); }
		else if (USkyLightComponent* L2 = A->FindComponentByClass<USkyLightComponent>()) Dome = L2; else if (UExponentialHeightFogComponent* F = A->FindComponentByClass<UExponentialHeightFogComponent>()) { Air = F; Mist = F; } else if (APostProcessVolume* V = Cast<APostProcessVolume>(*A)) Look = V;
		else if (const AStaticMeshActor* B = Cast<AStaticMeshActor>(*A)) { const UMaterialInterface* Has = B->GetStaticMeshComponent()->GetMaterial(0); if (Has && (Has->GetName().StartsWith(TEXT("MI_Sky")) || Has->GetMaterial()->GetName().StartsWith(TEXT("M_Sky")))) Ball = B->GetStaticMeshComponent(); }
	}
	if (!S || !Ball.IsValid()) { bLacks = true; return false; } Sun = S; FActorSpawnParameters How; How.ObjectFlags |= RF_Transient;
	if (!Moon.IsValid()) if (ADirectionalLight* L = W->SpawnActor<ADirectionalLight>(How)) { L->Tags.Add(TEXT("Moon")); UDirectionalLightComponent* C = CastChecked<UDirectionalLightComponent>(L->GetLightComponent()); C->SetMobility(EComponentMobility::Movable); C->SetIntensity(0); C->SetAtmosphereSunLight(true); C->SetAtmosphereSunLightIndex(1); C->SetLightSourceAngle(.6f); C->SetUseTemperature(true); C->SetTemperature(7200); C->bCastCloudShadows = true; C->MarkRenderStateDirty(); Moon = C; }
	if (!Sphere.IsValid()) if (ASkyAtmosphere* A = W->SpawnActor<ASkyAtmosphere>(How)) { Sphere = A->GetComponent(); Sphere->SetHeightFogContribution(0); Sphere->SetOtherAbsorptionScale(.0009f); /* half the engine's ozone: with all of it dusk is pink and the road purple */ } // the mist has its own light, from the weather
	if (!Heaps.IsValid()) if (UMaterialInterface* M = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/World/Materials/M_Heaps.M_Heaps"), nullptr, LOAD_NoWarn | LOAD_Quiet)) if (AVolumetricCloud* A = W->SpawnActor<AVolumetricCloud>(How)) { Heaps = A->FindComponentByClass<UVolumetricCloudComponent>(); Cloud = UMaterialInstanceDynamic::Create(M, A); Heaps->SetMaterial(Cloud.Get()); Heaps->SetLayerBottomAltitude(1.3f); Heaps->SetLayerHeight(1.5f); Heaps->SetTracingMaxDistance(35); Heaps->SetViewSampleCountScale(.8f); Heaps->SetReflectionViewSampleCountScale(.4f); }
	if (Moon.IsValid()) Moon->SetVisibility(true); if (Sphere.IsValid()) Sphere->SetVisibility(true); S->bCastCloudShadows = true; S->SetAtmosphereSunLight(true); S->SetAtmosphereSunLightIndex(0); S->SetTemperature(5900); S->SetVisibility(true); S->SetCastShadows(true);
	UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Far, Ball.Get()); Ball->SetMaterial(0, D); Behind = D; Above = nullptr; if (Dome.IsValid()) { Dome->SetIntensity(1); Dome->SetRealTimeCapture(true); } All = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/World/Materials/MPC_Ride.MPC_Ride")); SunAt = MoonAt = FVector::ZeroVector; SunSoft = -1; bOn = true; return true;
}
void FRideSky::Close()
{
	if (!bOn) return; bOn = false; Bolt = 0; if (Moon.IsValid()) Moon->SetVisibility(false); if (Sphere.IsValid()) Sphere->SetVisibility(false); if (Heaps.IsValid()) Heaps->SetVisibility(false); if (Sun.IsValid()) { Sun->bCastCloudShadows = false; Sun->SetAtmosphereSunLight(false); Sun->SetCastShadows(true); } if (Dome.IsValid()) Dome->SetRealTimeCapture(false);
	if (UMaterialParameterCollection* C = All.Get(); C && World.IsValid()) UKismetMaterialLibrary::SetScalarParameterValue(World.Get(), C, FName(TEXT("Snow")), 0); // no snow lies in any of the moods
}

// At night a town lights up the mist and the clouds over it, warm and brightest low down: without that its houses are holes cut out of black.
static Ride::SkyNow Townlit(Ride::SkyNow N, const FString& Map, double Near)
{
	const double Far = Map.Contains(TEXT("Highway")) ? .16 : Map.Contains(TEXT("World")) ? .10 : Map.Contains(TEXT("Canyon")) ? .06 : .01, Adds = N.Dark * (Far * (1 + 1.5 * N.Gloom) + 1.5 * Near), All = N.SkyLux + Adds; /* lux: from afar, and between its houses, where street and shop windows light up the walls */ if (Adds <= 0) return N;
	N.Tint = N.Tint * (N.SkyLux / All) + Ride::Vec{1.10, .90, .68} * (Adds / All); N.SkyLux = All; N.Horizon += Adds / Ride::Pi * (1 - .5 * Near); return N;
}

void RideMood::Sky(UWorld* World, const Ride::SkyNow& Clear, float Town, double Speed)
{
	const Ride::SkyNow Now = World ? Townlit(Clear, World->GetMapName(), double(Town)) : Clear;
	const bool bNew = !Living.bOn || Living.World.Get() != World; if (!World || !Living.Open(World)) return; FRideSky& L = Living; const uint32 Turn = L.Round++ % 4; const auto Due = [&](uint32 K) { return bNew || Turn == K; }; // what is slow is shared out over four pictures
	PostsNow = float(Now.Posts); RainNow = float(Now.Rain); StormNow = float(Now.Storm); L.Dark = float(Now.Dark); EvNow = float(Now.EvLow + Now.EvHigh) / 2;
	// The sun and the moon. Every time a light turns, all its shadows are drawn anew, but in steps one sees them: with a day of 24 minutes, a twentieth of a degree was five jumps a second, and the shade of every tree crept along by fits and starts. So a step is as wide as a point of the picture, except at speed, where nobody sees it and the time is needed.
	const double Least = FMath::Square(FMath::DegreesToRadians(FMath::Max(Speed > 8 ? .05 : .0005, double(SunStep.GetValueOnGameThread()))));
	const auto Shine = [&](UDirectionalLightComponent* C, FVector& Was, const Ride::Vec& Way, double Lux, bool bShadow, const TCHAR* A, const TCHAR* B, const TCHAR* D) { if (!C) return; const bool bShows = Lux > .002; if (L.News(A, bShows, .5f)) C->SetVisibility(bShows); if (!bShows) return; const FVector To = -Ride::WayToUnreal(Way); if (FVector::DistSquared(To, Was) > Least) { Was = To; C->SetWorldRotation(To.Rotation()); } if (L.News(B, float(Lux), float(Lux) * .004f)) C->SetIntensity(float(Lux)); if (L.News(D, bShadow, .5f)) { C->SetCastShadows(bShadow); C->SetForwardShadingPriority(bShadow ? 1 : 0); } }; // mist, smoke and rain take the light of one of the two
	Shine(L.Sun.Get(), L.SunAt, Now.SunWay, Now.SunTop, Now.SunLux > 1, TEXT("sun"), TEXT("sun lux"), TEXT("sun shadow")); Shine(L.Moon.Get(), L.MoonAt, Now.MoonWay, Now.MoonTop, Now.SunLux <= 1 && Now.MoonLux > .02, TEXT("moon"), TEXT("moon lux"), TEXT("moon shadow")); // At 30 m/s a tree's shade moves half a metre with every picture. Sharp, it jumps and looks like a slide show; a camera would smear it. So its edges get softer the faster it goes; twice as much would fit the speed, but is grainy on the dashboard. What mirrors show of the sun stays as it is.
	const float Soft = FMath::Max(float(Now.SunSoft), FMath::Min(3.f, float(Now.SunSoft) + float(FMath::Max(0., Speed - 4)) * Smear.GetValueOnGameThread())); if (L.Sun.IsValid() && FMath::Abs(Soft - L.SunSoft) > .12f) { L.SunSoft = Soft; L.Sun->SetLightSourceAngle(Soft); L.Sun->SetSpecularScale(Mirrored(float(Now.SunSoft))); }
	if (UMaterialInstanceDynamic* M = L.Behind.Get(); M && Due(0))
	{
		const auto Put = [&](const TCHAR* K, double V, double Least = 0) { if (L.News(K, float(V), float(Least))) M->SetScalarParameterValue(FName(K), float(V)); }; const float Lit = White(); Put(TEXT("Stars"), Now.Stars * double(Lit) * .8, .01); Put(TEXT("Turn"), Now.Turn, .004); Put(TEXT("Moon"), Now.Dark * double(Lit) * 2.4 * (1 - Now.Gloom), .01); Put(TEXT("Gloom"), FMath::SmoothStep(.35, .97, Now.Gloom), .002); const Ride::Vec Dull = Now.Tint * (Now.SkyLux / Ride::Pi), Way = Now.MoonWay;
		M->SetVectorParameterValue(FName(TEXT("Dull")), FLinearColor(float(Dull.X), float(Dull.Y), float(Dull.Z))); M->SetVectorParameterValue(FName(TEXT("MoonWay")), FLinearColor(FVector(Ride::WayToUnreal(Way)))); M->SetVectorParameterValue(FName(TEXT("Drift")), FLinearColor(float(Now.DriftX), float(Now.DriftZ), 0)); // the mist's colour is that of the sky's foot, so that the land melts into it
	}
	if (UVolumetricCloudComponent* C = L.Heaps.Get(); C && Due(1))
	{
		const double Veil = 1 - FMath::SmoothStep(.70, .97, Now.Gloom); const bool bShows = Veil > .01 && Now.Cover > .02; if (L.News(TEXT("heaps"), bShows, .5f)) C->SetVisibility(bShows); // under a solid ceiling there is nothing of them to see, and that saves their time
		if (UMaterialInstanceDynamic* M = L.Cloud.Get(); M && bShows) { M->SetScalarParameterValue(FName(TEXT("Cover")), float(Now.Cover)); M->SetScalarParameterValue(FName(TEXT("Veil")), float(Veil)); M->SetVectorParameterValue(FName(TEXT("Drift")), FLinearColor(float(Now.DriftX), float(Now.DriftZ), 0)); M->SetVectorParameterValue(FName(TEXT("Eye")), FLinearColor(L.Eye)); }
	}
	if (UExponentialHeightFogComponent* F = Air.Get(); F && Due(2))
	{
		MistFull = float(Now.Fog); const double K = Now.Horizon * FMath::Lerp(.55, .92, FMath::SmoothStep(.02, .15, Now.Fog)); if (L.News(TEXT("fall"), float(Now.FogFall), .0004f)) F->SetFogHeightFalloff(float(Now.FogFall)); AirTint = FLinearColor(float(Now.Tint.X * K), float(Now.Tint.Y * K), float(Now.Tint.Z * K)); F->SetFogInscatteringColor(AirTint + FLinearColor(.55f, .62f, .80f) * (L.Bolt * White() * .5f)); F->SetDirectionalInscatteringColor(FLinearColor(float(Now.Ember.X * Now.Horizon), float(Now.Ember.Y * Now.Horizon), float(Now.Ember.Z * Now.Horizon))); F->SetDirectionalInscatteringExponent(float(Now.EmberTight));
	}
	if (Due(3)) if (UMaterialParameterCollection* C = L.All.Get()) { const auto Put = [&](const TCHAR* K, double V) { if (L.News(K, float(V), float(V) * .004f)) UKismetMaterialLibrary::SetScalarParameterValue(World, C, FName(K), float(V)); }; Put(TEXT("Wet"), Now.Wet); Put(TEXT("Rain"), Now.Rain); Put(TEXT("Snow"), Now.White); Put(TEXT("Lamps"), Now.Signs); Put(TEXT("Tubes"), Now.Dark * White() * .13); }
	if (APostProcessVolume* V = L.Look.Get()) { FPostProcessSettings& S = V->Settings; S.AutoExposureMinBrightness = float(Now.EvLow); S.AutoExposureMaxBrightness = float(Now.EvHigh); { const float K = float(4 * Now.Dark * (1 - Now.Dark) * (1 - Now.Gloom)); S.bOverride_ColorGain = true; S.ColorGain = FVector4(1 - .13 * K, 1 - .03 * K, 1 - .08 * K, 1); } /* the engine's air turns everything purple while the sun goes down */ S.ColorSaturation = FVector4(Now.Saturation, Now.Saturation, Now.Saturation, 1); S.ColorContrast = FVector4(Now.Contrast, Now.Contrast, Now.Contrast, 1); S.bOverride_LocalExposureHighlightContrastScale = S.bOverride_LocalExposureShadowContrastScale = true; S.LocalExposureHighlightContrastScale = float(Now.Highs); S.LocalExposureShadowContrastScale = float(Now.Shadows); }
}
void RideMood::Clean(UWorld* World, double Blur) { for (TActorIterator<APostProcessVolume> V(World); V; ++V) { FPostProcessSettings& S = V->Settings; S.bOverride_FilmGrainIntensity = S.bOverride_SceneFringeIntensity = S.bOverride_Sharpen = S.bOverride_MotionBlurAmount = true; S.FilmGrainIntensity = S.SceneFringeIntensity = 0; S.bOverride_MotionBlurMax = S.bOverride_MotionBlurTargetFPS = true; S.MotionBlurAmount = float(FMath::Clamp(Blur, 0., 1.)); /* 1: the shutter open for the whole picture */ S.MotionBlurMax = 5; S.MotionBlurTargetFPS = 60; /* just as much at 60 pictures a second as at 120 */ S.Sharpen = .1f; } } // sharpening drew every speck of noise clearer
