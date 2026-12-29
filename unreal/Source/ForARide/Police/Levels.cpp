#include "Levels.h"

namespace Ride
{
	const std::vector<Skill>& Levels()
	{
		static const std::vector<Skill> List = []
		{
			Skill E; E.Id = "easy"; E.Name = "Easy"; E.Fleet = {PoliceKind::Explorer};
			E.Grip = .68; E.Line = 0; E.Think = .2; E.Look = 2.4; E.Gates = 3; E.Margin = .9; E.Push = .9; E.Dare = 1; E.Slip = .1; E.React = .55; E.Sight = 330; E.Side = 1; E.Guess = 0; E.GiveUp = 15;
			E.Cars = 1; E.Calls = 1; E.First = 30; E.Join = 30; E.Arrive = 60; E.Wreck = 9; E.Rest = 7; E.Hold = 4; E.Power = .86; E.Tires = .94; E.Lift = .1; E.Lag = 400;
			Skill M; M.Id = "medium"; M.Name = "Medium"; M.Fleet = {PoliceKind::Charger};
			M.Grip = .8; M.Line = .55; M.Think = .12; M.Look = 3.2; M.Gates = 5; M.Margin = .6; M.Push = .92; M.Dare = 1; M.Slip = .05; M.React = .3; M.Sight = 380; M.Side = 1.5; M.Guess = 1; M.GiveUp = 18;
			M.Cars = 2; M.Calls = 3; M.First = 22; M.Join = 22; M.Arrive = 60; M.Wreck = 11; M.bWrongWay = true; M.bBeside = true; M.Rest = 7; M.Hold = 3; M.Power = .95; M.Tires = 1; M.Lift = .06; M.Lag = 400;
			Skill H; H.Id = "hard"; H.Name = "Hard"; H.Fleet = {PoliceKind::Viper, PoliceKind::Charger, PoliceKind::Viper};
			H.Grip = .95; H.Line = 1; H.Think = .08; H.Look = 4; H.Gates = 7; H.Margin = .2; H.Push = 1; H.Dare = 2.4; H.Slip = .01; H.React = .1; H.Sight = 470; H.Side = 2.4; H.Guess = 2; H.GiveUp = 26;
			H.Cars = 4; H.Calls = 12; H.First = 3; H.Join = 6; H.Arrive = 100; H.Wreck = 17; H.bAhead = H.bWrongWay = H.bBeside = H.bBlock = H.bNudge = true; H.Ram = 4; H.Rest = 1.5; H.Hold = 2; H.Power = 1.3; H.Tires = 1.05; H.Lift = .8; H.Lag = 110;
			return std::vector<Skill>{E, M, H};
		}();
		return List;
	}
	const Skill& LevelOf(const std::string& Id) { for (const Skill& S : Levels()) if (Id == S.Id) return S; return Levels()[1]; }
}
