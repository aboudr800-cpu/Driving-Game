#include "Game/RideMood.h"
#include "Game/RideUnits.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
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

static TWeakObjectPtr<UExponentialHeightFogComponent> Mist; static TWeakObjectPtr<ARideForest> Woods; static float MistFull = 0, MistNow = -1, PostsNow = 0; float RideMood::Posts() { return PostsNow; }
static TWeakObjectPtr<USkyLightComponent> Dome; static TWeakObjectPtr<UMaterialInstanceDynamic> Above; static TWeakObjectPtr<UExponentialHeightFogComponent> Air; static FLinearColor AirTint; static float DomeFull = 0, AboveFull = 0, RainNow = 0, StormNow = 0; float RideMood::Rain() { return RainNow; } float RideMood::Storm() { return StormNow; }
void RideMood::Flash(float F) { if (Dome.IsValid()) Dome->SetIntensity(DomeFull * (1 + F * 2.2f)); if (Above.IsValid()) Above->SetScalarParameterValue(FName(TEXT("Level")), AboveFull * (1 + F * 1.8f)); if (Air.IsValid()) Air->SetFogInscatteringColor(AirTint * (1 + F * 2.4f)); }

void RideMood::Lift(UWorld* World, const FVector& Eye)
{
	if (!Mist.IsValid() || Mist->GetWorld() != World) { Mist = nullptr; MistNow = -1; Woods = nullptr; for (TActorIterator<ARideForest> F(World); F; ++F) { Woods = *F; break; } for (TActorIterator<AActor> A(World); A; ++A) if (UExponentialHeightFogComponent* F = A->FindComponentByClass<UExponentialHeightFogComponent>()) { Mist = F; if (!(MistFull > 0)) MistFull = F->FogDensity; break; } }
	double Left = FMath::Lerp(1., .22, FMath::SmoothStep(400., 620., Eye.Z / 100)); const Ride::Vec G = Ride::FromUnreal(Eye);
	if (Woods.IsValid()) for (const FVector4& A : Woods->Air) if (const double Far = FMath::Sqrt(FMath::Square(G.X - A.X) + FMath::Square(G.Z - A.Y)); Far < A.Z) Left = FMath::Min(Left, FMath::Lerp(A.W, 1., FMath::SmoothStep(A.Z * .3, A.Z, Far)));
	const float Want = MistFull * float(Left); if (Mist.IsValid() && FMath::Abs(Want - MistNow) > MistFull * .004f) { MistNow = Want; Mist->SetFogDensity(Want); }
}

double RideMood::Apply(UWorld* World, const FString& Name)
{
	FString Text; TSharedPtr<FJsonObject> All; if ((!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectConfigDir() / TEXT("Moods.json"))) && !FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Data/Moods.json")))) || /* the second is where a packaged game has it */ !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), All) || !All->HasField(Name)) return 1;
	const TSharedPtr<FJsonObject> M = All->GetObjectField(Name); const auto Of = [&M](const TCHAR* K) { return float(M->GetNumberField(K)); }; const auto At = [&M](const TCHAR* K, int32 I) { return float(M->GetArrayField(K)[I]->AsNumber()); };
	PostsNow = M->HasField(TEXT("posts")) ? Of(TEXT("posts")) : 0; RainNow = M->HasField(TEXT("rain")) ? Of(TEXT("rain")) : 0; StormNow = M->HasField(TEXT("storm")) ? Of(TEXT("storm")) : 0; Dome = nullptr; Above = nullptr; Air = nullptr;
	UMaterialInterface* Sky = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/World/Materials/MI_Sky_%s.MI_Sky_%s"), *Name, *Name)); float Level = Of(TEXT("level")); UTexture* Photo = nullptr; if (Sky) { Sky->GetScalarParameterValue(FName(TEXT("Level")), Level); Sky->GetTextureParameterValue(FName(TEXT("Photo")), Photo); }
	if (double Mean = 0; Sky && M->TryGetNumberField(TEXT("mean"), Mean) && Mean > 0) { UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Sky, World); Level = float(Of(TEXT("level")) / Mean); D->SetScalarParameterValue(FName(TEXT("Level")), Level); D->SetScalarParameterValue(FName(TEXT("Turn")), Of(TEXT("turn"))); Sky = D; } // a sky whose light follows the file
	if (Sky && StormNow > 0) { UMaterialInstanceDynamic* D = Cast<UMaterialInstanceDynamic>(Sky); if (!D) { D = UMaterialInstanceDynamic::Create(Sky, World); Sky = D; } Above = D; AboveFull = Level; }
	const TArray<TSharedPtr<FJsonValue>>* Local = nullptr; const bool bLocal = M->TryGetArrayField(TEXT("local"), Local) && Local->Num() > 1; const TArray<TSharedPtr<FJsonValue>>* Glow = nullptr; const bool bGlow = M->TryGetArrayField(TEXT("glow"), Glow) && Glow->Num() > 3; const auto Lit = [&](int32 I) { return bGlow ? float((*Glow)[I]->AsNumber()) : 0.f; };
	for (TActorIterator<AActor> A(World); A; ++A)
	{
		if (UDirectionalLightComponent* Sun = A->FindComponentByClass<UDirectionalLightComponent>()) { Sun->SetIntensity(Of(TEXT("sun"))); Sun->SetVisibility(Of(TEXT("sun")) >= 1); /* one that has set still costs shadows */ Sun->SetLightSourceAngle(Of(TEXT("soft"))); Sun->SetTemperature(Of(TEXT("warm"))); A->SetActorRotation(FRotator(-Of(TEXT("high")), 200, 0)); }
		else if (USkyLightComponent* Light = A->FindComponentByClass<USkyLightComponent>()) { Dome = Light; DomeFull = Level; Light->SetIntensity(Level); Light->SourceCubemapAngle = Of(TEXT("turn")); if (UTextureCube* C = Cast<UTextureCube>(Photo)) Light->SetCubemap(C); Light->RecaptureSky(); }
		else if (UExponentialHeightFogComponent* Fog = A->FindComponentByClass<UExponentialHeightFogComponent>()) { const float L = Of(TEXT("level")) * .55f; MistFull = At(TEXT("fog"), 0); MistNow = -1; Mist = Fog; Fog->SetFogDensity(MistFull); Fog->SetFogHeightFalloff(At(TEXT("fog"), 1)); Air = Fog; AirTint = FLinearColor(At(TEXT("tint"), 0) * L, At(TEXT("tint"), 1) * L, At(TEXT("tint"), 2) * L); Fog->SetFogInscatteringColor(AirTint); Fog->SetDirectionalInscatteringColor(FLinearColor(Lit(0), Lit(1), Lit(2)) * Of(TEXT("level"))); Fog->SetDirectionalInscatteringExponent(bGlow ? Lit(3) : 4.f); }
		else if (APostProcessVolume* V = Cast<APostProcessVolume>(*A)) { FPostProcessSettings& S = V->Settings; S.AutoExposureMinBrightness = At(TEXT("ev"), 0); S.AutoExposureMaxBrightness = At(TEXT("ev"), 1); const double Sa = double(Of(TEXT("saturation"))), Co = double(Of(TEXT("contrast"))); S.ColorSaturation = FVector4(Sa, Sa, Sa, 1); S.ColorContrast = FVector4(Co, Co, Co, 1); S.bOverride_LocalExposureHighlightContrastScale = S.bOverride_LocalExposureShadowContrastScale = bLocal; if (bLocal) { S.LocalExposureHighlightContrastScale = float((*Local)[0]->AsNumber()); S.LocalExposureShadowContrastScale = float((*Local)[1]->AsNumber()); } }
		else if (AStaticMeshActor* B = Cast<AStaticMeshActor>(*A); B && Sky) { UStaticMeshComponent* C = B->GetStaticMeshComponent(); UMaterialInterface* Has = C->GetMaterial(0); if (Has && (Has->GetName().StartsWith(TEXT("MI_Sky")) || Has->GetMaterial()->GetName() == TEXT("M_Sky"))) C->SetMaterial(0, Sky); }
	}
	if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/World/Materials/MPC_Ride.MPC_Ride"))) UKismetMaterialLibrary::SetScalarParameterValue(World, C, FName(TEXT("Wet")), Of(TEXT("wet"))), UKismetMaterialLibrary::SetScalarParameterValue(World, C, FName(TEXT("Lamps")), M->HasField(TEXT("lamps")) ? Of(TEXT("lamps")) : 1.f); // signs and tubes shine as much as real ones beside that much daylight
	return double(Of(TEXT("grip")));
}
