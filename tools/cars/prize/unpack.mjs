// The cars here are packed with Draco. Blender, three.js and Unreal read that by themselves; a script that reads the numbers in the file itself (tools/build_cars.py of the browser game does) needs them unpacked:
//   in a folder outside the repository: npm i @gltf-transform/core @gltf-transform/extensions draco3dgltf, copy this file there, then node unpack.mjs packed.glb plain.glb
import { NodeIO } from '@gltf-transform/core';
import { ALL_EXTENSIONS } from '@gltf-transform/extensions';
import draco from 'draco3dgltf';
const [from, to] = process.argv.slice(2), io = new NodeIO().registerExtensions(ALL_EXTENSIONS).registerDependencies({ 'draco3d.decoder': await draco.createDecoderModule() }), car = await io.read(from);
for (const e of car.getRoot().listExtensionsUsed()) if (e.extensionName === 'KHR_draco_mesh_compression') e.dispose();
await io.write(to, car);
