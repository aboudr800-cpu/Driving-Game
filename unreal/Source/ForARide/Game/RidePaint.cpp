#include "Game/RidePaint.h"
#include "CanvasItem.h"
#include "CanvasTypes.h"
#include "Engine/Canvas.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "RenderUtils.h"
#include "TextureResource.h"

void RidePaint(UObject* World, UTextureRenderTarget2D* Onto, const Ride::Sheet& What, TFunctionRef<UTexture*(int32)> Which)
{
	if (!World || !Onto) return; UCanvas* Canvas = nullptr; FVector2D Size; FDrawToRenderTargetContext Context; UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(World, Onto, Canvas, Size, Context); if (!Canvas) return;
	uint32 From = 0; TArray<FCanvasUVTri> Tris; for (const Ride::Sheet::Run& R : What.Runs)
	{
		Tris.Reset(int32((R.End - From) / 3)); const auto Put = [&What](uint32 I, FVector2D& At, FVector2D& Uv, FLinearColor& C) { const Ride::Sheet::Corner& K = What.Corners[What.Index[I]]; At = FVector2D(K.X, K.Y); Uv = FVector2D(K.U, K.V); C = FLinearColor::FromSRGBColor(FColor(K.R, K.G, K.B, K.A)); };
		for (uint32 I = From; I + 2 < R.End; I += 3) { FCanvasUVTri& T = Tris.AddDefaulted_GetRef(); Put(I, T.V0_Pos, T.V0_UV, T.V0_Color); Put(I + 1, T.V1_Pos, T.V1_UV, T.V1_Color); Put(I + 2, T.V2_Pos, T.V2_UV, T.V2_Color); }
		From = R.End; const UTexture* const Pic = R.Picture < 0 ? nullptr : Which(R.Picture); const FTexture* Of = R.Picture < 0 ? GWhiteTexture : Pic ? Pic->GetResource() : nullptr; if (!Of || !Tris.Num()) continue;
		FCanvasTriangleItem Item(Tris, Of); Item.BlendMode = R.Picture < 0 ? SE_BLEND_Translucent : SE_BLEND_Opaque; Canvas->DrawItem(Item);
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(World, Context);
}
