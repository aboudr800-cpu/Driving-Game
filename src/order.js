// The order things are drawn in. What stands in front goes first, so that nothing behind it has to be painted and then painted over: your own car, the road, everything on it, plants, then the
// ground, the far land, the sea, and the sky last of all. The picture is the same whatever the order; only the work changes. Without this three.js goes by which material was made first, and that is
// the sky and then the ground: the most costly picture of all, drawn in full and then covered.
export const CAR = 0, ROAD = 1, PLANT = 4, GROUND = 5, FAR = 6, SEA = 7, SKY = 8; // anything without a rank comes after the road. A copy of a material keeps its rank
export const rank = (material, r) => { material.userData.rank = r; return material; };
export const rankAll = (group, r) => group.traverse(o => { for (const m of [o.material].flat()) if (m) m.userData.rank ??= r; });
const of = m => m.userData.rank ?? 2;
// For renderer.setOpaqueSort. After the rank it is three.js's own order, to the last tie, so that things made alike still follow one another.
export const order = (a, b) => a.groupOrder - b.groupOrder || a.renderOrder - b.renderOrder || of(a.material) - of(b.material) || a.material.id - b.material.id || (a.materialVariant ?? 0) - (b.materialVariant ?? 0) || a.z - b.z || a.id - b.id;
