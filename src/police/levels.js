// Everything that makes the police easier or harder, in one table of plain numbers. Nothing else in this folder asks which level it is.
//
// How it drives
//   grip      share of its tyres' hold it dares to use in bends and when braking; 1 is all of it
//   line      how much of the road's width its line uses: 0 keeps to the middle of its lane, 1 cuts every bend from edge to edge
//   think     seconds between two looks at the road ahead
//   look      how many seconds ahead it searches for a way through traffic
//   gates     in how many steps it plans that way: few steps only see the next car, many see a gap behind the gap
//   margin    metres it wants to keep to other cars and walls
//   push      share of the pedal's travel it uses to speed up
//   slip      how far its judgement of a bend can be off, up to this share, wandering over some seconds
// What it knows
//   react     seconds until it acts on what the car in front does
//   sight     metres it can see on a clear day; `side` is how far to each side, in radians, once it is chasing
//   guess     how it searches: 0 goes to where the car was last seen, 1 follows the road the way it was going, 2 also thinks of side roads, stopping and turning round
//   giveUp    seconds without anyone seeing the car until the chase is over
// What it does
//   fleet     which cars they drive (cars.js), in the order in which they join
//   cars      police cars in the chase at once
//   calls     how many cars may join in all, counting those that take over from one that fell behind
//   join      seconds between calling for another car and its coming
//   wreck     a crash harder than this, in metres per second, and a police car is out of the chase
//   ahead     whether cars that join may come from further along the road, to be there first
//   wrongWay  whether it follows against the traffic
//   beside, block, nudge   whether it pulls alongside, slows the car from in front, and nudges its rear quarter
//   hold      seconds the car has to be held standing until it is caught
// Its car
//   power, hold of the tyres, next to the car it chases: 1 is exactly as good; the car itself adds its own `edge` (cars.js). The police car is the same kind of Vehicle with the same physics.
//   lift      a little extra engine power when far behind, for fun: a share, and none on Hard
export const LEVELS = {
  easy: { name: 'Easy', fleet: ['explorer'], grip: .68, line: 0, think: .2, look: 2.4, gates: 3, margin: .9, push: .9, slip: .1, react: .55, sight: 330, side: 1, guess: 0, giveUp: 15, cars: 1, calls: 1, join: 30, wreck: 9, ahead: false, wrongWay: false, beside: false, block: false, nudge: false, hold: 4, power: .86, tires: .94, lift: .1 },
  medium: { name: 'Medium', fleet: ['charger'], grip: .8, line: .55, think: .12, look: 3.2, gates: 5, margin: .6, push: .92, slip: .05, react: .3, sight: 380, side: 1.5, guess: 1, giveUp: 18, cars: 2, calls: 3, join: 22, wreck: 11, ahead: false, wrongWay: true, beside: true, block: false, nudge: false, hold: 3, power: .95, tires: 1, lift: .06 },
  hard: { name: 'Hard', fleet: ['viper', 'charger', 'viper'], grip: .95, line: 1, think: .08, look: 4, gates: 7, margin: .38, push: 1, slip: .015, react: .14, sight: 470, side: 2.4, guess: 2, giveUp: 26, cars: 3, calls: 5, join: 13, wreck: 13, ahead: true, wrongWay: true, beside: true, block: true, nudge: true, hold: 2.5, power: 1, tires: 1, lift: 0 },
};
export const ORDER = ['off', 'easy', 'medium', 'hard'];
