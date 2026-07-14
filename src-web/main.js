import { Gameboy } from "gameboy-emulator";
import { AUDIO_MUTED_KEY, ROM_URL, SAVE_KEY } from "./constants.js";
import { createAudioPreference, createCanvasScreen, createPocketPogoRunner } from "./emulator-runner.js";
import { bindInputControls } from "./input.js";
import { createSaveStore } from "./save-store.js";
import "./style.css";

const canvas = document.querySelector("#screen");
const status = document.querySelector("#status");
const soundButton = document.querySelector("#sound");
const reloadButton = document.querySelector("#reload");
const storage = (() => {
  try {
    return window.localStorage;
  } catch {
    return {
      getItem: () => null,
      setItem: () => {},
      removeItem: () => {}
    };
  }
})();

const runner = createPocketPogoRunner({
  GameboyCtor: Gameboy,
  romUrl: ROM_URL,
  saveStore: createSaveStore({ storage, key: SAVE_KEY }),
  screen: createCanvasScreen(canvas),
  controlsRoot: document,
  status,
  soundToggle: soundButton,
  audioPreference: createAudioPreference({ storage, key: AUDIO_MUTED_KEY }),
  bindControls: bindInputControls
});

reloadButton.addEventListener("click", () => window.location.reload());

runner.boot().catch((error) => {
  console.error(error);
  status.textContent = error.message;
});
