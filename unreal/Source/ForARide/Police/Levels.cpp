#include "Levels.h"

namespace Ride
{
	const std::vector<Skill>& Levels()
	{
		static const std::vector<Skill> List = []
		{
			Skill E; E.Id = "easy"; E.Name = "Easy"; E.Fleet = {PoliceKind::Explorer};
			E.Grip = .82; E.Line = .5; E.Think = .14; E.Look = 3.2; E.Gates = 5; E.Margin = .5; E.Push = 1; E.Dare = 1.6; E.Slip = .05; E.React = .35; E.Sight = 430; E.Side = 1.5; E.Guess = 1; E.GiveUp = 25;
			E.Cars = 2; E.Calls = 3; E.First = 10; E.Join = 16; E.Arrive = 85; E.Wreck = 12; E.Rest = 7; E.Hold = 3.5; E.Power = 1.05; E.Tires = 1; E.Lift = .6; E.Lag = 150;
			Skill M; M.Id = "medium"; M.Name = "Medium"; M.Fleet = {PoliceKind::Charger};
			M.Grip = .87; M.Line = .7; M.Think = .1; M.Look = 3.6; M.Gates = 6; M.Margin = .4; M.Push = 1; M.Dare = 1.8; M.Slip = .03; M.React = .2; M.Sight = 430; M.Side = 2; M.Guess = 2; M.GiveUp = 26;
			M.Cars = 3; M.Calls = 6; M.First = 8; M.Join = 12; M.Arrive = 85; M.Wreck = 14; M.bWrongWay = M.bBeside = M.bBlock = true; M.Rest = 5; M.Hold = 2.5; M.Power = 1.12; M.Tires = 1.03; M.Lift = .7; M.Lag = 130;
			Skill H; H.Id = "hard"; H.Name = "Hard"; H.Fleet = {PoliceKind::Viper, PoliceKind::Charger, PoliceKind::Viper};
			H.Grip = .95; H.Line = 1; H.Think = .08; H.Look = 4; H.Gates = 7; H.Margin = .2; H.Push = 1; H.Dare = 2.4; H.Slip = .01; H.React = .1; H.Sight = 470; H.Side = 2.4; H.Guess = 2; H.GiveUp = 28;
			H.Cars = 4; H.Calls = 12; H.First = 3; H.Join = 6; H.Arrive = 100; H.Wreck = 17; H.bAhead = H.bWrongWay = H.bBeside = H.bBlock = H.bNudge = true; H.Ram = 4; H.Rest = 1.5; H.Hold = 2; H.Power = 1.3; H.Tires = 1.05; H.Lift = .8; H.Lag = 110;
			return std::vector<Skill>{E, M, H};
		}();
		return List;
	}
	const Skill& LevelOf(const std::string& Id) { for (const Skill& S : Levels()) if (Id == S.Id) return S; return Levels()[1]; }
}
