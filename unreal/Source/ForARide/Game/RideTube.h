#pragma once
#include "CoreMinimal.h"
#include <string>
#include <vector>

class SConstraintCanvas; class SWebBrowser; class UWorld; struct FAnchors;

// A YouTube video: YouTube's own player in Unreal's browser, laid over the car's screen while the player leans over to it, and only heard the rest of the time. It is steered with a line of JavaScript, and says how it is by the title of its page. One for the player's own car, one for the nearest friend who watches something.
class FRideTube
{
public:
	struct FNews { int32 Error = 0; bool bEnded = false; std::string Id, Title, Artist; std::vector<std::string> Songs; int32 At = 0; }; // Songs, At: what a playlist holds, and where it begins
	void Open(UWorld* World); void Close(); void Play(const std::string& Id, const std::string& List, double From = 0); void Stop(); void Pause(bool bOn); void Skip(int32 By); void Seek(double Seconds); void Loud(double V); // V: 0 to 1
	void Lay(const FVector2D& From, const FVector2D& To, bool bShown); // where its picture is, 0 to 1 across the window
	void Tick(double Seconds); TArray<FNews> News; bool On() const { return !Now.empty(); } bool Runs() const { return bLive && !Now.empty() && State == 1; } const std::string& What() const { return Now; } double Time = 0, Length = 0; bool bLive = false, bBlocked = false; // News: emptied by whoever reads it; bBlocked: YouTube has not answered

private:
	void Title(const FText& Says); void Do(const FString& Script); TWeakObjectPtr<UWorld> In; TSharedPtr<SConstraintCanvas> Canvas; TSharedPtr<SWebBrowser> Page; FVector2D A = FVector2D::ZeroVector, B = FVector2D(.002, .002); std::string Now, Told; std::vector<std::string> Whole; double Waits = 0, Said = -9, Clock = 0, Vol = .6; int32 State = -1; bool bPaused = false;
};
