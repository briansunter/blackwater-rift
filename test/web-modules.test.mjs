import assert from "node:assert/strict";
import fs from "node:fs";
import { test } from "node:test";

import { CONTROL_BINDINGS, KEYBOARD_BINDINGS, ROM_URL } from "../src-web/constants.js";
import { createAudioPreference, createCanvasScreen, detectVerticalTearFrame } from "../src-web/emulator-runner.js";
import { bindDirectionalPads, bindKeyboardControls, bindVirtualButtons } from "../src-web/input.js";
import { base64ToBuffer, bufferToBase64, createSaveStore } from "../src-web/save-store.js";

const stylePath = new URL("../src-web/style.css", import.meta.url);

function memoryStorage(initial = {}) {
  const values = new Map(Object.entries(initial));
  return {
    getItem(key) {
      return values.has(key) ? values.get(key) : null;
    },
    setItem(key, value) {
      values.set(key, value);
    },
    removeItem(key) {
      values.delete(key);
    },
    dump() {
      return Object.fromEntries(values);
    }
  };
}

test("constants point at the Blackwater Rift ROM and controls", () => {
  assert.equal(ROM_URL, "/roms/blackwater-rift.gb");
  assert.equal(CONTROL_BINDINGS.a, "isPressingA");
  assert.equal(CONTROL_BINDINGS.b, "isPressingB");
  assert.equal(KEYBOARD_BINDINGS.KeyZ, "b");
  assert.equal(KEYBOARD_BINDINGS.KeyX, "a");
});

test("audio preference defaults to muted and survives storage failures", () => {
  const preference = createAudioPreference({
    storage: { getItem: () => null, setItem() { throw new Error("private mode"); } },
    key: "audio"
  });
  assert.equal(preference.muted, true);
  preference.setMuted(false);
  assert.equal(preference.muted, false);
});

test("SaveStore round-trips optional emulator SRAM buffers", () => {
  const bytes = Uint8Array.from([1, 2, 3, 250]);
  const encoded = bufferToBase64(bytes.buffer);
  assert.deepEqual([...new Uint8Array(base64ToBuffer(encoded))], [...bytes]);

  const storage = memoryStorage({ sram: encoded });
  const saveStore = createSaveStore({ storage, key: "sram", logger: { warn() {} } });
  const instance = {
    restored: null,
    setCartridgeSaveRam(buffer) {
      this.restored = [...new Uint8Array(buffer)];
    },
    getCartridgeSaveRam() {
      return Uint8Array.from([7, 8, 9]).buffer;
    },
    setOnWriteToCartridgeRam(callback) {
      this.callback = callback;
    }
  };

  assert.equal(saveStore.restore(instance), true);
  assert.deepEqual(instance.restored, [1, 2, 3, 250]);
  assert.equal(saveStore.persist(instance), true);
  assert.deepEqual([...new Uint8Array(base64ToBuffer(storage.getItem("sram")))], [7, 8, 9]);
});

test("SaveStore contains browser storage failures", () => {
  const warnings = [];
  const logger = { warn(message) { warnings.push(message); } };
  const readFailure = createSaveStore({
    storage: { getItem() { throw new Error("private mode"); } },
    key: "sram",
    logger
  });
  assert.equal(readFailure.restore({}), false);

  const writeFailure = createSaveStore({
    storage: { setItem() { throw new Error("quota"); } },
    key: "sram",
    logger
  });
  assert.equal(writeFailure.persist({ getCartridgeSaveRam: () => Uint8Array.of(1).buffer }), false);
  assert.equal(warnings.length, 2);
});

test("virtual buttons and keyboard bindings update emulator input", () => {
  const events = new Map();
  let active = false;
  const button = {
    dataset: { key: "a" },
    classList: {
      add() { active = true; },
      remove() { active = false; }
    },
    addEventListener(type, listener) {
      events.set(type, listener);
    },
    removeEventListener(type, listener) {
      if (events.get(type) === listener) events.delete(type);
    }
  };
  const input = { isPressingA: false, isPressingB: false };
  const unbindVirtual = bindVirtualButtons({ root: { querySelectorAll: () => [button] }, input });
  events.get("pointerdown")({ pointerId: 1, preventDefault() {} });
  events.get("pointerdown")({ pointerId: 2, preventDefault() {} });
  assert.equal(input.isPressingA, true);
  events.get("pointerup")({ pointerId: 1, preventDefault() {} });
  assert.equal(input.isPressingA, true);
  events.get("pointerup")({ pointerId: 2, preventDefault() {} });
  assert.equal(input.isPressingA, false);
  events.get("pointerdown")({ pointerId: 3, preventDefault() {} });
  assert.equal(active, true);
  unbindVirtual();
  assert.equal(input.isPressingA, false);
  assert.equal(active, false);

  const keyboardEvents = new Map();
  const unbindKeyboard = bindKeyboardControls({
    root: {
      addEventListener(type, listener) {
        keyboardEvents.set(type, listener);
      },
      removeEventListener(type, listener) {
        if (keyboardEvents.get(type) === listener) keyboardEvents.delete(type);
      }
    },
    input
  });
  keyboardEvents.get("keydown")({ code: "KeyZ", preventDefault() {} });
  keyboardEvents.get("keydown")({ code: "z", preventDefault() {} });
  assert.equal(input.isPressingB, true);
  keyboardEvents.get("keyup")({ code: "KeyZ", preventDefault() {} });
  assert.equal(input.isPressingB, true);
  keyboardEvents.get("blur")({});
  assert.equal(input.isPressingB, false);
  unbindKeyboard();
});

test("keyboard ignores focused buttons and releases emulator-native keys on blur", () => {
  const keyboardEvents = new Map();
  const root = {
    addEventListener(type, listener) {
      keyboardEvents.set(type, listener);
    },
    removeEventListener(type, listener) {
      if (keyboardEvents.get(type) === listener) keyboardEvents.delete(type);
    }
  };
  const input = { isPressingA: false, isPressingStart: false };
  const unbind = bindKeyboardControls({ root, input });

  /* Enter on a focused button must keep its native activation. */
  let prevented = false;
  keyboardEvents.get("keydown")({
    code: "Enter",
    target: { closest: (selector) => (selector.includes("button") ? {} : null) },
    preventDefault() {
      prevented = true;
    }
  });
  assert.equal(prevented, false);
  assert.equal(input.isPressingStart, false);

  /* The emulator's built-in keyboard manager writes the same flags; a blur
   * must release them even though this binder never saw the keydown. */
  input.isPressingA = true;
  keyboardEvents.get("blur")({});
  assert.equal(input.isPressingA, false);
  unbind();
});

test("directional pad supports press-and-slide control", () => {
  const events = new Map();
  const buttons = new Map(["up", "down", "left", "right"].map((key) => [
    key,
    { classList: { toggle() {}, remove() {} } }
  ]));
  const pad = {
    querySelector(selector) {
      return buttons.get(selector.match(/"(.+)"/)[1]);
    },
    getBoundingClientRect() {
      return { left: 10, top: 20, width: 100, height: 100 };
    },
    addEventListener(type, listener) {
      events.set(type, listener);
    },
    removeEventListener(type, listener) {
      if (events.get(type) === listener) events.delete(type);
    }
  };
  const input = {
    isPressingUp: false,
    isPressingDown: false,
    isPressingLeft: false,
    isPressingRight: false
  };
  const unbind = bindDirectionalPads({ root: { querySelectorAll: () => [pad] }, input });
  events.get("pointerdown")({ clientX: 105, clientY: 70, preventDefault() {} });
  assert.equal(input.isPressingRight, true);
  events.get("pointermove")({ clientX: 60, clientY: 115, preventDefault() {} });
  assert.equal(input.isPressingRight, false);
  assert.equal(input.isPressingDown, true);
  events.get("pointermove")({ clientX: 105, clientY: 115, preventDefault() {} });
  assert.equal(input.isPressingDown, true);
  assert.equal(input.isPressingRight, true);
  events.get("pointermove")({ clientX: 60, clientY: 70, preventDefault() {} });
  assert.equal(input.isPressingDown, false);
  assert.equal(input.isPressingRight, false);
  events.get("pointermove")({ clientX: 60, clientY: 115, preventDefault() {} });
  events.get("pointerup")({ clientX: 60, clientY: 115, preventDefault() {} });
  assert.equal(input.isPressingDown, false);
  unbind();
});

test("directional pad releases on blur and leaves keyboard directions alone", () => {
  const events = new Map();
  const rootEvents = new Map();
  const buttons = new Map(["up", "down", "left", "right"].map((key) => [
    key,
    { classList: { toggle() {}, remove() {} } }
  ]));
  const pad = {
    querySelector(selector) {
      return buttons.get(selector.match(/"(.+)"/)[1]);
    },
    getBoundingClientRect() {
      return { left: 10, top: 20, width: 100, height: 100 };
    },
    addEventListener(type, listener) {
      events.set(type, listener);
    },
    removeEventListener(type, listener) {
      if (events.get(type) === listener) events.delete(type);
    }
  };
  const root = {
    querySelectorAll: () => [pad],
    addEventListener(type, listener) {
      rootEvents.set(type, listener);
    },
    removeEventListener(type, listener) {
      if (rootEvents.get(type) === listener) rootEvents.delete(type);
    }
  };
  const input = {
    isPressingUp: false,
    isPressingDown: false,
    isPressingLeft: false,
    isPressingRight: false
  };
  const unbind = bindDirectionalPads({ root, input });

  /* Keyboard holds up; tapping the pad left must not cancel it. */
  input.isPressingUp = true;
  events.get("pointerdown")({ clientX: 15, clientY: 70, pointerId: 7, preventDefault() {} });
  assert.equal(input.isPressingLeft, true);
  assert.equal(input.isPressingUp, true);

  /* A hidden tab releases the pad direction. */
  rootEvents.get("visibilitychange")({});
  assert.equal(input.isPressingLeft, false);
  assert.equal(input.isPressingUp, true, "keyboard-held direction survives a pad blur");

  events.get("pointerdown")({ clientX: 15, clientY: 70, pointerId: 8, preventDefault() {} });
  assert.equal(input.isPressingLeft, true);
  rootEvents.get("blur")({});
  assert.equal(input.isPressingLeft, false);
  unbind();
});

test("mobile shell locks viewport while controls are held", () => {
  const css = fs.readFileSync(stylePath, "utf8");
  assert.match(css, /html,\s*\nbody\s*\{[\s\S]*overflow: hidden;/);
  assert.match(css, /body\s*\{[\s\S]*position: fixed;/);
  assert.match(css, /\.shell\s*\{[\s\S]*height: 100dvh;/);
  assert.match(css, /\.shell\s*\{[\s\S]*overflow: hidden;/);
});

function patternedFrame(width, height, shift = 0) {
  const data = new Uint8ClampedArray(width * height * 4);
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const sourceY = y - shift;
      const dark = sourceY >= 16 && (((sourceY >> 3) + (x >> 3)) & 1);
      const value = dark ? 40 : 224;
      const index = ((y * width) + x) << 2;
      data[index] = value;
      data[index + 1] = value;
      data[index + 2] = value;
      data[index + 3] = 255;
    }
  }
  return data;
}

test("canvas renderer detects single-frame vertical tears", () => {
  const previous = patternedFrame(160, 144, 0);
  assert.equal(detectVerticalTearFrame(patternedFrame(160, 144, 1), previous, 160, 144), false);
  assert.equal(detectVerticalTearFrame(patternedFrame(160, 144, 8), previous, 160, 144), true);
});

test("canvas renderer keeps tear history independent of emulator frame buffers", () => {
  let putCount = 0;
  const context = {
    imageSmoothingEnabled: true,
    createImageData(width, height) {
      return { data: new Uint8ClampedArray(width * height * 4) };
    },
    putImageData() {
      putCount++;
    }
  };
  const screen = createCanvasScreen({
    width: 160,
    height: 144,
    getContext() {
      return context;
    }
  });
  const first = patternedFrame(160, 144, 0);
  screen.render({ data: first });
  first.fill(0);
  screen.render({ data: patternedFrame(160, 144, 8) });
  assert.equal(putCount, 1);
});

test("canvas renderer blends consecutive frames without changing cadence", () => {
  const rendered = [];
  const context = {
    imageSmoothingEnabled: true,
    createImageData(width, height) {
      return { data: new Uint8ClampedArray(width * height * 4) };
    },
    putImageData(imageData) {
      rendered.push(new Uint8ClampedArray(imageData.data));
    }
  };
  const screen = createCanvasScreen({
    width: 1,
    height: 1,
    getContext() {
      return context;
    }
  });
  const light = new Uint8ClampedArray([255, 255, 255, 255]);
  const dark = new Uint8ClampedArray([0, 0, 0, 255]);

  screen.render({ data: light });
  screen.render({ data: dark });

  assert.deepEqual(Array.from(rendered[0]), [248, 248, 240, 255]);
  assert.deepEqual(Array.from(rendered[1]), [136, 136, 131, 255]);
});
