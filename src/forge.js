// Runs beside the game: works out the engine loops of the cars whose sound is calculated (engineLoops.js), about 20 ms each, so that the picture and the wheel never wait for them.
import { buildLoop } from './engineLoops.js';
self.onmessage = ({ data: { n, l, phase, seed } }) => { const { data, rpm } = buildLoop(l, phase, seed); self.postMessage({ n, data, rpm }, [data.buffer]); };
