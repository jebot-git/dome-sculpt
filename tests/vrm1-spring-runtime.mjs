// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { Vector3 } from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { VRMLoaderPlugin, VRMMetaLoaderPlugin } from '@pixiv/three-vrm';

const directory = process.argv[2];
assert(directory, 'Pass the output directory from --spring-preview');
const trajectories = JSON.parse(await readFile(join(directory, 'spring-motion.json')));
globalThis.self = globalThis;
globalThis.createImageBitmap = async () => ({width: 1, height: 1, close() {}});

for (const mode of ['free', 'sphere', 'capsule', 'world']) {
  const file = await readFile(join(directory, mode + '.vrm'));
  const loader = new GLTFLoader();
  loader.register(parser => new VRMLoaderPlugin(parser, {
    autoUpdateHumanBones: false,
    metaPlugin: new VRMMetaLoaderPlugin(parser, {
      acceptLicenseUrls: ['https://creativecommons.org/publicdomain/zero/1.0/'],
    }),
  }));
  const { userData: { vrm } } = await loader.parseAsync(
      file.buffer.slice(file.byteOffset, file.byteOffset + file.byteLength), '');
  const tail = vrm.scene.getObjectByName('Actual_spring_tail');
  assert(tail);
  assert.equal(vrm.springBoneManager.joints.size, 1);
  assert.equal(trajectories[mode].length, 48);
  let max = 0;
  for (const [frame, position] of trajectories[mode].entries()) {
    vrm.scene.position.x = .02 * Math.sin(frame * .18);
    vrm.scene.updateMatrixWorld(true);
    vrm.update(1 / 72);
    vrm.scene.updateMatrixWorld(true);
    max = Math.max(max, tail.getWorldPosition(new Vector3()).distanceTo(new Vector3(...position)));
  }
  console.log(mode, max);
  assert(max < 2e-6, mode + ' spring trajectory exceeds the two micrometre comparison bound');
}
