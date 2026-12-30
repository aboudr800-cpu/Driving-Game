#include "Levels.h"

namespace Ride
{
	const std::vector<Skill>& Levels()
	{
		static const std::vector<Skill> List = []
		{
			Skill E; E.Id = "easy"; E.Name = "Easy"; E.Fleet = {PoliceKind::Explorer};
			E.Grip = .92; E.Line = .7; E.Think = .14; E.Look = 3.2; E.Gates = 5; E.Margin = .4; E.Push = 1; E.Dare = 1.9; E.Slip = .04; E.React = .28; E.Sight = 460; E.Side = 2; E.Guess = 2; E.GiveUp = 32;
			E.Cars = 3; E.Calls = 7; E.First = 7; E.Join = 11; E.Arrive = 95; E.Wreck = 14; E.bWrongWay = E.bBeside = E.bBlock = true; E.Slow = 4.5; E.Rest = 7; E.Hold = 3; E.Power = 1.12; E.Tires = 1.05; E.Top = 1.03; E.Lift = .7; E.Lag = 130;
			Skill M; M.Id = "medium"; M.Name = "Medium"; M.Fleet = {PoliceKind::Charger};
			M.Grip = .93; M.Line = .9; M.Think = .1; M.Look = 3.6; M.Gates = 6; M.Margin = .3; M.Push = 1; M.Dare = 2.1; M.Slip = .02; M.React = .16; M.Sight = 480; M.Side = 2.4; M.Guess = 2; M.GiveUp = 38;
			M.Cars = 4; M.Calls = 14; M.First = 4; M.Join = 7; M.Arrive = 105; M.Wreck = 16; M.bAhead = M.bWrongWay = M.bBeside = M.bBlock = M.bNudge = true; M.Slow = 6; M.Ram = 1; M.Rest = 4; M.Hold = 2.2; M.Power = 1.2; M.Tires = 1.07; M.Top = 1.07; M.Lift = .8; M.Lag = 110;
			Skill H; H.Id = "hard"; H.Name = "Hard"; H.Fleet = {PoliceKind::Viper, PoliceKind::Charger, PoliceKind::Viper};
			H.Grip = .97; H.Line = 1; H.Think = .08; H.Look = 4; H.Gates = 7; H.Margin = .2; H.Push = 1; H.Dare = 2.4; H.Slip = .01; H.React = .1; H.Sight = 520; H.Side = 3; H.Guess = 2; H.GiveUp = 45;
			H.Cars = 5; H.Calls = 30; H.First = 2; H.Join = 4; H.Arrive = 115; H.Wreck = 18; H.bAhead = H.bWrongWay = H.bBeside = H.bBlock = H.bNudge = true; H.Slow = 7.5; H.Ram = 4; H.Rest = 1.5; H.Hold = 1.8; H.Power = 1.35; H.Tires = 1.12; H.Top = 1.12; H.Lift = .9; H.Lag = 90;
			return std::vector<Skill>{E, M, H};
		}();
		return List;
	}
	const Skill& LevelOf(const std::string& Id) { for (const Skill& S : Levels()) if (Id == S.Id) return S; return Levels()[1]; }
}
