#include "Game/RideTube.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SWebBrowser.h"
#include "Widgets/Layout/SConstraintCanvas.h"

void FRideTube::Open(UWorld* World) { In = World; }
void FRideTube::Close() { Stop(); In = nullptr; }
void FRideTube::Stop() { if (Canvas && In.IsValid()) if (UGameViewportClient* const V = In->GetGameViewport()) V->RemoveViewportWidgetContent(Canvas.ToSharedRef()); Page.Reset(); Canvas.Reset(); Now.clear(); Told.clear(); Whole.clear(); Time = Length = 0; bLive = false; Waits = 0; State = -1; }
void FRideTube::Do(const FString& Script) { if (Page) Page->ExecuteJavascript(Script); }

void FRideTube::Play(const std::string& Id, const std::string& List, double From)
{
	const auto Plain = [](const std::string& S) { for (const char C : S) if (!FChar::IsAlnum(TCHAR(C)) && C != '-' && C != '_') return false; return true; }; if (!Plain(Id) || !Plain(List) || (Id.empty() && List.empty()) || !In.IsValid()) return; // nothing but the letters of an address gets into the page
	bPaused = false; bBlocked = false; Time = Length = 0; State = -1; if (Page && bLive && !Id.empty() && List.empty()) { Now = Id; Waits = 0; Do(FString::Printf(TEXT("ride.play('%s',%d)"), UTF8_TO_TCHAR(Id.c_str()), int32(From))); return; } // the player is already here: only the video changes, without a gap
	Stop(); UGameViewportClient* const V = In->GetGameViewport(); if (!V) return; Now = Id.empty() ? List : Id;
	const FString Html = FString::Printf(TEXT("<!doctype html><html><head><meta charset=utf-8><meta name=referrer content=strict-origin-when-cross-origin><title>ride</title><style>html,body,#p{margin:0;width:100%%;height:100%%;background:#000;overflow:hidden}</style></head><body><div id=p></div><script>let P,n=0,V=%d,ids='',w=[],q=0;const say=o=>{n=(n+1)%%10;document.title='ride'+n+JSON.stringify(o)};const ride={play(id,at){P.loadVideoById(id,at)},hold(b){b?P.pauseVideo():P.playVideo()},to(t){P.seekTo(t,true)},skip(b){b<0?P.previousVideo():P.nextVideo()},loud(v){V=v;if(P&&P.setVolume){P.setVolume(v);if(v)P.unMute()}}};")
		TEXT("function onYouTubeIframeAPIReady(){P=new YT.Player('p',{width:'100%%',height:'100%%',%splayerVars:{autoplay:1,controls:0,disablekb:1,playsinline:1,rel:0,start:%d%s},events:{onReady:()=>{ride.loud(V);P.playVideo()},onStateChange:e=>say({state:e.data}),onError:e=>say({error:e.data})}})}")
		TEXT("setInterval(()=>{if(!P||!P.getPlayerState)return;const d=P.getVideoData?P.getVideoData()||{}:{},l=P.getPlaylist&&P.getPlaylist()||[],k=l.join(),o={state:P.getPlayerState(),t:P.getCurrentTime()||0,len:P.getDuration()||0,id:d.video_id||'',title:d.title||'',author:d.author||''};if(k!==ids){ids=k;w=l.slice(0,500);q=0}if(q<w.length){o.songs=w.slice(q,q+150);o.first=q;o.all=w.length;q+=150;o.at=P.getPlaylistIndex()|0}say(o)},400)</script><script src='https://www.youtube.com/iframe_api'></script></body></html>"),
		FMath::RoundToInt32(Vol * 100), Id.empty() ? TEXT("") : *FString::Printf(TEXT("videoId:'%s',"), UTF8_TO_TCHAR(Id.c_str())), int32(From), List.empty() ? TEXT("") : *FString::Printf(TEXT(",listType:'playlist',list:'%s'"), UTF8_TO_TCHAR(List.c_str())));
	SAssignNew(Page, SWebBrowser).InitialURL(TEXT("about:blank")).ShowControls(false).ShowAddressBar(false).ShowErrorMessage(false).SupportsTransparency(false).BrowserFrameRate(30).OnTitleChanged_Lambda([this](const FText& T) { Title(T); });
	SAssignNew(Canvas, SConstraintCanvas).Visibility(EVisibility::HitTestInvisible) + SConstraintCanvas::Slot().Anchors(TAttribute<FAnchors>::CreateLambda([this] { return FAnchors(float(A.X), float(A.Y), float(B.X), float(B.Y)); })).Offset(FMargin(0)).Alignment(FVector2D::ZeroVector)[Page.ToSharedRef()]; V->AddViewportWidgetContent(Canvas.ToSharedRef(), 8); Page->LoadString(Html, TEXT("https://for-a-ride.invalid/")); // under the game's own lettering
}
void FRideTube::Pause(bool bOn) { bPaused = bOn; Do(bOn ? TEXT("ride.hold(true)") : TEXT("ride.hold(false)")); }
void FRideTube::Skip(int32 By) { Do(By < 0 ? TEXT("ride.skip(-1)") : TEXT("ride.skip(1)")); }
void FRideTube::Seek(double S) { Time = S; Do(FString::Printf(TEXT("ride.to(%.2f)"), S)); }
void FRideTube::Loud(double V_) { V_ = FMath::Clamp(V_, 0.0, 1.0); if (FMath::Abs(V_ - Vol) < .008 && Clock - Said < 1.5) return; if (Clock - Said < .06) return; Said = Clock; Vol = V_; if (bLive) Do(FString::Printf(TEXT("ride.loud(%d)"), FMath::RoundToInt32(Vol * 100))); } // said again now and then: the player drops what it hears before it is ready
void FRideTube::Lay(const FVector2D& From, const FVector2D& To, bool bShown) { A = bShown ? From : FVector2D::ZeroVector; B = bShown ? To : FVector2D(.002, .002); } // out of sight it is two dots in a corner, so that the browser goes on
void FRideTube::Tick(double Seconds) { Clock += Seconds; if (!Page || bLive || bBlocked) return; Waits += Seconds; if (Waits > 15) bBlocked = true; }

void FRideTube::Title(const FText& Says)
{
	const FString S = Says.ToString(); if (!S.StartsWith(TEXT("ride")) || S.Len() < 7) return; TSharedPtr<FJsonObject> O; const TSharedRef<TJsonReader<>> R = TJsonReaderFactory<>::Create(S.Mid(5)); if (!FJsonSerializer::Deserialize(R, O) || !O.IsValid()) return; bLive = true; FNews N; bool bAny = false; double D = 0;
	if (O->TryGetNumberField(TEXT("error"), D)) { N.Error = FMath::Max(1, int32(D)); News.Add(N); return; } if (O->TryGetNumberField(TEXT("t"), D)) Time = D; if (O->TryGetNumberField(TEXT("len"), D) && D > 0) Length = D; if (O->TryGetNumberField(TEXT("state"), D)) { const int32 Was = State; State = int32(D); if (State == 0 && Was != 0 && Was != -1) { N.bEnded = true; bAny = true; } }
	FString Id, Name, By; if (O->TryGetStringField(TEXT("id"), Id) && O->TryGetStringField(TEXT("title"), Name) && Id.Len() == 11 && !Name.IsEmpty()) { O->TryGetStringField(TEXT("author"), By); const std::string Is = TCHAR_TO_UTF8(*Id); if (Is != Told) { Told = Now = Is; N.Id = Is; N.Title = TCHAR_TO_UTF8(*Name); N.Artist = TCHAR_TO_UTF8(*By); bAny = true; } }
	const TArray<TSharedPtr<FJsonValue>>* L = nullptr; if (O->TryGetArrayField(TEXT("songs"), L) && L) { double First = 0, Many = 0; O->TryGetNumberField(TEXT("first"), First); O->TryGetNumberField(TEXT("all"), Many); if (First < 1) Whole.clear(); for (const TSharedPtr<FJsonValue>& V : *L) if (const FString One = V->AsString(); One.Len() == 11) Whole.push_back(TCHAR_TO_UTF8(*One)); if (First + double(L->Num()) >= Many) { N.Songs = std::move(Whole); Whole.clear(); if (O->TryGetNumberField(TEXT("at"), D)) N.At = int32(D); bAny = bAny || !N.Songs.empty(); } } /* a long list comes in pieces: a page's title holds 4096 letters */ if (bAny) News.Add(MoveTemp(N));
}
