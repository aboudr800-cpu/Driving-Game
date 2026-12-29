#include "UI/RideOverlay.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/IConsoleManager.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

static TAutoConsoleVariable<int32> MenuLinear(TEXT("Ride.MenuLinear"), 1, TEXT("How the menu's colours are handed to Unreal. If the menu looks washed out or far too dark, set the other one: 0 or 1."));

void SRideOverlay::Construct(const FArguments&) { SetVisibility(EVisibility::HitTestInvisible); ForceVolatile(true); }

void SRideOverlay::Load(const std::vector<std::string>& Names)
{
	Pictures.Empty(); for (const std::string& N : Names)
	{
		const FString Name = FString(TEXT("T_")) + UTF8_TO_TCHAR(N.c_str()); TUniquePtr<FPicture> P = MakeUnique<FPicture>(); UTexture2D* T = LoadObject<UTexture2D>(nullptr, *(FString(TEXT("/Game/UI/")) + Name + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (T) { P->Texture.Reset(T); P->Brush.SetResourceObject(T); P->Brush.ImageSize = FVector2f(float(T->GetSizeX()), float(T->GetSizeY())); P->Brush.DrawAs = ESlateBrushDrawType::Image; } else UE_LOG(LogTemp, Warning, TEXT("No picture %s in /Game/UI: run tools/unreal/unreal_ui.py"), *Name);
		Pictures.Add(MoveTemp(P));
	}
}

void SRideOverlay::SetLive(UTexture* T) { if (LiveOf.Get() == T) return; LiveOf = T; Live.SetResourceObject(T); Live.ImageSize = FVector2f(960, 720); Live.DrawAs = T ? ESlateBrushDrawType::Image : ESlateBrushDrawType::NoDrawType; }

int32 SRideOverlay::OnPaint(const FPaintArgs&, const FGeometry& Room, const FSlateRect&, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle&, bool) const
{
	const FVector2f Size = FVector2f(Room.GetLocalSize()) * Room.Scale; Dots = Size; if (!Sheet || Sheet->Index.empty() || Size.X < 1) return Layer;
	const FSlateRenderTransform To = Room.GetAccumulatedRenderTransform(); const float K = float(Room.GetLocalSize().X) / float(Sheet->Wide); uint8 As[256]; const bool bLinear = MenuLinear.GetValueOnGameThread() != 0; for (int32 I = 0; I < 256; I++) As[I] = bLinear ? uint8(FMath::RoundToInt32(FLinearColor::FromSRGBColor(FColor(uint8(I), 0, 0)).R * 255)) : uint8(I);
	FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer(); const FSlateResourceHandle White = Renderer->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox")); FVector2f Middle(.5f, .5f); if (const FSlateShaderResourceProxy* P = White.GetResourceProxy()) Middle = FVector2f(P->StartUV) + FVector2f(P->SizeUV) * .5f; // the white box may lie on a page with others
	uint32 From = 0; TArray<FSlateVertex> Points; TArray<SlateIndex> Corners; TArray<int32> Now; Now.Init(-1, int32(Sheet->Corners.size()));
	for (const Ride::Sheet::Run& R : Sheet->Runs) // one piece for each stretch with the same picture, in order
	{
		const FPicture* Of = R.Picture >= 0 && R.Picture < Pictures.Num() ? Pictures[R.Picture].Get() : nullptr; const bool bPicture = R.Picture >= 0; Points.Reset(); Corners.Reset(); const bool bLive = R.Picture == Ride::LivePicture && LiveOf.IsValid(); if (bPicture && !bLive && !(Of && Of->Texture.IsValid())) { From = R.End; continue; }
		for (uint32 I = From; I < R.End; I++) { const uint32 Old = Sheet->Index[I]; int32& At = Now[int32(Old)]; if (At < 0) { const Ride::Sheet::Corner& C = Sheet->Corners[Old]; At = Points.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(To, FVector2f(C.X, C.Y) * K, bPicture ? FVector2f(C.U, C.V) : Middle, FColor(As[C.R], As[C.G], As[C.B], C.A))); } Corners.Add(SlateIndex(At)); }
		for (uint32 I = From; I < R.End; I++) Now[int32(Sheet->Index[I])] = -1;
		From = R.End;
		if (Corners.Num()) FSlateDrawElement::MakeCustomVerts(Out, Layer++, bPicture ? Renderer->GetResourceHandle(bLive ? Live : Of->Brush) : White, Points, Corners, nullptr, 0, 0);
	}
	return Layer;
}
