function shadeAt(data, index) {
  return (data[index] * 77 + data[index + 1] * 150 + data[index + 2] * 29) >> 14;
}

function verticalShiftScore(current, previous, width, height, shift) {
  let total = 0;
  let samples = 0;
  for (let y = 24; y < height - 8; y += 5) {
    const py = y - shift;
    if (py < 16 || py >= height) continue;
    for (let x = 8; x < width - 8; x += 7) {
      const here = ((y * width) + x) << 2;
      const there = ((py * width) + x) << 2;
      total += Math.abs(shadeAt(current, here) - shadeAt(previous, there));
      samples++;
    }
  }
  return samples ? total / samples : 9;
}

export function detectVerticalTearFrame(current, previous, width, height) {
  if (!current || !previous) return false;
  // Scores are nonnegative. A close stationary match rules out the required
  // 0.30 improvement immediately, including on static menus and HUD frames.
  const stationary = verticalShiftScore(current, previous, width, height, 0);
  if (stationary <= 0.30) return false;
  let bestShift = 0;
  let bestScore = 9;
  let steadyScore = 9;
  for (let shift = -8; shift <= 8; shift++) {
    const score = shift === 0 ? stationary : verticalShiftScore(current, previous, width, height, shift);
    if (score < bestScore) {
      bestScore = score;
      bestShift = shift;
    }
    if (shift >= -2 && shift <= 2 && score < steadyScore) steadyScore = score;
  }
  return Math.abs(bestShift) > 6 && bestScore < 0.35 && (steadyScore - bestScore) > 0.30;
}

function packRgba(r, g, b) {
  return ((255 << 24) | (b << 16) | (g << 8) | r) >>> 0;
}

/* Replaced by Vite at build time so every deploy busts the ROM cache once,
 * while repeat visits within a deploy keep serving from HTTP cache. */
const ROM_VERSION = typeof __ROM_VERSION__ === "string" ? __ROM_VERSION__ : null;

export function createCanvasScreen(canvas) {
  const context = canvas.getContext("2d");
  const pocketFrame = context.createImageData(canvas.width, canvas.height);
  const targetView = new Uint32Array(pocketFrame.data.buffer);
  let previousFrame = null;
  let droppedLastFrame = false;
  let sourceView = null;
  let sourceViewBuffer = null;
  const pocketPalette32 = new Uint32Array([
    packRgba(248, 248, 240),
    packRgba(184, 184, 176),
    packRgba(104, 104, 96),
    packRgba(24, 24, 22)
  ]);
  const blendedPalette32 = new Uint32Array(16);
  const previousShades = new Uint8Array(targetView.length);
  let hasPreviousFrame = false;
  for (let previousShade = 0; previousShade < 4; previousShade++) {
    const previous = pocketPalette32[previousShade];
    for (let shade = 0; shade < 4; shade++) {
      const current = pocketPalette32[shade];
      blendedPalette32[(previousShade << 2) | shade] = packRgba(
        ((previous & 0xff) + (current & 0xff)) >> 1,
        (((previous >>> 8) & 0xff) + ((current >>> 8) & 0xff)) >> 1,
        (((previous >>> 16) & 0xff) + ((current >>> 16) & 0xff)) >> 1
      );
    }
  }
  context.imageSmoothingEnabled = false;

  return {
    render(imageData) {
      const source = imageData.data;
      if (!droppedLastFrame && detectVerticalTearFrame(source, previousFrame, canvas.width, canvas.height)) {
        droppedLastFrame = true;
        return;
      }
      droppedLastFrame = false;
      if (sourceViewBuffer !== source.buffer || !sourceView || sourceView.byteOffset !== source.byteOffset || sourceView.length !== (source.length >>> 2)) {
        sourceView = new Uint32Array(source.buffer, source.byteOffset, source.length >>> 2);
        sourceViewBuffer = source.buffer;
      }
      const len = sourceView.length;
      for (let i = 0; i < len; i++) {
        const px = sourceView[i];
        const r = px & 0xff;
        const g = (px >>> 8) & 0xff;
        const b = (px >>> 16) & 0xff;
        const luma = (r * 77 + g * 150 + b * 29) >>> 8;
        const shade = luma > 218 ? 0 : luma > 146 ? 1 : luma > 72 ? 2 : 3;
        targetView[i] = hasPreviousFrame
          ? blendedPalette32[(previousShades[i] << 2) | shade]
          : pocketPalette32[shade];
        previousShades[i] = shade;
      }
      if (!previousFrame || previousFrame.length !== source.length) {
        previousFrame = new Uint8ClampedArray(source.length);
      }
      previousFrame.set(source);
      hasPreviousFrame = true;
      context.putImageData(pocketFrame, 0, 0);
    }
  };
}

export function createAudioPreference({ storage, key }) {
  let stored = null;
  try {
    stored = storage.getItem(key);
  } catch {
    // Private browsing and embedded webviews can deny storage access.
  }
  let muted = stored === null || stored === "1";

  return {
    get muted() {
      return muted;
    },

    setMuted(value) {
      muted = Boolean(value);
      try {
        storage.setItem(key, muted ? "1" : "0");
      } catch {
        // Audio preference remains valid for this page even if persistence fails.
      }
    }
  };
}

export function createPocketPogoRunner({
  GameboyCtor,
  romUrl,
  saveStore,
  screen,
  controlsRoot,
  status,
  soundToggle = null,
  audioPreference = null,
  bindControls,
  fetchRom = globalThis.fetch,
  now = Date.now
}) {
  let gameboy = null;
  let unbindControls = null;
  let unbindSoundToggle = null;
  let unbindLifecycle = null;
  let soundEnabled = false;
  let muted = Boolean(audioPreference?.muted);

  function setStatus(message) {
    status.textContent = message;
  }

  function isMuted() {
    return audioPreference ? Boolean(audioPreference.muted) : muted;
  }

  function renderSoundToggle() {
    const isAudioMuted = isMuted();
    if (!soundToggle) return;
    soundToggle.textContent = isAudioMuted ? "MUTE" : "SOUND";
    soundToggle.setAttribute("aria-label", isAudioMuted ? "Enable sound" : "Mute sound");
    soundToggle.setAttribute("aria-pressed", isAudioMuted ? "false" : "true");
    soundToggle.classList.toggle("muted", isAudioMuted);
  }

  function disableSound() {
    if (typeof gameboy?.apu?.disableSound === "function") gameboy.apu.disableSound();
    soundEnabled = false;
  }

  function enableSound() {
    if (isMuted()) return;
    if (soundEnabled) return;
    if (typeof gameboy?.apu?.enableSound !== "function") return;
    gameboy.apu.enableSound();
    soundEnabled = true;
  }

  function setMuted(value) {
    muted = Boolean(value);
    if (audioPreference) audioPreference.setMuted(muted);
    renderSoundToggle();
    if (muted) disableSound();
    else enableSound();
  }

  function bindSoundToggle() {
    const toggle = (event) => {
      /* Mouse activation leaves focus on the button, which would make the
       * next Enter press re-toggle it instead of pausing the game. */
      if (!event || event.detail > 0) soundToggle?.blur?.();
      setMuted(!isMuted());
    };
    if (!soundToggle) return;
    if (unbindSoundToggle) unbindSoundToggle();
    renderSoundToggle();
    soundToggle.addEventListener("click", toggle);
    unbindSoundToggle = () => soundToggle.removeEventListener("click", toggle);
  }

  /* Cartridge-write notifications are debounced inside the emulator, so flush
   * the live SRAM buffer directly when the page goes away. */
  function bindLifecycle() {
    if (unbindLifecycle) unbindLifecycle();
    unbindLifecycle = null;
    if (typeof window === "undefined" || typeof window.addEventListener !== "function") return;
    const flush = () => saveStore.persist(gameboy);
    const onVisibility = () => {
      if (typeof document !== "undefined" && document.visibilityState === "hidden") flush();
    };
    window.addEventListener("pagehide", flush);
    if (typeof document !== "undefined" && typeof document.addEventListener === "function") {
      document.addEventListener("visibilitychange", onVisibility);
    }
    unbindLifecycle = () => {
      window.removeEventListener("pagehide", flush);
      if (typeof document !== "undefined" && typeof document.removeEventListener === "function") {
        document.removeEventListener("visibilitychange", onVisibility);
      }
    };
  }

  async function loadRom() {
    const version = ROM_VERSION ?? String(now());
    const response = await fetchRom(`${romUrl}?v=${version}`);
    if (!response.ok) throw new Error(`ROM fetch failed: ${response.status}`);
    return response.arrayBuffer();
  }

  return {
    get instance() {
      return gameboy;
    },

    async boot() {
      setStatus("Loading ROM...");
      bindSoundToggle();
      const rom = await loadRom();

      gameboy = new GameboyCtor();
      soundEnabled = false;
      gameboy.loadGame(rom);
      saveStore.restore(gameboy);

      gameboy.onFrameFinished((imageData) => screen.render(imageData));
      saveStore.bind(gameboy);
      bindLifecycle();

      if (unbindControls) unbindControls();
      unbindControls = bindControls({ root: controlsRoot, input: gameboy.input, onInputStart: enableSound });

      gameboy.run();
      setStatus("Running");
      return gameboy;
    }
  };
}
