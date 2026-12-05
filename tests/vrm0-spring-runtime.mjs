// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { VRMLoaderPlugin, VRMMetaLoaderPlugin } from '@pixiv/three-vrm';

const directory = process.argv[2];
assert(directory, 'Pass the output directory from the VRM0 spring preview test');
const trajectories = JSON.parse(await readFile(join(directory, 'motion.json')));
globalThis.self = globalThis;
globalThis.createImageBitmap = async () => ({width: 1, height: 1, close() {}});

for (const [fileName, mode] of [['centered', 'centered'], ['world', 'world'], ['export-during', 'centered']]) {
  const file = await readFile(join(directory, fileName + '.vrm'));
  const loader = new GLTFLoader();
  loader.register(parser => new VRMLoaderPlugin(parser, {
    autoUpdateHumanBones: false,
    metaPlugin: new VRMMetaLoaderPlugin(parser, {
      acceptLicenseUrls: ['https://creativecommons.org/publicdomain/zero/1.0/'],
    }),
  }));
  const { userData: { vrm } } = await loader.parseAsync(
      file.buffer.slice(file.byteOffset, file.byteOffset + file.byteLength), '');
  const nodes = new Map([...vrm.springBoneManager.joints].map(joint => [joint.bone.name, joint.bone]));
  assert.equal(trajectories[mode].length, 48);
  assert.equal(nodes.size, Object.keys(trajectories[mode][0]).length);
  let max = 0;
  for (const [frame, pose] of trajectories[mode].entries()) {
    vrm.scene.position.x = .021 * Math.sin(frame * .15);
    vrm.scene.position.z = .014 * Math.sin(frame * .09);
    vrm.scene.updateMatrixWorld(true);
    vrm.update(1 / 72);
    vrm.scene.updateMatrixWorld(true);
    for (const [name, expected] of Object.entries(pose)) {
      const actual = nodes.get(name.replaceAll(' ', '_'));
      assert(actual, name);
      for (const [i, component] of actual.matrixWorld.elements.entries())
        max = Math.max(max, Math.abs(component - expected[i]));
    }
  }
  console.log(fileName, nodes.size, max);
  assert(max < 2e-5, fileName + ' legacy spring trajectory exceeds the world-matrix component bound');
}
