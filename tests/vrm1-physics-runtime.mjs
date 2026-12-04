// SPDX-License-Identifier: GPL-3.0-or-later
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { Quaternion, Vector3 } from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { VRMLoaderPlugin, VRMMetaLoaderPlugin } from '@pixiv/three-vrm';
import validator from 'gltf-validator';

const directory = process.argv[2];
assert(directory, 'Pass the output directory from --physics-scale');

// Let the browser loader open embedded image references during headless physics tests.
globalThis.self = globalThis;
globalThis.createImageBitmap = async () => ({ width: 1, height: 1, close() {} });

async function load(filename) {
  const file = await readFile(join(directory, filename));
  const result = await validator.validateBytes(new Uint8Array(file), { uri: filename });
  assert.equal(result.issues.numErrors, 0, JSON.stringify(result.issues.messages));
  const loader = new GLTFLoader();
  loader.register(parser => new VRMLoaderPlugin(parser, {
    autoUpdateHumanBones: false,
    metaPlugin: new VRMMetaLoaderPlugin(parser, {
      acceptLicenseUrls: ['https://creativecommons.org/publicdomain/zero/1.0/'],
    }),
  }));
  const gltf = await loader.parseAsync(file.buffer.slice(file.byteOffset, file.byteOffset + file.byteLength), '');
  const vrm = gltf.userData.vrm;
  assert.equal(vrm.springBoneManager.joints.size, 1);
  assert.equal(vrm.springBoneManager.colliders.length, 2);
  assert.equal(vrm.nodeConstraintManager.constraints.size, 3);
  const tail = vrm.scene.getObjectByName('Actual_spring_tail');
  assert(tail);
  vrm.scene.updateMatrixWorld(true);
  return { vrm, tail, head: vrm.humanoid.getRawBoneNode('head'), warnings: result.issues.numWarnings };
}

const origin = new Vector3(.23, -.19, .11);
const rotationAxis = new Vector3(1, .2, .5).normalize();
const names = ['Actual_roll_constraint', 'Actual_aim_constraint', 'Actual_rotation_constraint'];
for (const [filename, scale] of [
  ['smaller.vrm', .625], ['larger.vrm', 1.75],
  ['smaller-editable.vrm', .625], ['larger-editable.vrm', 1.75],
]) {
  const reference = await load('reference.vrm');
  const current = await load(filename);
  const resized = point => point.clone().sub(origin).multiplyScalar(scale).add(origin);
  const ref = reference.vrm.springBoneManager;
  const got = current.vrm.springBoneManager;
  for (let i = 0; i < ref.colliders.length; ++i) {
    const source = ref.colliders[i];
    const target = got.colliders[i];
    source.updateWorldMatrix(true, false);
    target.updateWorldMatrix(true, false);
    const contact = new Vector3().setFromMatrixPosition(source.colliderMatrix).add(new Vector3(.003, -.004, .005));
    const beforeNormal = new Vector3();
    const afterNormal = new Vector3();
    const before = source.shape.calculateCollision(source.colliderMatrix, contact, .013, beforeNormal);
    const after = target.shape.calculateCollision(target.colliderMatrix, resized(contact), .013 * scale, afterNormal);
    assert(before < 0 && Math.abs(before * scale - after) < 1e-7 && beforeNormal.distanceTo(afterNormal) < 1e-5,
      `${filename} ${target.shape.type} collision diverged`);
  }
  let tailError = 0;
  let rotationError = 0;
  let tailTravel = 0;
  const initial = reference.tail.getWorldPosition(new Vector3());
  for (let frame = 0; frame < 144; ++frame) {
    const rotation = new Quaternion().setFromAxisAngle(rotationAxis, .65 * Math.sin(frame * .08));
    for (const [model, factor] of [[reference, 1], [current, scale]]) {
      model.head.quaternion.copy(rotation);
      model.vrm.scene.position.set(.03 * Math.sin(frame * .17) * factor, 0, .04 * Math.sin(frame * .13) * factor);
      model.vrm.scene.updateMatrixWorld(true);
      model.vrm.update(1 / 72);
      model.vrm.scene.updateMatrixWorld(true);
    }
    const expected = reference.tail.getWorldPosition(new Vector3());
    tailError = Math.max(tailError, current.tail.getWorldPosition(new Vector3()).distanceTo(resized(expected)));
    tailTravel = Math.max(tailTravel, expected.distanceTo(initial));
    for (const name of names) {
      const before = reference.vrm.scene.getObjectByName(name).getWorldQuaternion(new Quaternion());
      const after = current.vrm.scene.getObjectByName(name).getWorldQuaternion(new Quaternion());
      rotationError = Math.max(rotationError, before.angleTo(after));
    }
  }
  assert(tailError < 2e-6 && rotationError < 2e-6 && tailTravel > .025,
    `${filename} playback diverged: tail ${tailError}, rotation ${rotationError}, travel ${tailTravel}`);
  console.log(JSON.stringify({ filename, scale, frames: 144, tailError, rotationError, tailTravel,
    gltfWarnings: current.warnings, referenceWarnings: reference.warnings }));
}
