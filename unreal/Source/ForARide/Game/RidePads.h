#pragma once
#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "Force/PadLoop.h"

// Controllers. Unreal hears Xbox controllers by itself, but gives each to a player of its own: the one Windows calls the second (after a virtual pad, a wheel with a pad's face, or a pad plugged in anew) steers nobody here. This hands every controller to the one player, and brings in PlayStation controllers, which Unreal does not know. RideCar owns one, for the player's own car.
class FRidePads
{
public:
	void Open(); void Close(); void Tick(); std::string Says() const; // Tick: once a picture, before keys are asked for. Says: for the menu's page of the controls
	~FRidePads() { Close(); }

private:
	struct FHeard { FKey Key; bool bAxis = false, bDown = false; float Value = 0; };
	class FEars : public IInputProcessor
	{
	public:
		TArray<FHeard> Heard; virtual void Tick(const float, FSlateApplication&, TSharedRef<ICursor>) override {} virtual const TCHAR* GetDebugName() const override { return TEXT("RidePads"); }
		virtual bool HandleKeyDownEvent(FSlateApplication&, const FKeyEvent& E) override; virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& E) override; virtual bool HandleAnalogInputEvent(FSlateApplication&, const FAnalogInputEvent& E) override;
	};
	TSharedPtr<FEars> Ears; Ride::PadLoop Sony;
};
