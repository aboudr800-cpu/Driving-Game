#include "World/RideLamps.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Game/RideMood.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureLightProfile.h"
#include "EngineUtils.h"

namespace { constexpr int32 Most = 40; constexpr double Reach_ = 21000, Fade = 5000; }

void RideBeam(USpotLightComponent* Lamp, float Candelas)
{
	UTextureLightProfile* const Pattern = LoadObject<UTextureLightProfile>(nullptr, TEXT("/Game/World/Textures/T_Beam.T_Beam")); if (!Lamp || !Pattern) return;
	Lamp->SetIESTexture(Pattern); Lamp->SetOuterConeAngle(46); Lamp->SetInnerConeAngle(34); Lamp->SetIntensity(Candelas / FMath::Max(.001f, Pattern->TextureMultiplier));
}

ARideLamps::ARideLamps()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root")); RootComponent->SetMobility(EComponentMobility::Movable); Held.SetNum(Most);
	for (int32 I = 0; I < Most; I++) { USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(*FString::Printf(TEXT("Post%d"), I)); L->SetupAttachment(RootComponent); L->SetMobility(EComponentMobility::Movable); L->SetRelativeRotation(FRotator(-90, 0, 0)); L->SetIntensityUnits(ELightUnits::Candelas); L->SetIntensity(0); L->SetInnerConeAngle(38); L->SetOuterConeAngle(74); L->SetUseTemperature(true); L->SetCastShadows(false); L->SetSourceRadius(12); L->SetVolumetricScatteringIntensity(.4f); L->SetVisibility(false); Lights.Add(L); }
}

void ARideLamps::Open()
{
	for (TActorIterator<AActor> A(GetWorld()); A; ++A) if (ULightComponent* L = A->FindComponentByClass<ULightComponent>()) { const bool bTube = A->ActorHasTag(TEXT("RideTube")), bLot = A->ActorHasTag(TEXT("RideLot")); if (bTube || bLot || A->ActorHasTag(TEXT("RideStop"))) Fixed.Add({L, bTube ? EFixed::Tube : bLot ? EFixed::Lot : EFixed::Stop, L->Intensity}); }
	for (TActorIterator<AActor> A(GetWorld()); A; ++A) for (UActorComponent* C : A->GetComponents()) if (const UInstancedStaticMeshComponent* M = Cast<UInstancedStaticMeshComponent>(C); M && M->GetStaticMesh())
	{
		const FString Name = M->GetStaticMesh()->GetName(); const bool bRoad = Name.EndsWith(TEXT("RoadLamp")); if (!bRoad && !Name.EndsWith(TEXT("StreetLamp"))) continue; const FVector Head = bRoad ? FVector(0, -297, 1135) : FVector(262, 0, 878); // where city_parts.py has the lamp on its arm
		for (int32 I = 0; I < M->GetInstanceCount(); I++) { FTransform T; if (M->GetInstanceTransform(I, T, true)) Posts.Add({T.TransformPosition(Head), bRoad}); }
	}
}

// A lamp that burns by day as it does at night is a glow-worm at noon and blinds the camera after dark: the camera spans thirteen stops and shows them as one. So these follow it a part of the way: a tunnel is dim at noon and bright at night, as it seems to be.
void ARideLamps::Follow(float Bright)
{
	const float Ev = FMath::Log2(FMath::Max(.01f, RideMood::White() / 1.2f)); if (FMath::Abs(Ev - EvWas) < .06f && FMath::Abs(Bright - LampsWas) < .01f) return; EvWas = Ev; LampsWas = Bright;
	for (const FFixed& F : Fixed) if (ULightComponent* L = F.Lamp.Get()) { const float K = F.Kind == EFixed::Tube ? FMath::Pow(2.f, (Ev - 11.15f) * .9f) : F.Kind == EFixed::Lot ? Bright : FMath::Clamp(FMath::Pow(2.f, (Ev - 4.85f) * .6f), .2f, 8.f); L->SetIntensity(F.Full * K); if (F.Kind == EFixed::Tube) L->SetIndirectLightingIntensity(1 + 2.4f * RideMood::Dark()); /* they shine down; at night only what comes back up from road and walls lights the ceiling */ if (F.Kind == EFixed::Lot) L->SetVisibility(Bright > .004f); }
}

void ARideLamps::Show(float Seconds, const FVector& Eye, const FVector& Ahead, float Bright)
{
	Follow(Bright); if (Posts.IsEmpty()) return; Since += Seconds; if (Since > .15f)
	{
		Since = 0; Wanted.Reset(); TArray<TPair<double, int32>> Near; if (Bright > 0) for (int32 I = 0; I < Posts.Num(); I++) { const FVector D = Posts[I].At - Eye; const double Far = D.Size2D(); if (Far < Reach_) Near.Add({Far > 3500 && (D | Ahead) < 0 ? Far * 3 : Far, I}); } // those behind matter less
		Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; }); for (int32 I = 0; I < FMath::Min(Most, Near.Num()); I++) Wanted.Add(Near[I].Value);
	}
	TSet<int32> Free = Wanted; for (const FHeld& H : Held) Free.Remove(H.Post); TArray<int32> Next = Free.Array();
	for (int32 I = 0; I < Most; I++)
	{
		FHeld& H = Held[I]; USpotLightComponent* L = Lights[I]; const bool bStay = H.Post >= 0 && Wanted.Contains(H.Post); H.On = FMath::Clamp(H.On + (bStay ? 1.f : -1.f) * Seconds * 2.5f, 0.f, 1.f);
		if (H.Post >= 0 && !bStay && H.On <= 0) H.Post = -1; if (H.Post < 0 && Next.Num()) { H.Post = Next.Pop(EAllowShrinking::No); const FPost& P = Posts[H.Post]; L->SetWorldLocation(P.At); L->SetAttenuationRadius(P.bRoad ? 3600 : 2800); L->SetTemperature(P.bRoad ? 4100 : 3100); }
		const bool bOn = H.Post >= 0 && H.On > 0; if (L->IsVisible() != bOn) L->SetVisibility(bOn); if (bOn) L->SetIntensity((Posts[H.Post].bRoad ? 13000.f : 7000.f) * Bright * H.On * float(FMath::Clamp((Reach_ - FVector::Dist2D(Posts[H.Post].At, Eye)) / Fade, 0., 1.)));
	}
}
