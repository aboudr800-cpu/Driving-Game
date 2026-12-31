#pragma once
#include "CoreMinimal.h"
#include "Engine/TextureRenderTarget2D.h"
#include "UObject/StrongObjectPtr.h"
#include <string>
#include <vector>

class FWidgetRenderer; class SWebBrowser; class UWorld;

// A YouTube video: YouTube's own player in Unreal's browser, drawn out of sight onto a picture of its own (Film). RideCabin paints that onto the glass of the car's screen, so hands, wheel and sleeves stand before it like before anything else in the car. It is steered with a line of JavaScript, and says how it is by the title of its page. One for the player's own car, one for the nearest friend who watches something.
class FRideTube
{
public:
	struct FNews { int32 Error = 0; bool bEnded = false; std::string Id, Title, Artist; std::vector<std::string> Songs; int32 At = 0; }; // Songs, At: what a playlist holds, and where it begins
	void Open(UWorld* World); void Close(); void Play(const std::string& Id, const std::string& List, double From = 0); void Stop(); void Pause(bool bOn); void Skip(int32 By); void Seek(double Seconds); void Loud(double V); // V: 0 to 1
	UTextureRenderTarget2D* Film() const { return bLive ? Reel.Get() : nullptr; } // the video as it is now, 1280 x 720
	void Tick(double Seconds); TArray<FNews> News; bool On() const { return !Now.empty(); } bool Runs() const { return bLive && !Now.empty() && State == 1; } const std::string& What() const { return Now; } double Time = 0, Length = 0; bool bLive = false, bBlocked = false; // News: emptied by whoever reads it; bBlocked: YouTube has not answered

private:
	void Draw(double Seconds); void Title(const FText& Says); void Do(const FString& Script); TWeakObjectPtr<UWorld> In; TSharedPtr<SWebBrowser> Page; TStrongObjectPtr<UTextureRenderTarget2D> Reel; FWidgetRenderer* Lamp = nullptr; double Drawn = 0; std::string Now, Told; std::vector<std::string> Whole; double Waits = 0, Said = -9, Clock = 0, Vol = .6; int32 State = -1; bool bPaused = false;
};
