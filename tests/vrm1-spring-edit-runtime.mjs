// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { Vector3 } from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { VRMLoaderPlugin, VRMMetaLoaderPlugin } from '@pixiv/three-vrm';

globalThis.self = globalThis;
globalThis.createImageBitmap = async () => ({width: 1, height: 1, close() {}});
const directory = process.argv[2];
async function load(path) {
  const file = await readFile(join(directory, path));
  const loader = new GLTFLoader();
  loader.register(parser => new VRMLoaderPlugin(parser, {
    autoUpdateHumanBones: false,
    metaPlugin: new VRMMetaLoaderPlugin(parser, {
      acceptLicenseUrls: ['https://creativecommons.org/publicdomain/zero/1.0/'],
    }),
  }));
  const { userData: { vrm } } = await loader.parseAsync(file.buffer.slice(file.byteOffset, file.byteOffset + file.byteLength), '');
  return vrm;
}
const close = (actual, expected) => assert(Math.abs(actual - expected) < 1e-7, `${actual} should match ${expected}`);
const original = await load('source.vrm');
const originalJoint = Array.from(original.springBoneManager.joints)[0];
close(originalJoint.settings.gravityPower, 0);
assert.equal(originalJoint.colliderGroups[0].colliders[0].shape.type, 'sphere');
const detachment = [];
for (const path of ['edited.vrm', 'edited-editable.vrm']) {
  const edited = await load(path);
  assert.equal(edited.springBoneManager.joints.size, 1);
  const joint = Array.from(edited.springBoneManager.joints)[0];
  close(joint.settings.gravityPower, .27);
  close(joint.settings.dragForce, .71);
  close(joint.settings.hitRadius, .008);
  close(joint.settings.stiffness, 1);
  assert.deepEqual(joint.settings.gravityDir.toArray(), [1, 0, 0]);
  const collider = joint.colliderGroups[0].colliders[0].shape;
  assert.equal(collider.type, 'capsule');
  close(collider.radius, .024);
  close(collider.offset.x, -.11);
  close(collider.offset.y, .13);
  close(collider.tail.y, .2);
  const start = joint.child.getWorldPosition(new Vector3());
  const track = [];
  for (let frame = 0; frame < 32; frame++) {
    edited.update(1 / 72);
    edited.scene.updateMatrixWorld(true);
    track.push(joint.child.getWorldPosition(new Vector3()).toArray());
  }
  const motion = start.distanceTo(new Vector3(...track.at(-1)));
  assert(motion > .0005, 'The independently loaded tail must move');
  console.log(path, '32 frames, tail displacement', motion);
  detachment.push(track);
}
assert.deepEqual(...detachment);
