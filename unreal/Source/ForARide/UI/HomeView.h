// The page House: the player's own houses, done up room by room. On the left what can be changed, below on the right the pictures of what there is to choose, behind it all the house or its garage in the light that was set; for the cars a plan of the garage. The rules are in Homes/Home. Plain C++; painted by unreal/Tests/Hud.cpp. UI/Menu owns one.
#pragma once
#include <functional>
#include "Homes/Home.h"
#include "UI/Sheet.h"

namespace Ride
{
	class HomeView
	{
	public:
		// What the menu tells it before anything else: the cars that may stand in a garage, the friends who are here, and the player's own photographs.
		struct Auto { std::string Id, Name; uint32_t Paint = 0x888888; }; struct Person { uint64_t Id = 0; std::string Name; uint32_t Paint = 0x888888; }; std::vector<Auto> Autos; std::vector<Person> People; std::vector<std::string> Shots;
		enum class Tab : uint8_t { Style, Rooms, Decor, Garage, Cars, Friends, Count }; Tab On = Tab::Style; Homes::Kind Of = Homes::Kind::Glass; int Spot = 0; bool bNames = false; // bNames: letters go into the house's name now

		void List(const Homes::Estate& E); int Rows() const { return int(L.size()); }   // List: works out the rows; first of all, and after every change
		static constexpr int Enter = 9, Card = 100, Place = 1000;                       // what a click means besides -1 and 1: Enter, a card or tab by its number, a place on the plan
		bool Change(int Row, int By, Homes::Estate& E, const std::function<uint32_t()>& Luck); // true when something about a house is another one now
		void Named(Homes::Estate& E);                                                   // the name is typed: put right, and never empty
		void Type(char K, Homes::Estate& E);                                            // 8 takes the last letter back
		void Draw(Sheet& S, const Homes::Estate& E, int Row, double Since, double Dt, const std::function<void(double, double, double, double, int, int)>& Target);

	private:
		enum class Job : uint8_t { House, Tabs, Get, Theme, Luck, Back, Name, Lot, Part, Warm, Bright, Tint, Photo, Spot, Car, Stand, Height, Speed, Under, Lamp, Plate, Hood, Fill, All, Friend };
		struct Line { Job Is; int Nr = 0; }; std::vector<Line> L{{Job::House}, {Job::Tabs}}; std::array<std::optional<Homes::Look>, size_t(Homes::Kind::Count)> Kept; std::optional<Homes::Look> Rolled; // Kept: the player's own look, from before a ready one was tried; Rolled: what chance made last
		struct Shown { std::string Name, Under; int Picture = -1; uint32_t Paint = 0; bool bPaint = false; }; std::vector<Shown> CardsOf(const Line& R, const Homes::Estate& E) const; int Chosen(const Line& R, const Homes::Estate& E) const;
		void Say(const Line& R, const Homes::Estate& E, std::string& Left, std::string& Value, double& Share, std::string& Help) const; void Plan(Sheet& S, const Homes::Home& H, double X, double Y, double W, double High, const std::function<void(double, double, double, double, int)>& Hit) const;
		int Pick = 0, Was = -1, Seen = -1; double Eased = 0, Come = 0; std::string Note; // Pick: the car one looks at, before it is put there
	};
	std::string PhotoSays(const std::string& File); // "For a Ride 2026-12-29 21.47.03 GT2 RS.png": Dec 29, GT2 RS
}
