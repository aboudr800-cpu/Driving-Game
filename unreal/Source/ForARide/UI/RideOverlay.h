#pragma once
#include "CoreMinimal.h"
#include "Engine/Texture2D.h"
#include "Styling/SlateBrush.h"
#include "UI/FootView.h"
#include "UI/Sheet.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"

// Hands a Sheet to Unreal, triangle for triangle, once a frame. The sheet is measured in dots of the window.
class SRideOverlay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRideOverlay) {} SLATE_END_ARGS()
	void Construct(const FArguments& Args); void Load(const std::vector<std::string>& Names); // the pictures the sheet may draw, from /Game/UI/T_<name>; one that is missing is left out
	void SetLive(UTexture* T); // what the phone's camera sees, for the picture numbered LivePicture
	TSharedPtr<Ride::Sheet> Sheet; mutable FVector2f Dots = FVector2f(1920, 1080); // Dots: how large the window was when it was last drawn

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Room, const FSlateRect& Cull, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(1, 1); }

private:
	struct FPicture { TStrongObjectPtr<UTexture2D> Texture; FSlateBrush Brush; }; TArray<TUniquePtr<FPicture>> Pictures; FSlateBrush Live; TWeakObjectPtr<UTexture> LiveOf;
};
