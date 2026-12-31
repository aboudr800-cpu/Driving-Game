"""Builds a car's whole engine sound out of two recordings of one, driven hard and heard from outside.

    python -I tools/build_turns.py svj|m4|gt2rs|nismo|rx7|nascar|gtd|gtd1|trackhawk|viper|huracan|explorer <folder with run.wav and pull.wav, 44.1 kHz> src      (needs numpy, scipy, soundfile)

Nothing is synthesised. The engine's speed is followed through each stretch, every turn of the crank is found by locking on to the firing
tone, and the recording itself is laid out turn by turn at a steady speed: src/engines/<car>/<on|off>-<rpm>.wav, loops that all begin at the
same point of the crank, so any two blend without beating. The pops after lifting off go to src/pops/<car>-NN.wav, with the engine under them
taken away by subtracting the turns either side."""
import json, sys, wave
import numpy as np, soundfile as sf
from pathlib import Path
from scipy.signal import resample_poly, butter, sosfiltfilt, firwin2, fftconvolve
SR, HOP, RATE, UP = 44100, 441, 32000, 4; car, src, out = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3]); rng = np.random.default_rng(5)
# By car: how many times it fires in a turn, where it idles, and stretches of recording: which, from, to, and the engine speeds to look
# between, or a list of roughly how it goes. `on` is pulling, `off` off the gas, `still` idling. `refs` are the speeds the loops are made at;
# pulling as low as `low` is barely in the recordings, so those are the coasting turns with the pull's tone. `cracks`: when each pop goes off, and for how long.
CARS = {
    'svj': dict(fire=6, idle=803,
        on=[('pull', 23.35, 29.5, 6900, 9000), ('pull', 16.65, 22.8, 6900, 9000), ('pull', 13.35, 16.2, 6900, 9000), ('pull', 10.95, 12.95, 6400, 9000), ('pull', 9.25, 10.55, 5700, 9000), ('run', 7.95, 10.8, 6700, 9000), ('run', 5.5, 7.5, 6300, 9000), ('run', 3.7, 5.15, 5700, 9000), ('run', 2.62, 3.36, 5000, 9000), ('run', 39.45, 40.5, 4000, 9300)],
        off=[('run', 13.0, 15.2, [6930, 6240]), ('run', 16.5, 17.42, 5900, 7000), ('run', 18.7, 19.8, 5500, 7000), ('run', 21.05, 22.3, 4900, 6700), ('run', 23.2, 27.3, [6540, 5450, 4600, 3900, 3300, 2800, 2420]), ('run', 27.95, 32.6, [2020, 1640, 1360, 1180, 1060, 970, 900, 840])],
        still=[('pull', .3, 6.3, 780, 830), ('run', 33.2, 38.2, 780, 830)],
        refs=dict(on=[4500, 5100, 5700, 6300, 6900, 7500, 8100, 8650], off=[1050, 1450, 2000, 2700, 3400, 4100, 4800, 5500, 6200, 6900]),
        low=[1050, 1450, 2000, 2700, 3400], blips=[(38.5, 38.68), (39.08, 39.24), (1.2, 1.34)],
        pops=[(12.03, 13.2, [7290, 6870]), (15.44, 16.6, [6780, 6480]), (17.64, 18.8, [6650, 6190]), (20.03, 21.1, [6760, 6060]), (22.6, 23.3, [7050, 6500])],
        cracks=[(12.100, .09), (12.405, .05), (12.455, .07), (12.535, .08), (12.622, .06), (12.725, .09), (12.905, .09), (15.500, .10), (15.728, .09), (15.940, .055), (15.998, .06), (16.080, .07), (16.155, .10), (16.328, .09), (17.683, .09), (17.955, .06), (18.087, .10), (18.250, .10), (18.542, .055), (18.598, .08), (20.082, .06), (20.232, .07), (20.400, .13), (20.563, .13), (20.718, .12), (20.935, .08), (22.632, .09), (22.795, .06), (22.878, .11), (23.132, .09)]),
    'm4': dict(fire=3, idle=905, whistle=(3300, 9000),
        on=[('pull', 13.95, 19.6, [4850, 5700, 6250, 6350]), ('pull', 20.0, 27.85, 4700, 7000), ('pull', 11.1, 13.6, 4600, 6900), ('pull', 9.62, 10.85, 4700, 7000), ('pull', 8.05, 9.45, 4300, 7000), ('pull', 7.05, 7.85, 4200, 6900), ('run', 12.68, 16.8, 4700, 7000), ('run', 9.8, 12.45, 4700, 7000), ('run', 8.2, 9.6, 4900, 7000), ('run', 5.55, 8.0, 4100, 7000), ('run', 4.35, 5.36, 3900, 7000), ('run', 1.6, 2.7, [1950, 2050, 2000, 1850, 1850])],
        off=[('run', 17.86, 18.45, [5700, 5430]), ('run', 22.55, 24.65, [5010, 4500]), ('run', 27.65, 29.75, [5130, 4150]), ('run', 20.8, 22.05, [4680, 4330]), ('run', 25.05, 27.15, [4690, 4220]), ('run', 30.25, 37.3, [4800, 3780, 3120, 2600, 2130, 1800, 1400]), ('run', 38.05, 39.9, [1370, 1200, 1040, 940, 912], 18)],
        still=[('pull', .2, 3.75, [905, 905], 18), ('run', 40.0, 41.8, [905, 905], 18)],
        refs=dict(on=[1920, 4400, 4900, 5400, 5900, 6400], off=[1150, 1500, 1950, 2500, 3100, 3700, 4300, 4800, 5300, 5900]),
        low=[1150, 1500, 2500, 3100, 3700], blips=[(1.28, 1.5)],
        pops=[(16.98, 18.4, [6060, 5440]), (20.62, 22.1, [4720, 4310]), (22.5, 24.6, [5020, 4510]), (24.98, 27.1, [4700, 4230]), (27.62, 29.7, [5140, 4170]), (30.25, 34, [4800, 4080, 3500, 3080, 2720, 2350])], cracks=None),
    # A flat six. Its gears whine along with the road speed, so those lines are taken out one by one.
    'gt2rs': dict(even=1.12, fire=3, idle=855, whistle=[(1700, 4300), (4200, 11000), (1700, 4300), (4200, 11000), (1700, 4300)],
        on=[('run', 4.4, 9.02, [1320, 1900, 2480, 3060, 3560, 4060, 4620, 5240, 6220, 7360]), ('run', 9.35, 11.65, [4900, 6300, 7350]), ('run', 11.95, 16.65, 4900, 7700), ('run', 16.95, 20.7, 5200, 7700), ('run', 21.0, 22.25, [5550, 5900]), ('pull', 11.95, 13.3, [4980, 6300, 7350], 9), ('pull', 13.6, 16.05, [5480, 6500, 7400], 9), ('pull', 16.4, 22.15, [5560, 6250, 6850, 7380], 9), ('pull', 22.6, 31.9, [5900, 6250, 6530, 6720], 9)],
        off=[('run', 23.65, 24.9, [5340, 5080]), ('run', 26.95, 28.6, [5420, 4960]), ('run', 29.85, 31.7, [5540, 4920]), ('run', 33.1, 34.2, [5300, 4720]), ('run', 35.15, 39.1, [4400, 3790, 3270, 2840, 2470, 2230, 2010]), ('run', 39.9, 42.9, [1430, 1130, 980, 910, 860], 18)],
        still=[('pull', 1.2, 7.9, [855, 855], 18), ('run', .1, 2.2, [855, 855], 18)],
        refs=dict(on=[1500, 1900, 2400, 3000, 3600, 4200, 4800, 5400, 6000, 6600, 7200], off=[1050, 1400, 2050, 2500, 3000, 3600, 4200, 4800, 5400]),
        low=[], blips=[(2.5, 2.9)],
        pops=[(22.45, 23.35, [5820, 5640]), (26.08, 28.6, [5700, 4960]), (29.27, 31.7, [5680, 4920]), (32.35, 34.2, [5600, 4720]), (34.8, 36.8, [4560, 3180])],
        cracks=[(22.575, .06), (23.030, .05), (23.090, .05), (26.133, .05), (26.390, .06), (26.768, .06), (29.330, .07), (29.550, .06), (29.655, .06), (32.542, .06), (32.968, .06), (34.943, .09)]),
    # A straight six with a fast idle. It hardly pulls below 5000 in the recordings.
    'nismo': dict(even=1.1, fire=3, idle=1560, whistle=[(1700, 4300), (4200, 11000)],
        on=[('run', 5.1, 6.55, [5100, 6100, 7100, 8250]), ('run', 7.15, 10.0, [5550, 6700, 7600, 8250]), ('run', 10.6, 15.2, [6300, 7150, 7800, 8250]), ('pull', 5.4, 6.9, [5100, 6100, 7200, 8250]), ('pull', 7.6, 10.3, [5700, 6800, 7650, 8250]), ('pull', 11.15, 15.7, [6300, 7150, 7800, 8250]), ('pull', 16.65, 27.4, [6150, 6650, 7050, 7350, 7550, 7680])],
        off=[('run', 16.2, 17.75, [5880, 5560]), ('run', 19.2, 20.5, [6400, 6000]), ('run', 21.8, 24.0, [6560, 5820]), ('run', 25.2, 27.2, [7200, 6060]), ('run', 28.7, 30.4, [7450, 5600]), ('run', 30.7, 34.0, [5300, 3950, 2750, 2150, 1880, 1750]), ('run', 34.3, 37.2, [1660, 1580, 1530, 1510])],
        still=[('pull', .1, 2.55, 1500, 1680), ('run', .1, 2.2, 1480, 1660)],
        refs=dict(on=[5300, 5800, 6300, 6800, 7300, 7800, 8200], off=[1750, 2100, 2600, 3200, 3900, 4600, 5200, 5700, 6200, 6800]),
        low=[1750, 2100, 2600, 3200, 3900, 4600], blips=[(2.4, 2.7)],
        pops=[(15.9, 17.75, [5920, 5560]), (19.0, 20.5, [6460, 6000]), (21.5, 24.0, [6640, 5820]), (24.9, 27.2, [7300, 6060]), (28.3, 30.4, [7600, 5600])], cracks=None),
    # Two rotors, each firing once a turn, so two bangs a turn; the loudest line is at twice that. It never pulls below 5000 in the recordings.
    'rx7': dict(even=1.1, fire=2, idle=1760,
        on=[('pull', 5.65, 6.5, [6310, 9100], 8), ('pull', 7.0, 9.42, [5080, 7300, 9050], 8), ('pull', 9.95, 12.3, [6100, 7750, 9020], 8), ('pull', 12.85, 17.1, [6400, 7500, 8400, 8980], 8), ('pull', 17.75, 29.2, [7180, 7900, 8480, 8950, 9350, 9690], 8),
            ('run', 8.55, 9.18, [6350, 9150], 8), ('run', 9.72, 11.4, [5480, 7300, 8950], 8), ('run', 11.98, 14.18, [6200, 7750, 9000], 8), ('run', 15.1, 19.0, [6680, 7550, 8350, 9010], 8)],
        off=[('run', 20.25, 21.95, [7090, 6580], 8), ('run', 22.7, 24.85, [7600, 6800], 8), ('run', 26.65, 29.3, [7220, 6700, 6150], 8), ('run', 30.75, 33.5, [7270, 6300, 5300], 8), ('run', 34.5, 36.7, [7000, 5600, 4080], 8), ('run', 36.85, 39.3, [3930, 3050, 2650, 2150, 1850], 8)],
        still=[('pull', .2, 2.8, [1760, 1760], 8), ('run', .2, 4.4, [1760, 1760], 8)],
        refs=dict(on=[5400, 5900, 6500, 7100, 7700, 8300, 8800, 9300], off=[2000, 2400, 2900, 3500, 4200, 4900, 5500, 6100, 6700, 7300]),
        low=[2000, 2400, 2900, 3500, 4200, 4900], blips=[(5.05, 5.45)],
        pops=[(20.1, 21.95, [7110, 6580]), (22.65, 24.85, [7620, 6800]), (26.62, 29.3, [7230, 6700, 6150]), (30.7, 33.5, [7300, 6300, 5300]), (34.5, 36.7, [7000, 5600, 4080])], cracks=None),
    # A V8 with a crossed crank, so its lines are half a turn's tone apart. First gear runs through 1500 to 5000 in a second and a half: too quick to make loops of.
    'nascar': dict(even=1.1, fire=4, idle=899,
        on=[('run', 5.0, 7.85, [1700, 2650, 3700, 4750, 5850, 6850]), ('run', 8.45, 9.6, [5520, 5930, 6480, 6930]), ('run', 10.1, 12.6, [5170, 5630, 6060, 6520, 6920]), ('run', 13.3, 17.3, [5450, 5850, 6265, 6600, 6935]), ('run', 18.3, 28.7, [5520, 6070, 6430, 6720, 6920]),
            ('pull', 5.15, 6.0, [5130, 5750, 6300, 6850]), ('pull', 6.6, 7.8, [5500, 5990, 6540, 6900]), ('pull', 8.6, 10.6, [5370, 5797, 6200, 6580, 6900]), ('pull', 11.5, 15.35, [5450, 5900, 6250, 6610, 6910]), ('pull', 16.4, 22.4, [5500, 5860, 6150, 6375, 6550]), ('pull', 22.9, 26.6, [6615, 6740, 6840, 6920]), ('pull', 27.6, 37.4, [5810, 5950, 6060, 6150, 6220])],
        off=[('run', 29.0, 29.45, [5825, 5835]), ('run', 30.7, 31.5, [4920, 4720]), ('run', 32.25, 33.85, [5040, 4615]), ('run', 34.5, 36.25, [4870, 4329]), ('run', 37.05, 38.65, [4920, 4210]), ('run', 39.6, 40.75, [4370, 3748]), ('run', 41.1, 41.95, [3240, 2925]), ('run', 42.35, 45.2, [2100, 1760, 1300, 1070, 955, 905])],
        still=[('pull', .2, 2.0, [899, 899]), ('run', .1, 2.1, [899, 899])],
        refs=dict(on=[5300, 5700, 6100, 6500, 6880], off=[1100, 1500, 2050, 3050, 3800, 4250, 4650, 4950, 5800]),
        low=[1100, 1500, 2050, 3050, 3800, 4250, 4650], launch=True, blips=[(5.0, 5.3)],
        pops=[(29.0, 29.5, [5825, 5800]), (30.6, 31.6, [5000, 4690]), (32.2, 33.9, [5070, 4600]), (34.4, 36.3, [4880, 4320]), (36.95, 38.7, [4950, 4200]), (39.45, 40.8, [4480, 3730])], cracks=None),
    # The supercharged V8, crossed crank as well, from the first pair of clips: kept as the Mustang's other sound: the lines at two and a half and three times the crank's speed are clearer than its firing tone. It pulls from 1700 only in first gear, over in under a second.
    'gtd1': dict(even=1.1, hold=.14, fire=4, idle=694,
        on=[('run', 5.95, 6.85, [2000, 2391, 2803, 3300, 3850, 4600, 5597, 6700, 7200], 6), ('run', 7.45, 8.45, [4950, 5490, 6068, 6600, 7061, 7450], 7), ('run', 8.8, 10.3, [5190, 5500, 5801, 6110, 6390, 6677, 6930, 7193], 5), ('run', 10.55, 13.1, [5300, 5534, 5840, 6077, 6392, 6672, 7000, 7313], 5), ('run', 13.4, 19.0, [5650, 5874, 6220, 6501, 6811, 7031, 7291, 7464], 5),
            ('pull', 7.8, 8.75, [4800, 5480, 6100, 6700, 7200, 7450], 7), ('pull', 9.0, 10.2, [5450, 5800, 6150, 6500, 6850, 7180, 7380], 5), ('pull', 10.5, 12.75, [5450, 5700, 5938, 6271, 6530, 6836, 7084, 7330], 5), ('pull', 13.1, 18.5, [5600, 5904, 6239, 6507, 6789, 7019, 7257, 7456], 5), ('pull', 18.9, 27.0, [5780, 5964, 6085, 6201, 6296, 6370, 6453, 6522], 5), ('pull', 27.0, 35.7, [6522, 6605, 6647, 6709, 6759, 6801], 6)],
        off=[('run', 19.6, 21.7, [5888, 5704, 5581, 5455, 5318, 5209, 5002], 6), ('run', 22.2, 23.85, [5700, 5531, 5404, 5270, 5161, 5030], 6), ('run', 24.3, 27.05, [5940, 5759, 5575, 5385, 5165, 4992, 4860], 6), ('run', 27.45, 30.55, [5730, 5498, 5228, 5021, 4833, 4649, 4461, 4300], 5), ('run', 31.1, 32.15, [4450, 4288, 4111, 3940, 3870], 5), ('run', 32.9, 35.6, [5600, 5330, 5022, 4700, 4364, 3990, 3647, 3337, 3070, 2820], 5), ('run', 35.5, 38.4, [2882, 2324, 1667, 1267, 1035, 876, 790])],
        still=[('pull', .2, 4.6, [694, 694]), ('run', .2, 4.3, [694, 694])],
        refs=dict(on=[5300, 5700, 6100, 6500, 6900, 7300], off=[900, 1250, 1800, 2700, 3400, 4200, 4650, 5000, 5400, 5750]),
        low=[900, 1250, 1800, 2700, 3400, 4200, 4650], launch=True, blips=[(5.95, 6.2)],
        pops=[(19.5, 21.7, [5900, 5704, 5581, 5455, 5318, 5209, 5002]), (22.15, 23.85, [5720, 5531, 5404, 5270, 5161, 5030]), (24.25, 27.05, [5970, 5759, 5575, 5385, 5165, 4992, 4860]), (27.4, 30.55, [5750, 5498, 5228, 5021, 4833, 4649, 4461, 4300]), (31.0, 32.15, [4480, 4288, 4111, 3940, 3870]), (32.85, 34.8, [5650, 5330, 5022, 4700, 4364, 3990, 3647])], cracks=None),
    # The same car, from the second pair of clips. Its firing tone leads when pulling, and first gear is slow enough to give the tone all the way up from idle.
    'gtd': dict(even=1.1, hold=.14, fire=4, idle=855,
        on=[('run', 1.12, 3.45, [900, 1500, 2150, 2800, 2620, 2230, 2090, 2150, 2750, 3280, 3020, 2850, 3060, 3380, 3760, 4180, 4600, 4960, 5290, 5640]), ('run', 3.95, 4.38, [5380, 6200, 6950]), ('run', 4.95, 6.0, [5120, 5400, 5800, 6220, 6560, 6960]), ('run', 6.75, 8.3, [5270, 5600, 5860, 6110, 6340, 6560, 6740, 6910]), ('run', 9.4, 11.8, [5600, 5880, 6130, 6300, 6470, 6620, 6790, 6950]), ('run', 13.0, 16.7, [5850, 6050, 6220, 6350, 6530, 6680, 6830, 6920]),
            ('pull', 13.55, 14.02, [5150, 5950, 6800]), ('pull', 14.75, 15.65, [5250, 5600, 5950, 6380, 6650, 6950]), ('pull', 16.5, 18.0, [5340, 5650, 5900, 6120, 6380, 6570, 6760, 6900]), ('pull', 19.1, 21.4, [5660, 5930, 6150, 6280, 6490, 6660, 6780, 6950]), ('pull', 22.7, 26.4, [5900, 6030, 6190, 6370, 6510, 6650, 6760, 6910]), ('pull', 27.6, 37.1, [4420, 4625, 4795, 4995, 5130]), ('pull', 37.1, 46.6, [5130, 5245, 5345, 5458, 5550])],
        off=[('run', 18.35, 19.65, [4352, 4310, 4238, 4150], 5), ('run', 20.6, 23.25, [5830, 5710, 5620, 5520, 5430, 5345, 5270, 5195], 5), ('run', 24.3, 27.1, [5200, 5050, 4960, 4850, 4740, 4660, 4580, 4500], 5), ('run', 27.7, 30.0, [4740, 4590, 4440, 4330, 4255, 4165, 4080], 5), ('run', 30.6, 33.6, [5540, 5250, 5010, 4770, 4580, 4400, 4160, 3900], 5), ('run', 34.35, 38.2, [3960, 3700, 3440, 3210, 2980, 2745, 2550, 2330, 2130, 1900, 1430]), ('run', 39.5, 42.4, [1050, 900, 860, 855], 16)],
        still=[('pull', .3, 5.2, [855, 855], 16), ('pull', 5.2, 10.2, [855, 855], 16)],
        refs=dict(on=[4500, 4850, 5250, 5650, 6050, 6450, 6850], off=[900, 1250, 1800, 2400, 3000, 3600, 4200, 4650, 5100, 5600]),
        low=[900, 1250, 1800, 2400, 3000, 3700], launch=True, blips=[(1.1, 1.45)],
        pops=[(18.25, 19.65, [4360, 4310, 4238, 4150]), (20.55, 23.25, [5850, 5710, 5620, 5520, 5430, 5345, 5270, 5195]), (24.25, 27.1, [5220, 5050, 4960, 4850, 4740, 4660, 4580, 4500]), (27.65, 30.0, [4760, 4590, 4440, 4330, 4255, 4165, 4080]), (30.55, 33.6, [5580, 5250, 5010, 4770, 4580, 4400, 4160, 3900]), (34.3, 36.9, [3990, 3700, 3440, 3210, 2980, 2745, 2550, 2400])], cracks=None),
    # The Trackhawk's supercharged V8, crossed crank too. It coasts down to 2300 and is then let out to its idle at once, so there is nothing in between.
    'trackhawk': dict(even=1.1, hold=.14, fire=4, idle=799,
        on=[('run', 4.45, 7.5, [1150, 1500, 1800, 1980, 2040, 1900, 2199, 3162, 4300, 4885, 5525], 5), ('run', 7.8, 9.2, [4380, 4750, 5130, 5520, 5850, 6100], 5), ('run', 9.45, 12.05, [4230, 4505, 4741, 4974, 5234, 5508, 5850, 6020], 5), ('run', 12.35, 14.15, [4900, 5230, 5508, 5744, 6060], 5), ('run', 14.4, 18.45, [4690, 5004, 5203, 5442, 5693, 5920], 5), ('run', 18.9, 20.5, [4628, 4741, 4827, 4880], 5),
            ('pull', 8.5, 10.1, [4280, 4827, 5266, 5659, 5930], 5), ('pull', 10.5, 12.2, [4960, 5345, 5608, 5991], 5), ('pull', 12.55, 16.75, [4700, 5019, 5282, 5492, 5866, 6020], 5), ('pull', 17.1, 28.2, [4680, 5019, 5250, 5525, 5659, 5890], 5), ('pull', 28.6, 38.4, [5000, 5110, 5172, 5234, 5240], 5)],
        off=[('run', 20.8, 22.35, [4742, 4644, 4520], 5), ('run', 22.8, 24.95, [4400, 4244, 4106, 3850], 5), ('run', 25.6, 27.7, [4490, 4270, 4143, 3910], 5), ('run', 28.2, 30.85, [4460, 4244, 4069, 3800], 5), ('run', 31.9, 34.2, [4370, 3997, 3719, 3430], 5), ('run', 34.8, 36.75, [3420, 3201, 2970, 2739, 2500, 2274]), ('run', 37.6, 39.4, [850, 810, 799, 799], 16)],
        still=[('pull', 2.5, 4.2, [799, 799], 16), ('run', .2, 4.1, [799, 799], 16)],
        refs=dict(on=[4600, 4950, 5300, 5650, 5950], off=[900, 1600, 2300, 2950, 3450, 3850, 4200, 4600]),
        low=[950, 1300, 1800, 2400, 3000, 3700], launch=True, blips=[(4.5, 4.8)],
        pops=[(20.5, 22.4, [4860, 4742, 4644, 4520]), (22.7, 25.0, [4410, 4244, 4106, 3840]), (25.4, 27.75, [4530, 4270, 4143, 3900]), (28.1, 30.9, [4480, 4244, 4069, 3790]), (31.8, 34.25, [4390, 3997, 3719, 3420]), (34.7, 36.75, [3440, 3201, 2970, 2739, 2500, 2274])], cracks=None),
    # The Viper's V10, for the police. Its bangs come in uneven pairs, so the line at two and a half times the crank's speed, one for each pair, stands far above the firing tone.
    'viper': dict(even=1.1, hold=.14, fire=5, idle=697,
        on=[('run', 4.05, 5.35, [3171, 3637, 4425, 5073, 5751, 6380], 5), ('run', 6.15, 7.6, [4812, 5046, 5416, 5799, 6099, 6457], 5), ('run', 8.55, 11.65, [4797, 5162, 5416, 5678, 5908, 6146, 6399, 6117], 5), ('run', 12.5, 18.4, [5033, 5347, 5615, 5840, 6044, 6260, 6418, 6574], 5), ('run', 19.2, 23.05, [4914, 4914, 4988, 5033, 5079, 5125, 5187, 5125], 5), ('pull', 12.95, 15.2, [1668, 2175, 2736, 3398, 4280, 5191, 5970, 6457], 5), ('pull', 15.75, 17.35, [4754, 4841, 5197, 5557, 5883, 6235, 6515], 5), ('pull', 18.2, 21.15, [4826, 5114, 5356, 5617, 5873, 6083, 6290, 6515], 5), ('pull', 22.1, 28.15, [5094, 5331, 5610, 5813, 6029, 6220, 6412, 6574], 5), ('pull', 29.2, 44.1, [4870, 5103, 5281, 5442, 5540, 5658, 5751, 5813], 5)],
        off=[('run', 23.95, 24.7, [4332, 4191, 4166, 4129], 5), ('run', 25.55, 27.25, [4545, 4500, 4442, 4398, 4328, 4289, 4242], 5), ('run', 27.95, 30.05, [4559, 4491, 4451, 4358, 4306, 4255, 4191, 4117], 5), ('run', 31.0, 33.85, [4712, 4573, 4411, 4268, 4129, 4031, 3912, 3808], 5), ('run', 34.7, 37.1, [4332, 4120, 3949, 3795, 3626, 3482, 3336, 3209], 5)],
        still=[('pull', .3, 5.2, [697, 697], 10), ('pull', 5.2, 10.6, [697, 697], 10)],
        refs=dict(on=[4900, 5250, 5600, 5950, 6300], off=[850, 1300, 2000, 2700, 3300, 3700, 4050, 4350, 4600]),
        low=[850, 1200, 1700, 2300, 3000, 3700, 4300], launch=True, blips=[(4.1, 4.4)],
        pops=[(23.1, 24.75, [5125, 4921, 4518, 4339, 4191, 4166, 4043]), (25.4, 27.3, [4614, 4534, 4458, 4411, 4368, 4319, 4266, 4179]), (27.8, 30.1, [4628, 4543, 4439, 4375, 4315, 4255, 4186, 4104]), (30.8, 33.9, [4783, 4602, 4537, 4299, 4143, 4031, 3912, 3762]), (34.55, 37.1, [4371, 4184, 3981, 3821, 3650, 3490, 3341, 3209])], cracks=None),
    # The Huracan's V10, from outside: the first clip pulls through seven gears, the second lets go of the gas in the last of them and rolls down to its idle. Only first gear passes below 5900 when pulling, over in a second.
    'huracan': dict(even=1.1, hold=.14, fire=5, idle=900,
        on=[('run', 2.95, 5.36, [1200, 1500, 1660, 2050, 2570, 2810, 3030, 3310, 3420, 3380, 3280, 3230, 3450, 3740, 4150, 4550, 5030, 5600, 5990, 6390, 6800, 7290, 7770, 8200, 8180]), ('run', 5.62, 6.55, [5920, 6380, 6760, 7130, 7480, 7840, 7860]), ('run', 6.8, 8.12, [6320, 6590, 6840, 7130, 7410, 7660, 7910, 8010]), ('run', 8.42, 10.1, [6560, 6850, 7070, 7250, 7440, 7640, 7850, 7890]), ('run', 10.4, 13.15, [6640, 6920, 7110, 7320, 7530, 7660, 7860, 8040]), ('run', 13.45, 19.05, [6660, 6910, 7130, 7290, 7510, 7660, 7860, 7990, 8130]), ('run', 19.38, 23.7, [6790, 6900, 6990, 7110, 7190, 7260, 7320]), ('pull', 4.75, 6.1, [3090, 3280, 3460, 3980, 4520, 4930, 5380, 5910, 6320, 6830, 7240, 7810, 8180, 8670]), ('pull', 6.4, 7.27, [6200, 6520, 6900, 7290, 7740, 8060, 8390]), ('pull', 7.52, 9.06, [6630, 6820, 7070, 7320, 7660, 7900, 8180, 8370, 8610]), ('pull', 9.35, 11.52, [6830, 7240, 7510, 7720, 7990, 8230, 8400, 8610]), ('pull', 11.8, 14.88, [7110, 7380, 7550, 7750, 7950, 8090, 8230, 8390, 8560]), ('pull', 15.18, 21.75, [7150, 7360, 7570, 7750, 7950, 8110, 8270, 8390, 8560]), ('pull', 22.05, 33.3, [7240, 7320, 7420, 7550, 7640, 7720, 7830, 7900, 7970, 8020])],
        off=[('run', 24.0, 25.0, [7210, 7170, 7110, 6950, 6770, 6640]), ('run', 25.4, 28.0, [7720, 7640, 7530, 7440, 7360, 7310, 7190, 7110, 6870, 6570]), ('run', 28.38, 31.15, [7770, 7610, 7500, 7380, 7290, 7210, 6910, 7030, 6930, 6830]), ('run', 31.5, 34.1, [8300, 8110, 7950, 7680, 7380, 7130, 6820, 6540, 6270, 5970]), ('run', 34.45, 37.05, [7240, 7090, 6940, 6800, 6670, 6390, 6090, 5810, 5510, 5250]), ('run', 37.38, 39.08, [6580, 6460, 6140, 5800, 5440, 5180, 4860, 4550, 4260]), ('run', 39.38, 43.0, [6010, 5990, 5680, 5290, 4980, 4550, 4140, 3780, 3370, 2990, 2730, 2310, 2250, 2050, 1820]), ('run', 42.6, 46.4, [2170, 1850, 1680, 1470, 1310, 1210, 1110, 1040, 1000, 960, 930, 930, 910, 900])],
        still=[('pull', .1, 3.3, [900, 900], 15), ('run', .1, 2.8, [900, 900], 15)],
        refs=dict(on=[6100, 6500, 6900, 7300, 7700, 8100, 8450], off=[1100, 1500, 2050, 2700, 3400, 4100, 4800, 5500, 6100, 6700, 7200, 7700]),
        low=[950, 1400, 2000, 2700, 3400, 4100, 4800, 5500], launch=True, blips=[(3.0, 3.3)],
        pops=[(24.0, 25.0, [7210, 7170, 7110, 6950, 6770, 6640]), (25.4, 28.0, [7720, 7640, 7530, 7440, 7360, 7310, 7190, 7110, 6870, 6570]), (28.38, 31.15, [7770, 7610, 7500, 7380, 7290, 7210, 6910, 7030, 6930, 6830]), (31.5, 34.1, [8300, 8110, 7950, 7680, 7380, 7130, 6820, 6540, 6270, 5970]), (34.45, 37.05, [7240, 7090, 6940, 6800, 6670, 6390, 6090, 5810, 5510, 5250]), (37.38, 39.08, [6580, 6460, 6140, 5800, 5440, 5180, 4860, 4550, 4260]), (39.38, 43.0, [6010, 5990, 5680, 5290, 4980, 4550, 4140, 3780, 3370, 2990, 2730, 2310, 2250, 2050, 1820])], cracks=None),
    # The Ford Explorer's V6, for the police. First gear, in the second clip, runs all the way up from 2400.
    'explorer': dict(even=1.1, hold=.14, fire=3, idle=900,
        on=[('pull', 9.75, 12.4, [2380, 2650, 3190, 3820, 4380, 5040, 5610, 6180, 6450]), ('pull', 13.0, 16.65, [4300, 4600, 4860, 5130, 5400, 5660, 5900, 6180, 6420, 6700]), ('pull', 17.2, 26.0, [4470, 4800, 5100, 5390, 5640, 5850, 6050, 6240, 6430, 6590]), ('pull', 26.7, 40.0, [4880, 5010, 5130, 5250, 5390, 5490, 5600, 5710, 5800, 5880, 5970]), ('pull', 40.0, 54.4, [5980, 6080, 6160, 6250, 6300, 6360, 6420, 6470, 6520, 6560]),
            ('run', .1, 3.5, [4350, 4720, 5070, 5400, 5700, 6000, 6300, 6450]), ('run', 4.2, 12.95, [4500, 4830, 5130, 5400, 5660, 5870, 6090, 6280, 6450, 6580]), ('run', 13.6, 33.6, [4800, 5010, 5200, 5400, 5550, 5700, 5850, 5960, 6060, 6160, 6250, 6330])],
        off=[('run', 34.5, 35.4, [6300, 6210, 6130]), ('run', 36.1, 36.85, [5510, 5460, 5400]), ('run', 38.6, 40.3, [5640, 5570, 5490, 5430, 5360]), ('run', 42.3, 44.55, [4920, 4830, 4730, 4640, 4560, 4470]), ('run', 45.7, 48.1, [4780, 4600, 4440, 4250, 4070, 3850]), ('run', 49.65, 53.0, [3180, 2740, 2350, 2050, 1800, 1610, 1470, 1350, 1260]), ('run', 53.0, 55.7, [1270, 1170, 1090, 1030, 1000, 980])],
        still=[('pull', 3.7, 6.7, [900, 900]), ('pull', 4.2, 6.8, [900, 900])],
        refs=dict(on=[4500, 4850, 5200, 5600, 6000, 6400], off=[1050, 1500, 2100, 2800, 3500, 4100, 4550, 4950, 5450, 6200]),
        low=[900, 1300, 1900, 2500, 3100, 3800], launch=True, blips=[(.2, .5)],
        pops=[(34.3, 35.4, [6330, 6210, 6130]), (36.05, 36.9, [5520, 5460, 5400]), (38.45, 40.35, [5670, 5570, 5490, 5430, 5360]), (42.25, 44.6, [4920, 4830, 4730, 4640, 4560, 4470]), (45.5, 48.15, [4830, 4600, 4440, 4250, 4070, 3850])], cracks=None),
}
C = CARS[car]; FIRE = C['fire']; CYL = 2 * FIRE
def plain(x, band=None):
    """Takes out a turbo's whistle, a single line that does not follow the engine; the game plays its own."""
    if 'whistle' not in C: return x
    if type(C['whistle']) is list and not band:
        for b in C['whistle']: x = plain(x, b)
        return x
    lo, hi = band or C['whistle']; N = 2048; H = 512; n = len(x) // H; f1 = SR / 4 / N; a = int(lo / f1); S = np.log(np.array([np.abs(np.fft.rfft(np.pad(x[max(0, i * H - N // 2):i * H + N // 2], (max(0, N // 2 - i * H), max(0, i * H + N // 2 - len(x)))) * np.hanning(N), 4 * N))[a:int(hi / f1)] for i in range(n)]) + 1e-7)
    S -= np.array([np.convolve(np.pad(s, 60, mode='edge'), np.ones(121) / 121, 'valid') for s in S]); W = S.shape[1]; j = np.arange(W); D = S[0].copy(); B = []; q = np.arange(-12, 13)
    for t in range(1, n): P = np.pad(D, 12, constant_values=-1e9); c = np.stack([P[j + 12 + k] - .06 * abs(k) for k in q]); m = c.argmax(0); D = S[t] + c[m, j]; B.append(np.clip(j + q[m], 0, W - 1))
    p = [D.argmax()]
    for m in B[::-1]: p.append(m[p[-1]])
    p = np.array(p[::-1]); clear = np.convolve(S[np.arange(n), p], np.ones(9) / 9, 'same'); t = np.arange(len(x)) / H; ph = np.exp(2j * np.pi * np.cumsum(np.interp(t, np.arange(n), (p + a) * f1)) / SR); w = np.hanning(601); w /= w.sum(); return x - 2 * (fftconvolve(x * np.conj(ph), w, 'same') * ph).real * np.clip(np.interp(t, np.arange(n), clear) - .8, 0, 1)
X = {n: plain(sosfiltfilt(butter(2, 25, 'high', fs=SR, output='sos'), sf.read(src / f'{n}.wav')[0].mean(1))) for n in ('run', 'pull')}

def speed(x, lo, hi=None, line=FIRE):
    guide, lo, hi = (lo, min(lo) * .92, max(lo) * 1.08) if hi is None else (None, lo, hi)
    N = 4096; F = 32768; n = len(x) // HOP; pad = np.pad(x, (N // 2, N)); R = np.exp(np.arange(np.log(lo), np.log(hi), .0022)); J = len(R); j = np.arange(J); k = np.ones(301) / 301
    L = np.log(np.array([np.abs(np.fft.rfft(pad[i * HOP:i * HOP + N] * np.hanning(N), F)[:5200]) ** 2 for i in range(n)]) + 1e-10); L = np.clip(L - np.array([np.convolve(np.pad(s, 150, mode='edge'), k, 'valid') for s in L]), -2, 5)
    at = lambda o: L[:, np.minimum(np.round(R * o / 60 * F / SR).astype(int), 5199)]; u = FIRE / 6; sc = (3 * at(6 * u) + 2 * at(12 * u) + 1.2 * at(3 * u) + at(18 * u) + .8 * at(24 * u) + .7 * at(9 * u)) / 8.7 - .1 * sum(at(o * u) for o in ({6: (4, 5, 7, 8, 10), 3: (5, 7, 10, 11, 13), 2: (4.5, 7.5, 10.5, 13.5, 16.5), 4: (3.25, 4.75, 6.75, 8.75, 10.25), 5: (3.3, 4.5, 6.9, 8.1, 11.1)}[FIRE]))
    if line != FIRE: sc = sc + .6 * at(line)
    if guide: sc = sc - np.maximum(0, abs(np.log(R[None] / np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(guide)), guide)[:, None])) - .04) * 60
    D = sc[0].copy(); B = []; S = 14; q = np.arange(-S, S + 1)
    for t in range(1, n): P = np.pad(D, S, constant_values=-1e9); c = np.stack([P[j + S + a] - .015 * abs(a) for a in q]); m = c.argmax(0); D = sc[t] + c[m, j]; B.append(np.clip(j + q[m], 0, J - 1))
    p = [D.argmax()]
    for m in B[::-1]: p.append(m[p[-1]])
    return R[np.array(p[::-1])]

class Stretch:
    """One stretch of recording with the crank's position known all through it, in engine cycles of two turns."""
    def __init__(self, n, a, b, lo, hi=None, cyl=CYL):
        if type(lo) is list and hi: cyl, hi = hi, None  # low down another line than the firing tone may be the clear one
        self.cyl = cyl; self.name = f'{n} {a}'; x = self.x = X[n][int(a * SR):int(b * SR)]; q = np.arange(len(x)); r = speed(x, lo, hi, cyl / 2); r = np.convolve(np.pad(r, 4, mode='edge'), np.hanning(11)[1:-1] / np.hanning(11).sum(), 'valid')
        ph = np.cumsum(np.interp(q / HOP, np.arange(len(r)), r) / 120 / SR); y = sosfiltfilt(butter(2, [r.min() * cyl / 120 * (.8 if cyl == CYL else .9), r.max() * cyl / 120 * (1.25 if cyl == CYL else 1.1)], 'band', fs=SR, output='sos'), x); W = int(SR * max(C.get('hold', .06) if b - a > 2 else .06, 2.5 * 120 / r.mean() / 2)); w = np.hanning(W | 1); w /= w.sum()
        for _ in range(4): z = fftconvolve(y * np.exp(-2j * np.pi * cyl * ph), w, 'same'); d = np.unwrap(np.angle(z)) / (2 * np.pi * cyl); ph = ph + fftconvolve(np.pad(d, W // 2 * 2, mode='edge'), w, 'same')[W // 2 * 2:len(d) + W // 2 * 2]
        self.lock = float(np.median(np.abs(z)) / np.sqrt(fftconvolve(y ** 2, w, 'same').mean() / 2)); self.ph = np.maximum.accumulate(ph + q * 1e-10); self.fine = resample_poly(x, UP, 1); self.shift = 0
        self.rpm = np.gradient(fftconvolve(np.pad(self.ph, W, mode='reflect', reflect_type='odd'), w, 'same')[W:-W]) * 120 * SR
    def turns(self): c = np.arange(np.ceil(self.ph[0] + self.shift), np.floor(self.ph[-1] + self.shift)); return c, np.interp(np.interp(c + .5 - self.shift, self.ph, np.arange(len(self.ph))), np.arange(len(self.rpm)), self.rpm)
    def take(self, c, cycles, ref, x=None):
        """`cycles` of the recording from cycle `c` on, at a steady `ref` rpm."""
        g = np.arange(round(cycles * RATE * 120 / ref)) * ref / 120 / RATE + c - self.shift; t = np.interp(g, self.ph, np.arange(len(self.ph))) * UP; f = self.fine if x is None else x; i = np.minimum(t.astype(int), len(f) - 2); return f[i] + (t - i) * (f[i + 1] - f[i])

def mean(s, ref, tol=.12, most=40):
    c, r = s.turns(); c = c[np.abs(np.log(r / ref)) < tol]
    if len(c) < 3: return None
    c = c[np.linspace(0, len(c) - 1, min(most, len(c))).astype(int)]; return np.mean([s.take(k, 1, 6000) for k in c], 0)  # 640 points a cycle whatever the speed
def align(group, seeds):
    """The firing tone cannot tell the cylinders apart: finds which of them each stretch began on."""
    done = list(seeds)
    for s in group:
        best = None
        for o in done:
            lo, hi = max(o.rpm.min(), s.rpm.min()), min(o.rpm.max(), s.rpm.max()); ref = np.sqrt(lo * hi) if lo < hi else (o.rpm.min() if o.rpm.min() > s.rpm.max() else o.rpm.max()); A, B = mean(o, ref, .1), mean(s, ref if lo < hi else np.clip(ref, s.rpm.min(), s.rpm.max()), .1)
            if A is None or B is None: continue
            FA, FB = np.fft.rfft(A), np.fft.rfft(B); FA[60:] = 0; m = np.arange(len(FA)); FA[m % s.cyl == 0] = 0; e = np.sqrt((abs(FA) ** 2).sum() * (abs(FB[:60]) ** 2 * (m[:60] % s.cyl > 0)).sum()); c = [float((FA * np.conj(FB) * np.exp(2j * np.pi * m * k / s.cyl)).real.sum() / e) for k in range(s.cyl)]; k = int(np.argmax(c)); q = (c[k], sorted(c)[-2], k, o.name)
            if best is None or q[0] > best[0]: best = q
        if best: s.shift = -best[2] / s.cyl; print('align', s.name, 'to', best[3], 'match', round(best[0], 2), 'next', round(best[1], 2), 'cylinder', best[2])
        done.append(s)
    return done

def join(parts, F, total):
    """Lays pieces round a loop, each running F samples into the next."""
    y = np.zeros(total + 2 * F); p = 0
    for n, z in enumerate(parts):
        k = np.linspace(0, 1, F)
        if n:
            a = y[p:p + F].copy(); q = max(0, float((a * z[:F]).sum() / np.sqrt((a ** 2).sum() * (z[:F] ** 2).sum()))); w = np.sqrt(k ** 2 + (1 - k) ** 2 + 2 * k * (1 - k) * q); y[p:p + F] = (a * (1 - k) + z[:F] * k) / w; y[p + F:p + len(z)] = z[F:]
        else: y[:len(z)] = z
        p += len(z) - F
    a, b = y[total:total + F], y[:F].copy(); k = np.linspace(0, 1, F); q = max(0, float((a * b).sum() / np.sqrt((a ** 2).sum() * (b ** 2).sum()))); y[:F] = (a * (1 - k) + b * k) / np.sqrt(k ** 2 + (1 - k) ** 2 + 2 * k * (1 - k) * q); return y[:total]

def loop(group, ref, tol=.035, want=2.2, over=2, play=None):
    """A loop at `ref`: one long piece of the recording where there is one, otherwise the longest pieces there are, in turn."""
    runs = []
    while not runs or sum(n for *_, n in runs) < 14 and tol < .12:
        tol *= 1.25; runs = []
        for s in group:
            c, r = s.turns(); ok = np.abs(np.log(r / ref)) < tol; e = np.flatnonzero(np.diff(np.r_[0, ok.astype(int), 0])); runs += [(s, c[a], b - a) for a, b in zip(e[::2], e[1::2]) if b - a >= 5]
    runs.sort(key=lambda r: -r[2]); need = int(np.ceil(want * ref / 120)); play = play or ref; L = RATE * 120 / play; F = int(over * L)
    if runs[0][2] >= .6 * need: s, c, n = runs[0]; n = min(n, need + over); m = (runs[0][2] - n) // 2; parts = [s.take(c + m, n, play)]; total = n - over
    else:
        parts, total, i = [], 0, 0; runs = [r for r in runs if r[2] >= max(5, .3 * runs[0][2])]
        while total < .85 * need:  # never the same cut twice running, so nothing is heard to repeat
            s, c, n = runs[i % len(runs)]; m = n if i < len(runs) else max(5, int(n * rng.uniform(.6, 1))); parts.append(s.take(c + int(rng.integers(0, n - m + 1)), m, play)); total += m - over; i += 1
    y = join(parts, F, round(total * L)); e = np.sqrt(np.convolve(np.r_[y, y, y] ** 2, np.ones(int(3 * L)) / int(3 * L), 'same')[len(y):2 * len(y)]); y = y * (e.mean() / e) ** .8  # evens out slow swells, which would be heard going round
    return y, len(parts), total, tol
def settle(y, cycles, phase, calm):
    """Makes a loop fit to be heard going round, and beside the others. Its engine tones are the lines a whole number of cycles apart: each
    gets the phase that tone has in every loop, or two loops would cancel here and there as the revs pass from one to the next. What lies close
    beside a line is that tone swelling and fading, the same way each time round: only `calm` of it stays, and the rest goes to the line."""
    Y = np.fft.rfft(y); f = np.arange(len(Y)) * RATE / len(y); K = min(len(phase), (len(Y) - 1) // cycles); at = np.arange(1, K) * cycles; keep = np.interp(f, [0, 1200, 4000], [calm, calm, 1]); line = np.zeros(len(Y), bool); line[at] = True; w = max(1, cycles // 2 - 1)
    P = np.abs(Y) ** 2; P[line] = 0; c = np.r_[0, np.cumsum(P * (1 - keep ** 2))]; lost = c[np.minimum(at + w + 1, len(Y))] - c[at - w]; mag = np.sqrt(np.abs(Y[at]) ** 2 + lost); Y = Y * keep; Y[0] = 0; Y[at] = mag * np.exp(1j * phase[1:K]); y = np.fft.irfft(Y, len(y))
    out = np.zeros(len(y)); edges = [0, 150, 300, 600, 1200, 2500, RATE / 2]; F = np.fft.rfft(y); h = np.fft.rfft(np.roll(np.pad(np.hanning(int(.09 * RATE)) / np.hanning(int(.09 * RATE)).sum(), (0, len(y) - int(.09 * RATE))), -int(.045 * RATE)))
    ramp = lambda e: 1 / (1 + np.exp(-(np.log(np.maximum(f, 1)) - np.log(max(e, 1))) / .06))
    for a, b in zip(edges, edges[1:]):  # and any swell that is left, band by band
        z = np.fft.irfft(F * ((ramp(a) if a else 1) - (ramp(b) if b < RATE / 2 else 0)), len(y)); e = np.sqrt(np.maximum(np.fft.irfft(np.fft.rfft(z ** 2) * h, len(y)), 1e-12)); out += z * (np.sqrt((z ** 2).mean()) / e) ** (.8 * (1 - calm))
    return out
def save(path, y, rms):
    path.parent.mkdir(parents=True, exist_ok=True); y = y * rms / np.sqrt((y ** 2).mean()); y = np.where(np.abs(y) > .75, np.sign(y) * (.75 + .24 * np.tanh((np.abs(y) - .75) / .24)), y); w = wave.open(str(path), 'wb'); w.setparams((1, 2, RATE, 0, 'NONE', '')); w.writeframes((y * 32767).astype('<i2').tobytes()); w.close()

def heard(y):  # how loud a loop comes out, midway between the open air and the cabin, which swallows treble and lifts the deep end
    F = np.abs(np.fft.rfft(y)) ** 2; f = np.fft.rfftfreq(len(y), 1 / RATE); return ((F * 10 ** (5 / (1 + (f / 280) ** 2) / 10) / (1 + (f / 3000) ** 4)).sum() * F.sum()) ** .25 / len(y) * 2 ** .5
if __name__ == '__main__':
    # The pops: what is left of each once the engine under it, the usual sound of the same moment in the turns around it, is taken away.
    got = []
    for a, b, g in C['pops']:
        s = Stretch("run", a, b, g); n = len(s.x); q = np.arange(n); step = np.array([np.interp(np.clip(s.ph + k, s.ph[0], s.ph[-1]), s.ph, q) for k in (-7, -6, -5, -4, -3, -2, -1, 1, 2, 3, 4, 5, 6, 7)]); left = s.x - np.median(s.x[step.round().astype(int)], 0)
        cracks = C['cracks']
        if not cracks:  # finds them by their treble, which the engine lacks off the gas
            z = np.abs(sosfiltfilt(butter(3, [2500, 9000], 'band', fs=SR, output='sos'), left)); z = np.sqrt(np.convolve(z ** 2, np.ones(88) / 88, 'same')); base = np.array([np.median(z[max(0, i - 6600):i + 6600]) for i in range(0, n, 441)]); z = z / np.interp(q, np.arange(len(base)) * 441, base); at = np.flatnonzero(z > 4); cracks = []
            while len(at): i = at[0]; more = at[at < i + int(.05 * SR)]; last = more[-1]; cracks.append((a + i / SR, min(.16, (last - i) / SR + .07))); at = at[at > last + int(.02 * SR)]
            print('found', [(round(float(t), 3), round(float(l), 2)) for t, l in cracks])
        for t, long in cracks:
            if not a - .01 < t < b - .02: continue
            h = int((t - a - .005) * SR), int((t - a + max(long, .07) + .02) * SR); m = slice(max(0, h[0]), h[1]); e = np.ones(len(left[m])); e[:88] = np.linspace(0, 1, 88)[:len(e)]; e[-440:] = np.linspace(1, 0, 440)[-len(e):]; X['run'][int(a * SR) + m.start:int(a * SR) + m.start + len(e)] -= left[m] * e  # and out of the recording, so no loop has a pop in it
            i = int((t - a - .006) * SR); w = left[max(0, i):i + int((long + .012) * SR)]; e = np.abs(w[:int(.03 * SR)]); go = max(0, int(np.argmax(e > .3 * e.max())) - 50); w = resample_poly(w[go:], 320, 441); k = np.arange(len(w)) / RATE; end = k[-1] - k
            w = sosfiltfilt(butter(2, 70, 'high', fs=RATE, output='sos'), w) * np.minimum(1, k / .0008) * np.minimum(1, end / (.6 * k[-1])) ** 1.5; m = np.sqrt(np.convolve(w ** 2, np.ones(320) / 320, 'valid').max()); got.append((m, t, w, long))
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(4) as e: made = list(e.map(lambda a: Stretch(*a), C['on'] + C['off'] + C['still']))
    for s in made: print(s.name, 'lock', round(s.lock, 2), [int(v) for v in s.rpm[::SR // 3]])
    on, off, idle = made[:len(C['on'])], made[len(C['on']):-2], made[-2:]; align(off[-2::-1] + off[-1:], align(on, [])); align(idle, off[-1:])
    for f in (out / 'engines' / car).glob('*.wav'): f.unlink()
    raw = {(kind, ref): loop(group, ref, want=3.2 if kind == 'off' else 2.2) for kind, group in (('on', on), ('off', off)) for ref in C['refs'][kind]}; raw['idle', C['idle']] = loop(idle, C['idle'], .02, 5.5); done = {}
    lines = {k: np.fft.rfft(y)[np.arange(0, min(400, len(y) // 2 // n)) * n] for k, (y, _, n, _) in raw.items()}
    # The phases every loop shares: of those the loops came with, and a few thousand made up, the ones that keep all of them as even as the recording, without a thump each cycle.
    keys = [k for k in lines if k[0] != 'idle' and k[1] > 1900]; M = np.zeros((len(keys), 200))
    for i, k in enumerate(keys): m = np.abs(lines[k])[:200]; M[i, 1:len(m)] = m[1:]
    M /= np.sqrt((M ** 2).sum(1))[:, None]; thump = lambda t: float((np.fft.irfft(M * np.exp(1j * t[:200]), 1024) ** 4).mean() * 1024 ** 4 / 4)
    tries = [np.r_[t, np.zeros(400 - len(t))] for t in [np.angle(lines[k]) for k in keys] + [rng.uniform(-np.pi, np.pi, 400) for _ in range(1000)]]; phase = min(tries, key=thump); best = first = thump(phase)
    for n in range(6000):
        t = phase.copy(); c = rng.integers(1, 40 if n % 2 else 120, 2); t[c] = rng.uniform(-np.pi, np.pi, 2); q = thump(t)
        if q < best: phase, best = t, q
    print('thump', first, 'to', best, 'as recorded', np.mean([thump(np.r_[np.angle(lines[k]), np.zeros(400)]) for k in keys]))
    own = np.angle(lines['idle', C['idle']]); own = np.r_[own, np.zeros(400 - len(own))]
    for (kind, ref), (y, *info) in raw.items():  # the idle keeps its own, and those just above it go over to the others step by step
        k = np.clip(np.log(ref / C['idle']) / np.log(2300 / C['idle']), 0, 1); q = own + np.angle(np.exp(1j * (phase - own))) * k; y = settle(y, int(info[1]), q, 1 if kind == 'idle' else .35 if kind == 'off' else .6); done[kind, ref] = y
        print(kind, ref, 'pieces', info[0], 'cycles', info[1], 'seconds', round(len(y) / RATE, 2), 'within', round(info[2], 3)); save(out / f'engines/{car}/{kind}-{ref}.wav', y, .15 * np.clip(np.sqrt((y ** 2).mean()) / heard(y) * C['even'] * (ref / 3600) ** (.6 if ref > 3600 else -.3), .7, 1.8) if 'even' in C else .15)
    # The pull's tone, low down: between that of the real loops either side, or below them of the moments the gas goes down.
    f = np.linspace(0, RATE / 2, 200); third = lambda y, sr: np.array([np.sqrt(np.mean(P[(q >= max(30, c / 1.3)) & (q <= max(60, c * 1.3))])) for P, q in [(np.abs(np.fft.rfft(y * np.hanning(len(y)))) ** 2, np.fft.rfftfreq(len(y), 1 / sr))] for c in f])
    unit = lambda y: y / np.sqrt((y ** 2).mean()); blips = [X['run'][int(a * SR):int(b * SR)] for a, b in C['blips']]
    tone = lambda y, sr: third(unit(y), sr) / np.sqrt(len(y)); real = C['refs']['on']; dip = np.exp(np.mean([np.log(tone(b, SR)) for b in blips], 0))
    for ref in C['low']:
        if 'launch' in C:  # the lowest pulling turns there are, slowed down, with the tone of the moment first gear passed this speed
            q = on[0]; t = np.interp(ref, np.maximum.accumulate(q.rpm), np.arange(len(q.rpm))); t = int(np.clip(t, .13 * SR, len(q.x) - .13 * SR)); B = tone(q.x[t - int(.13 * SR):t + int(.13 * SR)], SR)
            y, _, n, _ = loop(on, real[0], want=3 * ref / real[0], play=ref); k = np.clip(np.log(ref / C['idle']) / np.log(2300 / C['idle']), 0, 1); y = settle(y, int(n), own + np.angle(np.exp(1j * (phase - own))) * k, .6)
        else: y = done['off', ref]; hi = min(r for r in real if r > ref); lo = max((r for r in real if r < ref), default=min(C['low'])); k = np.log(ref / lo) / np.log(hi / lo); B = (tone(done['on', lo], RATE) if lo in real else dip) ** (1 - k) * tone(done['on', hi], RATE) ** k
        g = np.clip(B / tone(y, RATE), .5, 5.5) if 'launch' not in C else np.clip(B / tone(y, RATE), .3, 3); h = firwin2(1025, f, g, fs=RATE)
        save(out / f'engines/{car}/on-{ref}.wav', np.fft.irfft(np.fft.rfft(y) * np.fft.rfft(np.roll(np.pad(h, (0, len(y) - 1025)), -512)), len(y)), .15); print('on', ref, 'tone', [round(float(20 * np.log10(v))) for v in g[[2, 5, 12, 25, 50, 100]]])
    got.sort(key=lambda g: g[0]); got = got[4 if len(got) > 15 else 0:]; print('pops', len(got), 'loudness dB', [round(20 * np.log10(g[0])) for g in got])  # the faintest are lost in the noise
    for f in (out / 'pops').glob(f'{car}-*.wav'): f.unlink()
    reals = json.loads((out / 'pops/real.json').read_text()); reals.pop(car, None) if not got else reals.update({car: [round(g[3] * .6, 3) for g in got]}); (out / 'pops/real.json').write_text(json.dumps(reals) + '\n')
    for i, (m, t, w, long) in enumerate(got): w = w * .34 / m; w = np.where(np.abs(w) > .7, np.sign(w) * (.7 + .29 * np.tanh((np.abs(w) - .7) / .29)), w); save(out / f'pops/{car}-{i:02}.wav', w, np.sqrt((w ** 2).mean()))
