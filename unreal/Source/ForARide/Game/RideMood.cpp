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
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "World/RideForest.h"

static TWeakObjectPtr<UExponentialHeightFogComponent> Mist; static TWeakObjectPtr<ARideForest> Woods; static float MistFull = 0, MistNow = -1;
void RideMood::Lift(UWorld* World, const FVector& Eye)
{
	if (!Mist.IsValid() || Mist->GetWorld() != World) { Mist = nullptr; MistNow = -1; Woods = nullptr; for (TActorIterator<ARideForest> F(World); F; ++F) { Woods = *F; break; } for (TActorIterator<AActor> A(World); A; ++A) if (UExponentialHeightFogComponent* F = A->FindComponentByClass<UExponentialHeightFogComponent>()) { Mist = F; if (!(MistFull > 0)) MistFull = F->FogDensity; break; } }
	double Left = FMath::Lerp(1., .22, FMath::SmoothStep(400., 620., Eye.Z / 100)); const Ride::Vec G = Ride::FromUnreal(Eye);
	if (Woods.IsValid()) for (const FVector4& A : Woods->Air) if (const double Far = FMath::Sqrt(FMath::Square(G.X - A.X) + FMath::Square(G.Z - A.Y)); Far < A.Z) Left = FMath::Min(Left, FMath::Lerp(A.W, 1., FMath::SmoothStep(A.Z * .3, A.Z, Far)));
	const float Want = MistFull * float(Left); if (Mist.IsValid() && FMath::Abs(Want - MistNow) > MistFull * .004f) { MistNow = Want; Mist->SetFogDensity(Want); }
}

double RideMood::Apply(UWorld* World, const FString& Name)
{
	FString Text; TSharedPtr<FJsonObject> All; if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectConfigDir() / TEXT("Moods.json"))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), All) || !All->HasField(Name)) return 1;
	const TSharedPtr<FJsonObject> M = All->GetObjectField(Name); const auto Of = [&M](const TCHAR* K) { return float(M->GetNumberField(K)); }; const auto At = [&M](const TCHAR* K, int32 I) { return float(M->GetArrayField(K)[I]->AsNumber()); };
	UMaterialInterface* Sky = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/World/Materials/MI_Sky_%s.MI_Sky_%s"), *Name, *Name)); float Level = Of(TEXT("level")); UTexture* Photo = nullptr; if (Sky) { Sky->GetScalarParameterValue(FName(TEXT("Level")), Level); Sky->GetTextureParameterValue(FName(TEXT("Photo")), Photo); }
	for (TActorIterator<AActor> A(World); A; ++A)
	{
		if (UDirectionalLightComponent* Sun = A->FindComponentByClass<UDirectionalLightComponent>()) { Sun->SetIntensity(Of(TEXT("sun"))); Sun->SetLightSourceAngle(Of(TEXT("soft"))); Sun->SetTemperature(Of(TEXT("warm"))); A->SetActorRotation(FRotator(-Of(TEXT("high")), 200, 0)); }
		else if (USkyLightComponent* Light = A->FindComponentByClass<USkyLightComponent>()) { Light->SetIntensity(Level); Light->SourceCubemapAngle = Of(TEXT("turn")); if (UTextureCube* C = Cast<UTextureCube>(Photo)) Light->SetCubemap(C); Light->RecaptureSky(); }
		else if (UExponentialHeightFogComponent* Fog = A->FindComponentByClass<UExponentialHeightFogComponent>()) { const float L = Of(TEXT("level")) * .55f; MistFull = At(TEXT("fog"), 0); MistNow = -1; Mist = Fog; Fog->SetFogDensity(MistFull); Fog->SetFogHeightFalloff(At(TEXT("fog"), 1)); Fog->SetFogInscatteringColor(FLinearColor(At(TEXT("tint"), 0) * L, At(TEXT("tint"), 1) * L, At(TEXT("tint"), 2) * L)); }
		else if (APostProcessVolume* V = Cast<APostProcessVolume>(*A)) { FPostProcessSettings& S = V->Settings; S.AutoExposureMinBrightness = At(TEXT("ev"), 0); S.AutoExposureMaxBrightness = At(TEXT("ev"), 1); const double Sa = double(Of(TEXT("saturation"))), Co = double(Of(TEXT("contrast"))); S.ColorSaturation = FVector4(Sa, Sa, Sa, 1); S.ColorContrast = FVector4(Co, Co, Co, 1); }
		else if (AStaticMeshActor* B = Cast<AStaticMeshActor>(*A); B && Sky) { UStaticMeshComponent* C = B->GetStaticMeshComponent(); UMaterialInterface* Has = C->GetMaterial(0); if (Has && Has->GetName().StartsWith(TEXT("MI_Sky"))) C->SetMaterial(0, Sky); }
	}
	if (UMaterialParameterCollection* C = LoadObject<UMaterialParameterCollection>(nullptr, TEXT("/Game/World/Materials/MPC_Ride.MPC_Ride"))) UKismetMaterialLibrary::SetScalarParameterValue(World, C, FName(TEXT("Wet")), Of(TEXT("wet")));
	return double(Of(TEXT("grip")));
}
