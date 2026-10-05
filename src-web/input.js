import { CONTROL_BINDINGS, KEYBOARD_BINDINGS } from "./constants.js";

function setInputState(input, bindings, control, pressed) {
  const prop = bindings[control];
  if (!prop) return false;
  input[prop] = pressed;
  return true;
}

function safelyCapturePointer(element, event) {
  if (event.pointerId == null || typeof element.setPointerCapture !== "function") return;
  try {
    element.setPointerCapture(event.pointerId);
  } catch {
    // Some synthetic/mobile test events are not eligible for pointer capture.
  }
}

function safelyReleasePointer(element, event) {
  if (event.pointerId == null || typeof element.releasePointerCapture !== "function") return;
  if (typeof element.hasPointerCapture === "function" && !element.hasPointerCapture(event.pointerId)) return;
  try {
    element.releasePointerCapture(event.pointerId);
  } catch {
    // Matching pointerup can arrive after capture was already cancelled.
  }
}

/* Game keys must not steal Enter/Space activation from focused buttons. */
function isInteractiveTarget(event) {
  const target = event.target;
  if (!target || typeof target.closest !== "function") return false;
  return Boolean(target.closest("button, input, select, textarea, a"));
}

export function bindVirtualButtons({ root = document, input, bindings = CONTROL_BINDINGS, onInputStart = () => {} }) {
  const unbind = [];
  const activeSources = new Map();

  const pointerKey = (event) => event.pointerId ?? "mouse";

  const setSourceState = (button, control, source, pressed) => {
    let sources = activeSources.get(control);
    if (!sources) {
      sources = new Map();
      activeSources.set(control, sources);
    }
    if (pressed) sources.set(source, button);
    else sources.delete(source);
    setInputState(input, bindings, control, sources.size > 0);
    let buttonActive = false;
    sources.forEach((sourceButton) => {
      if (sourceButton === button) buttonActive = true;
    });
    if (buttonActive) button.classList.add("active");
    else button.classList.remove("active");
    if (sources.size === 0) activeSources.delete(control);
  };

  const clearActiveSources = () => {
    activeSources.forEach((sources, control) => {
      sources.forEach((button) => button.classList.remove("active"));
      sources.clear();
      setInputState(input, bindings, control, false);
    });
    activeSources.clear();
  };

  root.querySelectorAll("[data-key]").forEach((button) => {
    if (typeof button.closest === "function" && button.closest("[data-dpad]")) return;

    const control = button.dataset.key;
    if (!bindings[control]) return;

    const press = (event) => {
      event.preventDefault();
      safelyCapturePointer(button, event);
      setSourceState(button, control, pointerKey(event), true);
      onInputStart();
    };
    const release = (event) => {
      event.preventDefault();
      safelyReleasePointer(button, event);
      setSourceState(button, control, pointerKey(event), false);
    };

    button.addEventListener("pointerdown", press);
    button.addEventListener("pointerup", release);
    button.addEventListener("pointercancel", release);
    button.addEventListener("pointerleave", release);
    button.addEventListener("lostpointercapture", release);

    unbind.push(() => {
      button.removeEventListener("pointerdown", press);
      button.removeEventListener("pointerup", release);
      button.removeEventListener("pointercancel", release);
      button.removeEventListener("pointerleave", release);
      button.removeEventListener("lostpointercapture", release);
    });
  });

  if (typeof root.addEventListener === "function") {
    root.addEventListener("blur", clearActiveSources);
    root.addEventListener("visibilitychange", clearActiveSources);
  }

  return () => {
    clearActiveSources();
    unbind.forEach((release) => release());
    if (typeof root.removeEventListener === "function") {
      root.removeEventListener("blur", clearActiveSources);
      root.removeEventListener("visibilitychange", clearActiveSources);
    }
  };
}

export function bindDirectionalPads({ root = document, input, bindings = CONTROL_BINDINGS, onInputStart = () => {} }) {
  const unbind = [];
  const directions = ["up", "down", "left", "right"];

  root.querySelectorAll("[data-dpad]").forEach((pad) => {
    let activeControl = null;
    let activePointerId = null;

    const buttons = new Map(directions.map((control) => [control, pad.querySelector(`[data-key="${control}"]`)]));
    const setActiveControl = (control) => {
      if (control === activeControl) return;
      /* Release only the direction this pad owns so a keyboard-held
       * direction is not cancelled by a D-pad tap. */
      if (activeControl) {
        setInputState(input, bindings, activeControl, false);
        buttons.get(activeControl)?.classList.remove("active");
      }
      setInputState(input, bindings, control, true);
      buttons.get(control)?.classList.toggle("active", true);
      activeControl = control;
    };
    const clearActiveControl = () => {
      if (activeControl) {
        setInputState(input, bindings, activeControl, false);
        buttons.get(activeControl)?.classList.remove("active");
      }
      activeControl = null;
    };
    const controlFromPointer = (event) => {
      const rect = pad.getBoundingClientRect();
      const x = event.clientX - rect.left - rect.width / 2;
      const y = event.clientY - rect.top - rect.height / 2;
      if (Math.abs(x) > Math.abs(y)) return x < 0 ? "left" : "right";
      if (Math.abs(y) > 0) return y < 0 ? "up" : "down";
      return activeControl;
    };
    const isActivePointer = (event) => activePointerId != null && (event.pointerId == null || event.pointerId === activePointerId);
    const press = (event) => {
      const control = controlFromPointer(event);
      if (!control) return;
      activePointerId = event.pointerId ?? 0;
      event.preventDefault();
      safelyCapturePointer(pad, event);
      setActiveControl(control);
      onInputStart();
    };
    const move = (event) => {
      if (!isActivePointer(event)) return;
      const control = controlFromPointer(event);
      if (!control) return;
      event.preventDefault();
      setActiveControl(control);
    };
    const release = (event) => {
      if (!isActivePointer(event)) return;
      event.preventDefault();
      safelyReleasePointer(pad, event);
      activePointerId = null;
      clearActiveControl();
    };

    pad.addEventListener("pointerdown", press);
    pad.addEventListener("pointermove", move);
    pad.addEventListener("pointerup", release);
    pad.addEventListener("pointercancel", release);
    pad.addEventListener("pointerleave", release);

    /* A hidden tab or a blurred window may never deliver the matching
     * pointerup, which would leave the direction stuck down. */
    const clear = () => {
      activePointerId = null;
      clearActiveControl();
    };
    if (typeof root.addEventListener === "function") {
      root.addEventListener("blur", clear);
      root.addEventListener("visibilitychange", clear);
    }

    unbind.push(() => {
      activePointerId = null;
      clearActiveControl();
      pad.removeEventListener("pointerdown", press);
      pad.removeEventListener("pointermove", move);
      pad.removeEventListener("pointerup", release);
      pad.removeEventListener("pointercancel", release);
      pad.removeEventListener("pointerleave", release);
      if (typeof root.removeEventListener === "function") {
        root.removeEventListener("blur", clear);
        root.removeEventListener("visibilitychange", clear);
      }
    });
  });

  return () => {
    unbind.forEach((release) => release());
  };
}

export function bindKeyboardControls({
  root = document,
  input,
  bindings = CONTROL_BINDINGS,
  keyboardBindings = KEYBOARD_BINDINGS,
  onInputStart = () => {}
}) {
  const activeCodes = new Map();
  const activeControls = new Map();

  const press = (event) => {
    if (isInteractiveTarget(event)) return;
    const keyId = event.code || event.key;
    const control = keyboardBindings[keyId];
    if (!control) return;
    event.preventDefault();
    if (activeCodes.has(keyId)) return;
    activeCodes.set(keyId, control);
    let codes = activeControls.get(control);
    if (!codes) {
      codes = new Set();
      activeControls.set(control, codes);
    }
    codes.add(keyId);
    setInputState(input, bindings, control, true);
    onInputStart();
  };

  const release = (event) => {
    if (isInteractiveTarget(event)) return;
    const keyId = event.code || event.key;
    const control = keyboardBindings[keyId];
    if (!control) return;
    event.preventDefault();
    if (!activeCodes.delete(keyId)) return;
    const codes = activeControls.get(control);
    codes?.delete(keyId);
    if (!codes || codes.size === 0) {
      activeControls.delete(control);
      setInputState(input, bindings, control, false);
    }
  };

  const clear = () => {
    activeCodes.clear();
    activeControls.clear();
    /* Release every mapped control, not just the ones this binder tracked:
     * the emulator's own keyboard manager writes the same input flags and
     * does not release them on blur. */
    Object.values(bindings).forEach((prop) => {
      input[prop] = false;
    });
  };

  root.addEventListener("keydown", press);
  root.addEventListener("keyup", release);
  root.addEventListener("blur", clear);
  root.addEventListener("visibilitychange", clear);

  return () => {
    clear();
    root.removeEventListener("keydown", press);
    root.removeEventListener("keyup", release);
    root.removeEventListener("blur", clear);
    root.removeEventListener("visibilitychange", clear);
  };
}

export function bindInputControls(options) {
  const unbindDpads = bindDirectionalPads(options);
  const unbindVirtual = bindVirtualButtons(options);
  const unbindKeyboard = bindKeyboardControls(options);

  return () => {
    unbindDpads();
    unbindVirtual();
    unbindKeyboard();
  };
}
