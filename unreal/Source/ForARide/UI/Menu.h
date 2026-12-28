// The menu: big slanted lettering, a row of cards along the bottom, and the car itself standing free in the middle while the camera goes to whatever is being changed. Plain C++, tested by unreal/Tests/Hud.cpp.
// Left and right pick a card and it shows on the car at once; up and down change the row; the shoulder buttons change the page.
#pragma once
#include "Sheet.h"

namespace Ride
{
	enum class Units : uint8_t { Miles, Kilometres }; enum class MapWhen : uint8_t { Auto, Always, Never };
	struct Look { std::array<int, 5> Of{}; }; // paint, finish, rims, calipers, glass: which card of each row
	struct Choices // kept between games as Text
	{
		int Place = 0, Mood = 0, Car = 4; std::array<Look, 9> Looks; Units Measure = Units::Miles; MapWhen Map = MapWhen::Auto; double Gauge = 1, Volume = 1, View = 70; bool bGaugeInside = true;
		Choices() { Looks[4].Of[0] = 6; } // the GT2 RS begins in jet black, as in the target pictures
		std::string Text() const; void Read(const std::string& From);
	};
	struct CarCard { std::string Id, Name, Class; int Score = 0; double Power = 0, Weight = 0, Top = 0, Sixty = 0; std::array<double, 5> Bars{}; std::vector<uint32_t> Paints; }; // hp, kg, m/s, seconds
	const std::vector<CarCard>& CarCards();
	const std::vector<std::string>& PictureNames(); // the pictures the menu draws with, by number: tools/unreal/pictures/T_<name>.png

	// What the cards of the garage do to a car's materials. Colours as on a screen.
	struct Coat { double Metal = 0, Rough = .35, Varnish = 1; };
	struct Dress { Ink Paint, Rim, Caliper; Coat Finish; bool bRim = false, bCaliper = false; double Tint = -1; }; // bRim, bCaliper: other than built; Tint below 0: as built
	Dress Worn(const Choices& C, int Car);

	enum class Press : uint8_t { Up, Down, Left, Right, Accept, Back, NextPage, LastPage };
	enum class Focus : uint8_t { Whole, Side, Wheel, Glass }; // where the camera should look
	class Menu
	{
	public:
		enum Page { Drive, Cars, Garage, Settings, Pages }; int At = Drive, Row = 0; bool bOpen = false; double Shown = 0;
		std::vector<std::string> Places{"Forest"}, Moods{"Damp"}; // what there is to choose from
		enum class Asks : uint8_t { Nothing, Go, Car, Look, Mood, Place, Setting }; // what the game has to do about it
		Asks Take(Press P, Choices& C); Asks Point(double X, double Y, bool bClick, Choices& C); // the mouse, in the sheet's measure
		void Draw(Sheet& S, const Choices& C, double Dt); Focus Where() const { return At == Cars ? Focus::Side : At != Garage ? Focus::Whole : Row == 2 || Row == 3 ? Focus::Wheel : Row == 4 ? Focus::Glass : Focus::Whole; }
		int Rows() const, Count(const Choices& C) const, Chosen(const Choices& C) const;
	private:
		struct Target { double X0, Y0, X1, Y1; int Page, Row, Card; }; std::vector<Target> Targets; double Eased = 0, Since = 9; int Was = -1; std::array<double, 5> Bars{}; double Tab = 0;
		void Card(Sheet& S, const Choices& C, int Nr, double X, double Foot, double On) const; Spot2 CardSize() const; Asks Set(int Nr, Choices& C); void Go(int To); void Facts(Sheet& S, const Choices& C, double Dt); void Options(Sheet& S, const Choices& C);
	};
}
