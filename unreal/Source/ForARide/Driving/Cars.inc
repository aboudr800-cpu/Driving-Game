// Written by tools/unreal/export_cars.mjs from the browser game's cars.js. Do not edit by hand.
{
	CarSpec C; C.Id = "m4"; C.Name = "2026 BMW M4 Competition"; C.Note = "Twin-turbo six, rear-wheel drive";
	C.Mass = 1725; C.Wheelbase = 2.857; C.Track = 1.61; C.FrontWeight = 0.52; C.CgHeight = 0.5; C.Length = 4.8; C.Width = 1.89; C.Height = 1.39; C.WheelRadius = 0.345; C.Torque = 650; C.Idle = 905; C.Redline = 7200; C.Reverse = 3.5; C.Final = 3.154; C.ShiftTime = 0.11; C.FrontDrive = 0; C.DiffLock = 450; C.DragArea = 0.8; C.Downforce = 0.9; C.Grip = 1.28; C.RearGrip = 1.12; C.Ride = 1.6; C.Brake = 1.25; C.SteerLock = 0.62; C.Nose = 0.11; C.Swing = 1.05;
	C.Pull.Points = {{800, 0.45}, {2200, 0.88}, {2750, 1}, {5500, 1}, {6250, 0.882}, {7300, 0.7}}; C.Gears = {5, 3.2, 2.143, 1.72, 1.313, 1, 0.823, 0.64}; C.Tuning = {1, 1.35, 1.75, 2.25}; C.Paints = {0x1746a2, 0x0f5132, 0xd8d9d6, 0x15171a, 0xc8a21b, 0x8f1414}; C.Eye = {{-0.375, 1.12, 0.23}}; C.Hood = {{0, 1.27, -1}};
	C.Big = Swap{"2000+ HP", 2110, 7800, Curve{{{800, 0.2}, {2200, 0.27}, {3000, 0.45}, {3800, 0.74}, {4500, 0.95}, {5000, 1}, {6400, 1}, {7200, 0.95}, {7900, 0.84}}}, false};
	C.Usual.Engine = 2; C.Usual.bExhaust = true; C.Usual.bWing = true; C.Usual.bWide = true; C.Usual.bLowered = true; C.Usual.bWheels = true;
	C.SoundBright = 0.8; C.SoundWhistle = 0.5; C.SoundGain = 0.85; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.28}, {0.307, -2.275}, {0.827, -2.071}, {0.988, -1.752}, {0.99, 1.678}, {0.929, 2.127}, {0.577, 2.481}, {0.537, 2.487}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "svj"; C.Name = "2021 Lamborghini Aventador SVJ Roadster"; C.Note = "V12, all-wheel drive";
	C.Mass = 1690; C.Wheelbase = 2.7; C.Track = 1.7; C.FrontWeight = 0.43; C.CgHeight = 0.42; C.Length = 4.94; C.Width = 2.09; C.Height = 1.14; C.WheelRadius = 0.35; C.Torque = 720; C.Idle = 805; C.Redline = 8700; C.Reverse = 3; C.Final = 3.54; C.ShiftTime = 0.08; C.FrontDrive = 0.3; C.DiffLock = 550; C.DragArea = 0.861; C.Downforce = 2.4; C.Grip = 1.4; C.RearGrip = 1.05; C.Ride = 2; C.Brake = 1.4; C.SteerLock = 0.6; C.Nose = 0.05;
	C.Pull.Points = {{1000, 0.55}, {3000, 0.78}, {5000, 0.93}, {6750, 1}, {8500, 0.883}, {8800, 0.8}}; C.Gears = {3.909, 2.438, 1.81, 1.458, 1.185, 0.967, 0.844}; C.Tuning = {1, 1.25, 1.5, 1.85}; C.Paints = {0x5fae16, 0xe0580a, 0xe8b800, 0xe4e4e0, 0x17181b, 0x4a1a78}; C.Eye = {{-0.374, 0.93, -0.24}}; C.Hood = {{0, 1.1, -1.5}};
	C.Usual.Engine = 0; C.Usual.bExhaust = true;
	C.SoundBright = 1.25; C.SoundWhistle = 0; C.SoundGain = 1.15; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.506}, {0.693, -2.198}, {0.951, -1.732}, {1.01, 0.602}, {0.966, 1.608}, {0.818, 2.02}, {0.479, 2.238}, {0, 2.313}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "trackhawk"; C.Name = "2018 Jeep Trackhawk"; C.Note = "Supercharged V8, all-wheel drive";
	C.Mass = 2433; C.Wheelbase = 2.915; C.Track = 1.63; C.FrontWeight = 0.55; C.CgHeight = 0.66; C.Length = 4.81; C.Width = 1.95; C.Height = 1.73; C.WheelRadius = 0.385; C.Torque = 875; C.Idle = 700; C.Redline = 6200; C.Reverse = 3.3; C.Final = 3.7; C.ShiftTime = 0.16; C.FrontDrive = 0.4; C.DiffLock = 400; C.DragArea = 1.216; C.Downforce = 0.2; C.Grip = 1.14; C.RearGrip = 1.05; C.Ride = 1.35; C.Brake = 1.12; C.SteerLock = 0.6; C.Nose = 0.125; C.Swing = 1.05; C.LoadSense = 0.12;
	C.Pull.Points = {{700, 0.55}, {2000, 0.85}, {3500, 0.96}, {4800, 1}, {6000, 0.959}, {6300, 0.85}}; C.Gears = {4.71, 3.14, 2.1, 1.67, 1.29, 1, 0.84, 0.67}; C.Tuning = {1, 1.3, 1.65, 2.1}; C.Paints = {0x9c1518, 0x1a1b1d, 0xdcdcd8, 0x55595d, 0x1b3a63, 0x3e4a35}; C.Eye = {{-0.388, 1.39, 0.24}}; C.Hood = {{0, 1.5, -1.15}};
	C.Usual.Engine = 0;
	C.SoundBright = 1.1; C.SoundWhistle = 0; C.SoundGain = 1.05; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.328}, {0.772, -2.115}, {0.915, -1.814}, {0.942, -1.219}, {0.918, 1.751}, {0.81, 2.157}, {0.596, 2.37}, {0, 2.472}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "mclaren"; C.Name = "2021 McLaren 765LT"; C.Note = "Twin-turbo V8, rear-wheel drive";
	C.Mass = 1339; C.Wheelbase = 2.67; C.Track = 1.64; C.FrontWeight = 0.42; C.CgHeight = 0.42; C.Length = 4.6; C.Width = 1.93; C.Height = 1.19; C.WheelRadius = 0.348; C.Torque = 800; C.Idle = 950; C.Redline = 8250; C.Reverse = 3.2; C.Final = 3.9; C.ShiftTime = 0.07; C.FrontDrive = 0; C.DiffLock = 500; C.DragArea = 1.006; C.Downforce = 1.9; C.Grip = 1.42; C.RearGrip = 1.13; C.Ride = 2.05; C.Brake = 1.42; C.SteerLock = 0.6; C.Nose = 0.108; C.Column = 0.035;
	C.Pull.Points = {{1000, 0.4}, {2500, 0.72}, {4000, 0.93}, {5500, 1}, {6500, 0.97}, {7500, 0.896}, {8300, 0.78}}; C.Gears = {3.98, 2.61, 1.91, 1.48, 1.16, 0.91, 0.69}; C.Tuning = {1, 1.28, 1.6, 2}; C.Paints = {0xe04a06, 0x1f4fb8, 0xd9dad6, 0x141518, 0x2f6b3a, 0xf0b400}; C.Eye = {{-0.32, 0.95, -0.35}}; C.Hood = {{0, 1.18, -1.4}};
	C.Usual.Engine = 0;
	C.SoundBright = 1.05; C.SoundWhistle = 0.55; C.SoundGain = 1.55; C.SoundPops = 0.7;
	C.HalfOutline = {{0, -2.405}, {0.515, -2.288}, {0.903, -1.903}, {0.932, -0.956}, {0.926, 1.611}, {0.9, 1.809}, {0.469, 2.072}, {0, 2.116}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "gt2rs"; C.Name = "2018 Porsche 911 GT2 RS"; C.Note = "Twin-turbo flat six, rear-wheel drive";
	C.Mass = 1470; C.Wheelbase = 2.453; C.Track = 1.57; C.FrontWeight = 0.39; C.CgHeight = 0.44; C.Length = 4.55; C.Width = 1.88; C.Height = 1.3; C.WheelRadius = 0.363; C.Torque = 750; C.Idle = 855; C.Redline = 7200; C.Reverse = 3.55; C.Final = 3.96; C.ShiftTime = 0.07; C.FrontDrive = 0; C.DiffLock = 500; C.DragArea = 0.794; C.Downforce = 4.3; C.Grip = 1.52; C.RearGrip = 1.16; C.Ride = 2.35; C.Brake = 1.6; C.SteerLock = 0.62; C.Nose = 0.085; C.Column = 0.035;
	C.Pull.Points = {{850, 0.4}, {1800, 0.75}, {2500, 1}, {4500, 1}, {5500, 0.97}, {6500, 0.97}, {7000, 0.937}, {7300, 0.85}}; C.Gears = {3.91, 2.29, 1.58, 1.18, 0.94, 0.79, 0.62}; C.Tuning = {1, 1.3, 1.65, 2.1}; C.Paints = {0xb4b7ba, 0xb80f16, 0x0a9cba, 0xe3e3df, 0x15161a, 0xf0c000}; C.Eye = {{-0.336, 1.047, -0.087}}; C.Hood = {{0, 1.19, -1.3}};
	C.Usual.Engine = 0;
	C.SoundBright = 1.1; C.SoundWhistle = 0.55; C.SoundGain = 0.9; C.SoundPops = 0.4;
	C.HalfOutline = {{0.221, -2.235}, {0.481, -2.173}, {0.764, -1.967}, {0.877, -1.644}, {0.903, 1.545}, {0.84, 1.892}, {0.569, 2.154}, {0.047, 2.245}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "nismo"; C.Name = "1997 Nissan Nismo 400R"; C.Note = "Twin-turbo straight six, all-wheel drive, right-hand drive";
	C.Mass = 1550; C.Wheelbase = 2.72; C.Track = 1.5; C.FrontWeight = 0.55; C.CgHeight = 0.46; C.Length = 4.69; C.Width = 1.84; C.Height = 1.33; C.WheelRadius = 0.304; C.Torque = 469; C.Idle = 1500; C.Redline = 8200; C.Reverse = 3.369; C.Final = 4.111; C.ShiftTime = 0.2; C.FrontDrive = 0.3; C.DiffLock = 420; C.DragArea = 0.72; C.Downforce = 1; C.Grip = 1.22; C.RearGrip = 1.03; C.Ride = 1.85; C.Brake = 1.25; C.SteerLock = 0.62; C.Nose = 0.106; C.Swing = 1.05; C.Column = 0.01;
	C.Pull.Points = {{1000, 0.4}, {2000, 0.56}, {3000, 0.8}, {4000, 0.98}, {4400, 1}, {6000, 0.97}, {6800, 0.881}, {7600, 0.76}, {8300, 0.62}}; C.Gears = {3.214, 1.925, 1.302, 1, 0.752}; C.Tuning = {1, 1.4, 1.95, 2.6}; C.Paints = {0xf0c000, 0xe8e8e4, 0xa9adb3, 0x15161a, 0x9c1016, 0x24306e}; C.Eye = {{0.325, 1.05, 0.166}}; C.Hood = {{0, 1.21, -0.95}};
	C.Usual.Engine = 0;
	C.SoundBright = 1.05; C.SoundWhistle = 0.5; C.SoundGain = 0.88; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.299}, {0.34, -2.267}, {0.755, -2.073}, {0.852, -1.687}, {0.858, -1.018}, {0.852, 1.708}, {0.683, 2.227}, {0.164, 2.319}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "rx7"; C.Name = "1997 Mazda RX-7 VeilSide Fortune"; C.Note = "Turbo twin-rotor, rear-wheel drive, right-hand drive";
	C.Mass = 1290; C.Wheelbase = 2.425; C.Track = 1.6; C.FrontWeight = 0.5; C.CgHeight = 0.43; C.Length = 4.4; C.Width = 1.96; C.Height = 1.15; C.WheelRadius = 0.315; C.Torque = 400; C.Idle = 1700; C.Redline = 9000; C.Reverse = 3.288; C.Final = 4.1; C.ShiftTime = 0.2; C.FrontDrive = 0; C.DiffLock = 480; C.DragArea = 0.74; C.Downforce = 1.1; C.Grip = 1.22; C.RearGrip = 1.04; C.Ride = 1.95; C.Brake = 1.3; C.SteerLock = 0.64; C.Nose = 0.066; C.Column = 0.03;
	C.Pull.Points = {{1000, 0.34}, {2500, 0.5}, {3500, 0.72}, {4500, 0.9}, {5500, 1}, {6500, 1}, {7500, 0.96}, {8500, 0.87}, {9300, 0.75}}; C.Gears = {3.483, 2.015, 1.391, 1, 0.719}; C.Tuning = {1, 1.35, 1.85, 2.5}; C.Paints = {0xe75900, 0x15161a, 0xe8e8e4, 0xb80f16, 0x24306e, 0xf0c000}; C.Eye = {{0.362, 0.898, 0.352}}; C.Hood = {{0, 1.04, -0.95}};
	C.Big = Swap{"Drift tune, 1,850 hp", 1690, 9500, Curve{{{1000, 0.3}, {2500, 0.55}, {3500, 0.8}, {4500, 0.95}, {5500, 1}, {7000, 1}, {8000, 0.96}, {9000, 0.87}, {9800, 0.74}}}, true};
	C.Usual.Engine = 0;
	C.SoundBright = 1.1; C.SoundWhistle = 0.5; C.SoundGain = 0.9; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.112}, {0.689, -1.897}, {0.861, -1.573}, {0.964, 0.813}, {0.926, 1.614}, {0.828, 2.011}, {0.552, 2.182}, {0, 2.22}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "nascar"; C.Name = "2018 NASCAR Camaro ZL1"; C.Note = "900 hp pushrod V8, rear-wheel drive, six-speed";
	C.Mass = 1480; C.Wheelbase = 2.794; C.Track = 1.6; C.FrontWeight = 0.5; C.CgHeight = 0.42; C.Length = 5.01; C.Width = 1.95; C.Height = 1.39; C.WheelRadius = 0.352; C.Torque = 985; C.Idle = 900; C.Redline = 7000; C.Reverse = 2.9; C.Final = 3.3; C.ShiftTime = 0.08; C.FrontDrive = 0; C.DiffLock = 620; C.DragArea = 0.84; C.Downforce = 2.6; C.Grip = 1.46; C.RearGrip = 1.2; C.Ride = 2.05; C.Brake = 1.36; C.SteerLock = 0.6; C.Nose = 0.107;
	C.Pull.Points = {{900, 0.4}, {2000, 0.62}, {3500, 0.84}, {5000, 0.98}, {5800, 1}, {6600, 0.98}, {7000, 0.9295}, {7300, 0.82}}; C.Gears = {2.67, 2.05, 1.53, 1.195, 0.95, 0.75}; C.Tuning = {1, 1.3, 1.72, 2.25}; C.Paints = {0xf4f5f7, 0x15161a, 0xb80f16, 0x0b4fb3, 0xf0c000, 0xe75900}; C.Eye = {{-0.42, 1.035, 0.27}}; C.Hood = {{0, 1.22, -1.05}};
	C.Usual.Engine = 0;
	C.SoundBright = 1.1; C.SoundWhistle = 0; C.SoundGain = 0.95; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.324}, {0.424, -2.274}, {0.655, -2.17}, {0.934, -1.784}, {0.943, 1.104}, {0.866, 2.451}, {0.818, 2.541}, {0, 2.586}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "gtd"; C.Name = "2025 Ford Mustang GTD"; C.Note = "Supercharged V8, rear-wheel drive, eight-speed gearbox at the back";
	C.Mass = 1970; C.Wheelbase = 2.72; C.Track = 1.71; C.FrontWeight = 0.5; C.CgHeight = 0.44; C.Length = 4.91; C.Width = 2.04; C.Height = 1.38; C.WheelRadius = 0.358; C.Torque = 900; C.Idle = 694; C.Redline = 7650; C.Reverse = 3.2; C.Final = 3.73; C.ShiftTime = 0.07; C.FrontDrive = 0; C.DiffLock = 520; C.DragArea = 1.13; C.Downforce = 3; C.Grip = 1.46; C.RearGrip = 1.16; C.Ride = 2.15; C.Brake = 1.52; C.SteerLock = 0.6; C.Nose = 0.103; C.Column = 0.01;
	C.Pull.Points = {{700, 0.42}, {1500, 0.68}, {2500, 0.86}, {3500, 0.95}, {4800, 1}, {6000, 0.97}, {7000, 0.91}, {7400, 0.8715}, {7800, 0.78}}; C.Gears = {3.4, 2.3, 1.7, 1.33, 1.08, 0.89, 0.74, 0.6}; C.Tuning = {1, 1.28, 1.62, 2.1}; C.Paints = {0x0a4fc4, 0x15161a, 0xb7babd, 0x9c1518, 0xe8e8e4, 0x2f5d3a}; C.Eye = {{-0.37, 1.126, 0.278}}; C.Hood = {{0, 1.28, -1.05}};
	C.Usual.Engine = 0;
	C.SoundBright = 1.1; C.SoundWhistle = 0; C.SoundGain = 1.05; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.397}, {0.534, -2.325}, {0.974, -2.012}, {0.996, -1.809}, {1.003, 1.314}, {0.97, 1.763}, {0.748, 2.295}, {0, 2.457}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "huracan"; C.Name = "2019 Lamborghini Huracan EVO"; C.Note = "V10, all-wheel drive";
	C.Mass = 1580; C.Wheelbase = 2.62; C.Track = 1.64; C.FrontWeight = 0.43; C.CgHeight = 0.42; C.Length = 4.52; C.Width = 1.93; C.Height = 1.17; C.WheelRadius = 0.348; C.Torque = 600; C.Idle = 900; C.Redline = 8500; C.Reverse = 3.2; C.Final = 3.94; C.ShiftTime = 0.07; C.FrontDrive = 0.3; C.DiffLock = 500; C.DragArea = 0.93; C.Downforce = 1.9; C.Grip = 1.38; C.RearGrip = 1.08; C.Ride = 2; C.Brake = 1.4; C.SteerLock = 0.6; C.Nose = 0.126;
	C.Pull.Points = {{1000, 0.52}, {3000, 0.74}, {5000, 0.91}, {6500, 1}, {8000, 0.95}, {8600, 0.85}}; C.Gears = {3.89, 2.59, 1.96, 1.54, 1.22, 0.976, 0.841}; C.Tuning = {1, 1.25, 1.5, 1.85}; C.Paints = {0xe94603, 0x5fae16, 0xe8b800, 0xe4e4e0, 0x17181b, 0x1d4fa3}; C.Eye = {{-0.36, 0.98, -0.22}}; C.Hood = {{0, 1.12, -1.4}};
	C.Usual.Engine = 0; C.Usual.bExhaust = true;
	C.SoundBright = 1.2; C.SoundWhistle = 0; C.SoundGain = 1.05; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.361}, {0.434, -2.318}, {0.725, -2.144}, {0.915, -1.615}, {0.922, 1.59}, {0.799, 1.881}, {0.571, 2.031}, {0, 2.091}};
	L.push_back(C);
}
