// Taking pictures: the phone one pulls out on foot, and the big camera for whoever wants every dial. Both are real lenses in numbers: focal length, aperture, where it is sharp and how deep. Plain C++, no Unreal; tested by unreal/Tests/Foot.cpp.
#pragma once
#include <string>
#include <vector>
#include "Foot/Walker.h"

namespace Ride
{
	// What one picture is taken with. Mm as on full film, 36 mm wide; Focus in metres; Ev: brighter or darker, in stops; Look: a row of Looks(); Shape: a row of Shapes().
	struct Shot { Vec At; double Yaw = 0, Pitch = 0, Roll = 0, Mm = 50, F = 4, Focus = 6, Ev = 0, Crop = 1; int Look = 0, Shape = 0; bool bMirror = false; }; // Crop: how much smaller than full film the sensor is, for how blurred things get
	double FieldOfView(double Mm, double Focus);                                                   // degrees across; a real lens closes in a little when it focuses close
	struct Depth { double Near, Far; }; Depth SharpFrom(double Mm, double F, double Focus, double Crop = 1); // from where to where things look sharp; Far below 0: to the horizon
	struct PhotoLook { const char* Name; double Saturation, Contrast, Warm, Tint, Lift, Fade, Vignette, Grain; }; const std::vector<PhotoLook>& Looks(); // Warm: above 0 towards orange; Lift: of the shadows; Fade: how far black turns grey
	struct PhotoShape { const char* Name; double Wide; }; const std::vector<PhotoShape>& Shapes(); // width for a height of 1, 0 as the screen is
	std::string PictureName(const std::string& When, const std::string& Car, const std::string& Place, int Nr); // of the file, with nothing in it that a file may not be called

	// Focuses by itself on what is in the middle of the picture: a ray to the cars, the ground and the trees. Metres, at most Far.
	double Ahead(const RideMap& Map, const Vec& From, const Vec& Way, const std::vector<CarShape>& Cars, const std::vector<Vec>& Faces, double Far = 400);
	Vec WayOf(double Yaw, double Pitch); // where a gaze goes

	// The hand that holds a lens is never quite still.
	struct HandShake { double X = 0, Y = 0, Vx = 0, Vy = 0; uint32_t Seed = 7; void Update(double Dt, double Much); };

	struct PhoneInput { bool bShow = false, bShoot = false, bFlip = false, bTimer = false, bClose = false, bAcross = false, bLight = false, bPage = false; int Zoom = 0, Look = 0; }; // bPage: from the camera to the casino's page and back; buttons just pressed; bClose: eyes close to the screen, held; bAcross: held sideways or upright; bLight: its little lamp
	struct PhonePose { Vec At, Right, Up, Out; double Lit = 0; }; // in front of the eyes: metres to the right, up and ahead of them, its own axes; Out: the way its screen faces
	class Phone
	{
	public:
		// One step on foot. Sharp: what Ahead found. Returns true at the moment a picture is taken.
		bool Step(const PhoneInput& In, const Walker& Who, double Sharp, double Dt);
		bool Out() const { return Raised > .02; } bool Up() const { return Raised > .6; } bool Paged() const { return bPaged; } bool Selfie() const { return bSelfie; } bool Lit() const { return bLight && Up(); } double Across() const { return Tilted; } double Raise() const { return Raised; } double Close() const { return Near; } double Flash() const { return Blink; } double Countdown() const { return Left; } // Close: 0 the phone in the hand, 1 its screen fills the view; Flash: the screen goes dark for a blink
		static const std::vector<double>& Lenses(); int Lens() const { return Nr; } std::string LensName() const; bool bTimer = false;
		Shot Picture(const Walker& Who) const;             // what its camera sees now
		PhonePose Pose() const; uint8_t Hand() const { return uint8_t(!Up() ? 0 : bSelfie ? 2 : 1); } bool bShutterHeard = false, bTickHeard = false; int Taken = 0; int Look = 0;
	private:
		double Raised = 0, Turned = 0, Tilted = 1,  Near = 0, Blink = 0, Left = 0, Focus = 3, Mm = 24, Time = 0; int Nr = 1; bool bSelfie = false, bWanted = false, bSide = true, bLight = false, bPaged = false; HandShake Shake;
	};

	// The big camera. It flies where it is told, softly, never far from the car and never into anything.
	enum class Dial : uint8_t { Lens, Aperture, Focus, Light, Tilt, Look, Shape, Lines, Steady, Count };
	struct CameraInput { double Along = 0, Across = 0, Rise = 0, TurnBy = 0, LookBy = 0, Zoom = 0; bool bFast = false, bRound = false; }; // bRound: round the car instead of free
	class PhotoCamera
	{
	public:
		Shot Now; bool bAuto = true, bLines = true, bSteady = true; Dial On = Dial::Lens; // bAuto: focuses by itself; bLines: thirds on the screen, never in the picture
		void Open(const Vec& Eye, double Yaw, double Pitch, double Fov, const Vec& Around); void Step(const CameraInput& In, const RideMap& Map, const std::vector<CarShape>& Cars, const std::vector<Vec>& Faces, double Dt);
		void Turn(int By); std::string NameOn(Dial D) const, Value(Dial D) const; Shot Picture() const; // Turn: the dial that is on, one click
	private:
		Vec Vel, Mid; double Yaw = 0, Pitch = 0, Found = 6; HandShake Shake;
	};
}
