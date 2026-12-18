/**
 * WebAssembly 冒烟：在 Node 里直接调用 C ABI，验证的是“同一份引擎代码换平台后行为不变”。
 *
 * 与 examples/c/smoke.c 的关系：不是逐条复刻 662 项，而是覆盖编辑闭环的关键路径
 * （写入 / 派生 / 快照往返 / 撤销重做 / 擦除切分与切点标记 / 整份平移 / 边界 / 预置 / 重采样）。
 * 用法：node tools/wasm-smoke.mjs <path-to-strial.wasm>
 */
import { readFile } from "node:fs/promises";

const path = process.argv[2];
if (!path) {
  console.error("usage: node tools/wasm-smoke.mjs <strial.wasm>");
  process.exit(2);
}

const bytes = await readFile(path);
const { instance } = await WebAssembly.instantiate(bytes, {});
const api = instance.exports;
const memory = api.memory;

let checks = 0;
function require_(condition, what) {
  checks++;
  if (!condition) {
    console.error(`check failed: ${what}`);
    process.exit(1);
  }
}
function status(call, expected, what) {
  const actual = call();
  require_(actual === expected, `${what} (status ${actual} != ${expected})`);
}

// 把 JS 数组写进 wasm 线性内存，返回指针。
function writeBytes(size, fill) {
  const pointer = api.st_alloc(size);
  if (!pointer) throw new Error(`st_alloc(${size}) failed`);
  fill(new DataView(memory.buffer), pointer);
  return pointer;
}

const ST_OK = 0;
const ST_BUFFER_TOO_SMALL = 4;
const ST_INVALID_STATE = 3;
const SAMPLE_SIZE = 32; // x f64, y f64, time u64, pressure f32, flags u32

function writeSamples(points) {
  const size = points.length * SAMPLE_SIZE;
  return writeBytes(size, (view, base) => {
    points.forEach((point, index) => {
      const at = base + index * SAMPLE_SIZE;
      view.setFloat64(at, point.x, true);
      view.setFloat64(at + 8, point.y, true);
      view.setBigUint64(at + 16, BigInt(point.time), true);
      view.setFloat32(at + 24, point.pressure ?? 0, true);
      view.setUint32(at + 28, point.flags ?? 0, true);
    });
  });
}

// 0. 导出清单核对：C ABI 的符号必须都在 wasm 里
const moduleExports = new Set(
  WebAssembly.Module.exports(new WebAssembly.Module(bytes)).map((entry) => entry.name),
);
const requiredExports = [
  "st_abi_version", "st_features", "st_create", "st_destroy", "st_begin", "st_append",
  "st_finish", "st_cancel", "st_undo", "st_redo", "st_save", "st_load", "st_get_state",
  "st_read_points", "st_read_brush_points", "st_hit_test", "st_erase_stroke", "st_erase_path",
  "st_copy_strokes", "st_paste", "st_cut_strokes", "st_document_bounds", "st_translate_all",
  "st_brush_preset", "st_resample_stroke", "st_predict_ex", "st_alloc", "st_free",
  "st_begin_with_id", "st_read_stroke_id", "st_set_stroke_id", "memory",
];
const missingExports = requiredExports.filter((name) => !moduleExports.has(name));
if (missingExports.length > 0) {
  console.error(`missing wasm exports: ${missingExports.join(", ")}`);
  process.exit(1);
}
checks++;

// 1. 版本与能力位
require_(api.st_abi_version() === 1, "abi version is 1");
const features = api.st_features();
require_(Number(features & 131071n) === 131071, "features cover bits 0-16");
require_((features & (1n << 16n)) !== 0n, "features advertise host alloc");

// 2. 建文档、写一笔
const handlePtr = api.st_alloc(8);
require_(handlePtr !== 0, "handle slot allocated");
status(() => api.st_create(handlePtr), ST_OK, "create");
const view = new DataView(memory.buffer);
const handle = view.getBigUint64(handlePtr, true);
require_(handle !== 0, "handle is non-zero");

status(() => api.st_begin(handle, 3.0, 0x11223344), ST_OK, "begin");
const samples = [];
for (let i = 0; i <= 40; i++) {
  samples.push({ x: i * 5, y: (i % 10) * 2, time: i * 1000 });
}
const samplePtr = writeSamples(samples);
status(() => api.st_append(handle, samplePtr, samples.length), ST_OK, "append");
status(() => api.st_finish(handle), ST_OK, "finish");

const statePtr = api.st_alloc(32);
status(() => api.st_get_state(handle, statePtr), ST_OK, "get state");
const state = readState(statePtr, new DataView(memory.buffer));
require_(state.strokeCount === 1, "one committed stroke");
require_(state.revision >= 2n, `revision after begin/finish (${state.revision})`);

// 3. 派生笔刷点（读取类接口是截断语义：先问点数再取）
const requiredPtr = api.st_alloc(4);
const infoPtrEarly = api.st_alloc(56);
status(() => api.st_get_stroke(handle, state.revision, 0, infoPtrEarly), ST_OK, "stroke info");
const earlyInfo = readStrokeInfo(infoPtrEarly, new DataView(memory.buffer));
require_(earlyInfo.pointCount === samples.length, `point count ${earlyInfo.pointCount}`);
const brushOptions = brushOptionsPtr();
const brushBuf = api.st_alloc(earlyInfo.pointCount * 24);
status(
  () => api.st_read_brush_points(handle, state.revision, 0, 0, brushOptions, brushBuf,
    earlyInfo.pointCount, requiredPtr),
  ST_OK,
  "read brush points",
);
const brushWritten = new DataView(memory.buffer).getUint32(requiredPtr, true);
require_(brushWritten === samples.length, `brush point count ${brushWritten}`);

// 4. 快照往返
let snapshotSize = 0;
status(() => api.st_save(handle, 0, 0, requiredPtr), ST_BUFFER_TOO_SMALL, "save probe");
snapshotSize = new DataView(memory.buffer).getUint32(requiredPtr, true);
require_(snapshotSize > 8, `snapshot size ${snapshotSize}`);
const snapshotPtr = api.st_alloc(snapshotSize);
status(() => api.st_save(handle, snapshotPtr, snapshotSize, requiredPtr), ST_OK, "save");
const magic = String.fromCharCode(...new Uint8Array(memory.buffer, snapshotPtr, 8));
require_(magic.startsWith("STRIAL"), `snapshot magic ${JSON.stringify(magic)}`);

const otherPtr = api.st_alloc(8);
status(() => api.st_create(otherPtr), ST_OK, "create second");
const other = new DataView(memory.buffer).getBigUint64(otherPtr, true);
status(() => api.st_load(other, snapshotPtr, snapshotSize), ST_OK, "load");
status(() => api.st_get_state(other, statePtr), ST_OK, "state after load");
require_(readState(statePtr, new DataView(memory.buffer)).strokeCount === 1, "load keeps the stroke");

// 5. 撤销 / 重做
status(() => api.st_undo(other), ST_OK, "undo");
status(() => api.st_get_state(other, statePtr), ST_OK, "state after undo");
require_(readState(statePtr, new DataView(memory.buffer)).strokeCount === 0, "undo removes the stroke");
status(() => api.st_redo(other), ST_OK, "redo");
status(() => api.st_get_state(other, statePtr), ST_OK, "state after redo");
require_(readState(statePtr, new DataView(memory.buffer)).strokeCount === 1, "redo restores it");

// 6. 局部擦除：切成两段，切口带 bit1
status(() => api.st_get_state(other, statePtr), ST_OK, "state before erase");
let revision = readState(statePtr, new DataView(memory.buffer)).revision;
const pathPtr = writeBytes(16, (view, base) => {
  view.setFloat64(base, 100, true);
  view.setFloat64(base + 8, 10, true);
});
status(() => api.st_erase_path(other, revision, pathPtr, 1, 12.0), ST_OK, "erase path");
status(() => api.st_get_state(other, statePtr), ST_OK, "state after erase");
const split = readState(statePtr, new DataView(memory.buffer));
require_(split.strokeCount === 2, `erase splits into 2 fragments (got ${split.strokeCount})`);

const infoPtr = api.st_alloc(56);
const pointBuf = api.st_alloc(64 * SAMPLE_SIZE);
status(() => api.st_get_stroke(other, split.revision, 0, infoPtr), ST_OK, "stroke info");
const info = readStrokeInfo(infoPtr, new DataView(memory.buffer));
require_(info.pointCount > 2, `fragment keeps interior vertices (${info.pointCount} points)`);
status(
  () => api.st_read_points(other, split.revision, 0, 0, pointBuf, info.pointCount, requiredPtr),
  ST_OK,
  "read points",
);
const written = new DataView(memory.buffer).getUint32(requiredPtr, true);
require_(written === info.pointCount, "read point count matches");
const lastFlags = new DataView(memory.buffer).getUint32(pointBuf + (written - 1) * SAMPLE_SIZE + 28, true);
require_((lastFlags & 2) === 2, `cut end is marked (flags ${lastFlags})`);
const firstFlags = new DataView(memory.buffer).getUint32(pointBuf + 28, true);
require_((firstFlags & 2) === 0, "original start is not marked");

// 7. 文档边界与整份平移
const boundsPtr = api.st_alloc(32);
const strokeCountPtr = api.st_alloc(4);
const foundPtr = api.st_alloc(4);
status(() => api.st_get_state(other, statePtr), ST_OK, "state before bounds");
revision = readState(statePtr, new DataView(memory.buffer)).revision;
status(
  () => api.st_document_bounds(other, revision, boundsPtr, strokeCountPtr, foundPtr),
  ST_OK,
  "document bounds",
);
const before = readBounds(boundsPtr, new DataView(memory.buffer));
require_(new DataView(memory.buffer).getUint32(foundPtr, true) === 1, "bounds found");
status(() => api.st_translate_all(other, revision, 0, 25), ST_OK, "translate all");
status(() => api.st_get_state(other, statePtr), ST_OK, "state after translate");
revision = readState(statePtr, new DataView(memory.buffer)).revision;
status(
  () => api.st_document_bounds(other, revision, boundsPtr, strokeCountPtr, foundPtr),
  ST_OK,
  "bounds after translate",
);
const after = readBounds(boundsPtr, new DataView(memory.buffer));
require_(Math.abs(after.minY - (before.minY + 25)) < 1e-9, "translate moved the content");

// 8. 笔型预置与重采样
const ratioPtr = api.st_alloc(8);
status(() => api.st_brush_preset(1, 3, ratioPtr), ST_OK, "brush preset");
require_(Math.abs(new DataView(memory.buffer).getFloat64(ratioPtr, true) - 0.26) < 1e-12, "pencil level 3 ratio");

const resampleOptsPtr = api.st_alloc(40);
writeResampleOptions(resampleOptsPtr, new DataView(memory.buffer));

status(
  () => api.st_resample_stroke(other, revision, 0, resampleOptsPtr, 0, 0, requiredPtr),
  ST_BUFFER_TOO_SMALL,
  "resample probe",
);
const resampled = new DataView(memory.buffer).getUint32(requiredPtr, true);
require_(resampled > 2, `resample produces points (${resampled})`);
const resampledOutput = api.st_alloc(resampled * 24);
status(() => api.st_resample_stroke(other, revision, 0, resampleOptsPtr, resampledOutput,
  resampled, requiredPtr), ST_OK, "resample fills all declared points");
require_(new DataView(memory.buffer).getUint32(requiredPtr, true) === resampled, "resample written count");

// 9. 释放
status(() => api.st_destroy(other), ST_OK, "destroy second");
status(() => api.st_destroy(handle), ST_OK, "destroy first");

// 11. M20：128 位身份与 pressure presence 必须一同进入原生格式 4。
const namedPtr = api.st_alloc(8);
status(() => api.st_create(namedPtr), ST_OK, "create named document");
const named = new DataView(memory.buffer).getBigUint64(namedPtr, true);
const idPtr = api.st_alloc(16);
new DataView(memory.buffer).setBigUint64(idPtr, 0x102n, true);
new DataView(memory.buffer).setBigUint64(idPtr + 8, 0x304n, true);
status(() => api.st_begin_with_id(named, 3.0, 0x112233ff, idPtr), ST_OK, "begin with identity");
for (let i = 0; i < 2; i++) {
  const point = api.st_alloc(32);
  const sample = new DataView(memory.buffer);
  sample.setFloat64(point, i * 5, true);
  sample.setBigUint64(point + 16, BigInt(i * 16000), true);
  sample.setFloat32(point + 24, i ? 1 : 0.25, true);
  sample.setUint32(point + 28, 1, true);
  status(() => api.st_append(named, point, 1), ST_OK, "append with pressure presence");
}
status(() => api.st_finish(named), ST_OK, "commit named stroke");
status(() => api.st_get_state(named, statePtr), ST_OK, "named state");
const identityWire = api.st_alloc(16);
status(() => api.st_read_stroke_id(named, readState(statePtr, new DataView(memory.buffer)).revision,
  0, identityWire), ST_OK, "read native identity");
require_(new DataView(memory.buffer).getBigUint64(identityWire, true) === 0x102n &&
  new DataView(memory.buffer).getBigUint64(identityWire + 8, true) === 0x304n, "full 128-bit identity");
const pressurePoints = api.st_alloc(48);
status(() => api.st_read_brush_points(named, readState(statePtr, new DataView(memory.buffer)).revision,
  0, 0, brushOptions, pressurePoints, 2, requiredPtr), ST_OK, "read pressure width");
const pressureWidth = new DataView(memory.buffer).getFloat64(pressurePoints + 16, true);
require_(Math.abs(pressureWidth - 1.3125) < 1e-12, `Strial pressure width ${pressureWidth}`);
status(() => api.st_save(named, 0, 0, requiredPtr), ST_BUFFER_TOO_SMALL, "format 4 size");
const size4 = new DataView(memory.buffer).getUint32(requiredPtr, true);
const bytes4 = api.st_alloc(size4);
status(() => api.st_save(named, bytes4, size4, requiredPtr), ST_OK, "write format 4");
require_(String.fromCharCode(...new Uint8Array(memory.buffer, bytes4, 8)) === "STRIAL04", "format 4 magic");
const restoredPtr = api.st_alloc(8);
status(() => api.st_create(restoredPtr), ST_OK, "create format 4 target");
const restored = new DataView(memory.buffer).getBigUint64(restoredPtr, true);
status(() => api.st_load(restored, bytes4, size4), ST_OK, "load format 4");
status(() => api.st_get_state(restored, statePtr), ST_OK, "read restored state");
const restoredState = readState(statePtr, new DataView(memory.buffer));
require_(restoredState.canUndo === 0, "format 4 import has no user undo");
require_(restoredState.canRedo === 0, "format 4 import has no user redo");
status(() => api.st_read_stroke_id(restored, readState(statePtr, new DataView(memory.buffer)).revision,
  0, identityWire), ST_OK, "identity survives native restore");
require_(new DataView(memory.buffer).getBigUint64(identityWire, true) === 0x102n, "restored identity high bits");
// 相同 ID 的重复设置允许为空操作；不同 ID 的改写必须被拒绝。
new DataView(memory.buffer).setBigUint64(idPtr + 8, 0x305n, true);
status(() => api.st_set_stroke_id(restored, readState(statePtr, new DataView(memory.buffer)).revision,
  0, idPtr), ST_INVALID_STATE, "committed identity is immutable");
status(() => api.st_destroy(named), ST_OK, "destroy named document");
status(() => api.st_destroy(restored), ST_OK, "destroy format 4 target");

console.log(`wasm smoke: ${checks} checks passed`);

function readState(pointer, view) {
  return {
    revision: view.getBigUint64(pointer, true),
    strokeCount: view.getUint32(pointer + 8, true),
    activePoints: view.getUint32(pointer + 12, true),
    canUndo: view.getUint32(pointer + 20, true),
    canRedo: view.getUint32(pointer + 24, true),
  };
}

function readStrokeInfo(pointer, view) {
  return {
    width: view.getFloat64(pointer, true),
    minX: view.getFloat64(pointer + 8, true),
    minY: view.getFloat64(pointer + 16, true),
    maxX: view.getFloat64(pointer + 24, true),
    maxY: view.getFloat64(pointer + 32, true),
    color: view.getUint32(pointer + 40, true),
    pointCount: view.getUint32(pointer + 44, true),
  };
}

function readBounds(pointer, view) {
  return {
    minX: view.getFloat64(pointer, true),
    minY: view.getFloat64(pointer + 8, true),
    maxX: view.getFloat64(pointer + 16, true),
    maxY: view.getFloat64(pointer + 24, true),
  };
}

function brushOptionsPtr() {
  const pointer = api.st_alloc(24);
  const view = new DataView(memory.buffer);
  view.setFloat64(pointer, 0.5, true);
  view.setFloat64(pointer + 8, 0.25, true);
  view.setUint32(pointer + 16, 1, true);
  view.setUint32(pointer + 20, 0, true);
  return pointer;
}

function writeResampleOptions(pointer, view) {
  new Uint8Array(memory.buffer, pointer, 40).fill(0);
  view.setFloat64(pointer, 0.3, true); // spacing_ratio
  view.setFloat64(pointer + 8, 0.5, true); // brush.alpha
  view.setFloat64(pointer + 16, 0.25, true); // brush.min_width_ratio
  view.setUint32(pointer + 24, 1, true); // brush.pressure_enabled
  view.setUint32(pointer + 28, 0, true); // brush.reserved
  view.setUint32(pointer + 32, 0, true); // options.reserved（自然对齐后总大小 40 字节）
}
