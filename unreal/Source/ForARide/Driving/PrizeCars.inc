// The two cars that can only be won on the casino's big wheel (Casino/Prize.h). Theirs are real figures where the maker gives them; the gear ratios, the Porsche's torque, and how both hold the road are estimates, because no maker prints them.
// Ferrari: 6,496 cc, 840 cv at 9,250 rpm, 697 Nm at 7,250, 9,500 at most, 1,485 kg dry, 265/30 ZR20 and 345/30 ZR21, over 340 km/h. Porsche: 4,194 cc, up to 416 kW, 9,250 rpm, six gears without a clutch in between, about 1,250 kg, 30.0/68-18 and 31/71-18.
{
	CarSpec C; C.Id = "sp3"; C.Name = "2022 Ferrari Daytona SP3"; C.Note = "V12, rear-wheel drive, right-hand drive"; C.bPrize = true;
	C.Mass = 1600; C.Wheelbase = 2.651; C.Track = 1.69; C.FrontWeight = 0.44; C.CgHeight = 0.42; C.Length = 4.69; C.Width = 2.05; C.Height = 1.14; C.WheelRadius = 0.362; C.Torque = 697; C.Idle = 1000; C.Redline = 9500; C.Reverse = 2.98; C.Final = 4.6; C.ShiftTime = 0.06; C.FrontDrive = 0; C.DiffLock = 540; C.DragArea = 0.98; C.Downforce = 2.1; C.Grip = 1.46; C.RearGrip = 1.14; C.Ride = 2.1; C.Brake = 1.48; C.SteerLock = 0.6; C.Nose = 0.06;
	C.Pull.Points = {{1000, 0.5}, {3000, 0.74}, {5000, 0.88}, {6500, 0.97}, {7250, 1}, {8500, 0.965}, {9250, 0.915}, {9700, 0.84}}; C.Gears = {3.08, 2.19, 1.63, 1.29, 1.03, 0.84, 0.69}; C.Tuning = {1, 1.25, 1.5, 1.85}; C.Paints = {0xc4171c, 0xf0c000, 0x15161a, 0xe3e3df, 0x1f3a6e, 0x8f9498}; C.Eye = {{0.327, 0.955, -0.13}}; C.Hood = {{0, 1.1, -1.45}};
	C.Usual.Engine = 0;
	C.SoundBright = 1.3; C.SoundWhistle = 0; C.SoundGain = 1.15; C.SoundPops = 0.4;
	C.HalfOutline = {{0, -2.47}, {0.631, -2.4}, {0.87, -2.267}, {0.976, -1.859}, {1.024, -0.43}, {1.006, 1.2}, {0.999, 1.808}, {0.905, 2.012}, {0.719, 2.215}, {0, 2.215}};
	L.push_back(C);
}
{
	CarSpec C; C.Id = "gt3r"; C.Name = "2023 Porsche 992 GT3 R Rexy"; C.Note = "Race car, flat six, rear-wheel drive, six-speed"; C.bPrize = true;
	C.Mass = 1330; C.Wheelbase = 2.519; C.Track = 1.68; C.FrontWeight = 0.42; C.CgHeight = 0.4; C.Length = 4.77; C.Width = 2.05; C.Height = 1.26; C.WheelRadius = 0.357; C.Torque = 500; C.Idle = 1500; C.Redline = 9250; C.Reverse = 2.9; C.Final = 4.2; C.ShiftTime = 0.05; C.FrontDrive = 0; C.DiffLock = 560; C.DragArea = 1.12; C.Downforce = 5; C.Grip = 1.62; C.RearGrip = 1.17; C.Ride = 2.6; C.Brake = 1.68; C.SteerLock = 0.58; C.Nose = 0.07;
	C.Pull.Points = {{1500, 0.52}, {4000, 0.8}, {6000, 0.97}, {7000, 1}, {8400, 0.946}, {9000, 0.88}, {9400, 0.8}}; C.Gears = {2.9, 2.13, 1.68, 1.37, 1.15, 0.98}; C.Tuning = {1, 1.2, 1.4, 1.65}; C.Paints = {0x3b3d40}; C.Eye = {{-0.3, 0.99, 0.23}}; C.Hood = {{0, 1.2, -1.2}};
	C.Usual.Engine = 0;
	C.SoundBright = 1.35; C.SoundWhistle = 0; C.SoundGain = 1.2; C.SoundPops = 0.7;
	C.HalfOutline = {{0, -2.34}, {0.568, -2.34}, {0.913, -2.139}, {1.016, -1.936}, {1.018, -1.124}, {0.93, -0.4}, {0.97, 0.5}, {1.024, 0.907}, {1.024, 1.719}, {0.934, 1.922}, {0.669, 2.328}, {0, 2.42}};
	L.push_back(C);
}
