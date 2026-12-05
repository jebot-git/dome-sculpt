// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { Matrix4 } from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { VRMLoaderPlugin, VRMMetaLoaderPlugin } from '@pixiv/three-vrm';

const directory = process.argv[2];
assert(directory, 'Pass the output directory from the VRM0 spring preview test');
globalThis.self = globalThis;
globalThis.createImageBitmap = async () => ({width: 1, height: 1, close() {}});

async function load(fileName) {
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
  return vrm;
}

function compare(pose, nodes) {
  let max = 0;
  for (const [name, expected] of Object.entries(pose)) {
    const actual = nodes.get(name.replaceAll(' ', '_'));
    assert(actual, name);
    for (const [i, component] of actual.matrixWorld.elements.entries())
      max = Math.max(max, Math.abs(component - expected[i]));
  }
  return max;
}

if (process.argv[3] === '--creator') {
  const motions = JSON.parse(await readFile(join(directory, 'creator-motion.json')));
  for (const [name, motion] of Object.entries(motions)) {
    const vrm = await load(name);
    const driver = vrm.scene.getObjectByName(motion.driver);
    assert(driver);
    if (name === 'shaped') {
      // Three-vrm applies node scale to offsets and bone lengths, leaving
      // legacy collider radii and forces in world units. Apply the same
      // uniform instance scaling as the native solver for this comparison.
      const scale = driver.getWorldScale(driver.scale.clone()).x;
      assert(Math.abs(scale - .83) < 1e-6);
      for (const collider of vrm.springBoneManager.colliders)
        collider.shape.radius *= scale;
      for (const joint of vrm.springBoneManager.joints) {
        joint.settings.hitRadius *= scale;
        joint.settings.stiffness *= scale;
        joint.settings.gravityPower *= scale;
      }
    }
    const nodes = new Map([...vrm.springBoneManager.joints].map(joint => [joint.bone.name, joint.bone]));
    assert.equal(motion.frames.length, 32);
    assert.equal(nodes.size, Object.keys(motion.frames[0].joints).length);
    const matrix = new Matrix4();
    let max = 0;
    for (const frame of motion.frames) {
      matrix.fromArray(frame.driver).decompose(driver.position, driver.quaternion, driver.scale);
      vrm.scene.updateMatrixWorld(true);
      vrm.update(1 / 72);
      vrm.scene.updateMatrixWorld(true);
      max = Math.max(max, compare(frame.joints, nodes));
    }
    console.log(name, nodes.size, max);
    assert(max < 2e-5, name + ' VRoid spring trajectories exceed the world-matrix component bound');
  }
} else {
  const trajectories = JSON.parse(await readFile(join(directory, 'motion.json')));
  for (const [fileName, mode] of [['centered', 'centered'], ['world', 'world'], ['export-during', 'centered']]) {
    const vrm = await load(fileName);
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
      max = Math.max(max, compare(pose, nodes));
    }
    console.log(fileName, nodes.size, max);
    assert(max < 2e-5, fileName + ' legacy spring trajectory exceeds the world-matrix component bound');
  }
}
