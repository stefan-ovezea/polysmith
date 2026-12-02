import { describe, expect, it } from "vitest";
import * as THREE from "three";

import { buildDynamicGrid, getGridViewBounds, type GridPlaneFrame } from "./grid";

// A horizontal plane (normal +Y): the sketch grid of a sketch redefined onto a
// face that is edge-on to the current view.
const plane: GridPlaneFrame = {
  origin: new THREE.Vector3(0, 0, 0),
  xAxis: new THREE.Vector3(1, 0, 0),
  yAxis: new THREE.Vector3(0, 0, 1),
  normal: new THREE.Vector3(0, 1, 0),
};

function orthoCamera(direction: THREE.Vector3, distance = 200) {
  const camera = new THREE.OrthographicCamera(-100, 100, 100, -100, 0.1, 100000);
  camera.position.copy(direction.clone().normalize().multiplyScalar(distance));
  camera.up.set(0, 1, 0);
  camera.lookAt(0, 0, 0);
  camera.updateMatrixWorld(true);
  camera.updateProjectionMatrix();
  return camera;
}

function triangleCount(grid: THREE.LineSegments) {
  return grid.geometry.getAttribute("position").count;
}

const color = () => new THREE.Color(1, 1, 1);

describe("dynamic grid bounds", () => {
  // Reported: viewing a sketch whose plane was just redefined threw
  // "RangeError: Invalid array length" out of pushGridLine, repeatedly, on every
  // rendered frame. The plane was nearly edge-on to the camera, so the corner
  // rays hit it at an enormous distance and the line count exploded.
  it("stays finite when the camera looks almost along the plane", () => {
    const camera = orthoCamera(new THREE.Vector3(1, 0.00001, 0));
    const bounds = getGridViewBounds(camera, plane, 0.1, { u: 0, v: 0 }, 2);

    for (const value of [
      bounds.minU,
      bounds.maxU,
      bounds.minV,
      bounds.maxV,
    ]) {
      expect(Number.isFinite(value)).toBe(true);
    }
    // A sane grid around the target, not a slab tens of kilometres wide.
    expect(bounds.maxU - bounds.minU).toBeLessThan(1000);
    expect(bounds.maxV - bounds.minV).toBeLessThan(1000);
  });

  it("never asks for an unbounded number of lines", () => {
    // Defence in depth: even nonsense bounds must produce a bounded mesh
    // instead of looping until the array overflows.
    const grid = buildDynamicGrid(
      plane,
      0.1,
      { minU: -1e12, maxU: 1e12, minV: -1e12, maxV: 1e12 },
      color(),
      color(),
      color(),
      0.5,
    );

    expect(triangleCount(grid)).toBeLessThanOrEqual(20000);
  });

  it("still covers the view for a face-on camera", () => {
    const camera = orthoCamera(new THREE.Vector3(0, 1, 0));
    const bounds = getGridViewBounds(camera, plane, 5, { u: 0, v: 0 }, 2);
    const grid = buildDynamicGrid(
      plane,
      5,
      bounds,
      color(),
      color(),
      color(),
      0.5,
    );

    // The camera sees 200 x 200 units; the grid must span at least that.
    expect(bounds.maxU - bounds.minU).toBeGreaterThanOrEqual(200);
    expect(bounds.maxV - bounds.minV).toBeGreaterThanOrEqual(200);
    expect(triangleCount(grid)).toBeGreaterThan(0);
  });
});
