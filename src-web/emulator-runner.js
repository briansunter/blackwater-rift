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
  let bestShift = 0;
  let bestScore = 9;
  let steadyScore = 9;
  for (let shift = -8; shift <= 8; shift++) {
    const score = verticalShiftScore(current, previous, width, height, shift);
    if (score < bestScore) {
      bestScore = score;
      bestShift = shift;
    }
    if (shift >= -2 && shift <= 2 && score < steadyScore) steadyScore = score;
  }
  return Math.abs(bestShift) > 3 && bestScore < 0.35 && (steadyScore - bestScore) > 0.18;
}

export function createCanvasScreen(canvas) {
  const context = canvas.getContext("2d");
  const pocketFrame = context.createImageData(canvas.width, canvas.height);
  let previousFrame = null;
  let droppedLastFrame = false;
  const pocketPalette = [
    [248, 248, 240],
    [184, 184, 176],
    [104, 104, 96],
    [24, 24, 22]
  ];
  context.imageSmoothingEnabled = false;

  return {
    render(imageData) {
      const source = imageData.data;
      if (!droppedLastFrame && detectVerticalTearFrame(source, previousFrame, canvas.width, canvas.height)) {
        droppedLastFrame = true;
        return;
      }
      droppedLastFrame = false;
      const target = pocketFrame.data;
      for (let i = 0; i < source.length; i += 4) {
        const luma = (source[i] * 77 + source[i + 1] * 150 + source[i + 2] * 29) >> 8;
        const shade = luma > 218 ? 0 : luma > 146 ? 1 : luma > 72 ? 2 : 3;
        const color = pocketPalette[shade];
        target[i] = color[0];
        target[i + 1] = color[1];
        target[i + 2] = color[2];
        target[i + 3] = source[i + 3];
      }
      previousFrame = new Uint8ClampedArray(source);
      context.putImageData(pocketFrame, 0, 0);
    }
  };
}

export function createAudioPreference({ storage, key }) {
  let muted = storage.getItem(key) === "1";

  return {
    get muted() {
      return muted;
    },

    setMuted(value) {
      muted = Boolean(value);
      storage.setItem(key, muted ? "1" : "0");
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
    const toggle = () => setMuted(!isMuted());
    if (!soundToggle) return;
    if (unbindSoundToggle) unbindSoundToggle();
    renderSoundToggle();
    soundToggle.addEventListener("click", toggle);
    unbindSoundToggle = () => soundToggle.removeEventListener("click", toggle);
  }

  async function loadRom() {
    const response = await fetchRom(`${romUrl}?v=${now()}`);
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

      if (unbindControls) unbindControls();
      unbindControls = bindControls({ root: controlsRoot, input: gameboy.input, onInputStart: enableSound });

      gameboy.run();
      setStatus("Running");
      return gameboy;
    }
  };
}
