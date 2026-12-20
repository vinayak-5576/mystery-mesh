/* Local offline bell chime and investigation audio controller. */
import { appState, saveSettings } from "./state.js?v=5d";

const regularAudio = new Audio("assets/audio/chime-regular.wav");
const thirteenthAudio = new Audio("assets/audio/chime-thirteenth.wav");
regularAudio.volume = 0.55;
thirteenthAudio.volume = 0.65;

let audioCtx = null;

function getAudioContext() {
  if (!audioCtx && (window.AudioContext || window.webkitAudioContext)) {
    const Ctor = window.AudioContext || window.webkitAudioContext;
    audioCtx = new Ctor();
  }
  return audioCtx;
}

export function playRegularChime() {
  if (!appState.settings.soundEnabled) {
    return;
  }
  try {
    regularAudio.currentTime = 0;
    const p = regularAudio.play();
    if (p && typeof p.catch === "function") {
      p.catch(() => {});
    }
  } catch (_) {
    /* Autoplay blocked before user gesture */
  }
}

export function playThirteenthChime() {
  if (!appState.settings.soundEnabled) {
    return;
  }
  try {
    thirteenthAudio.currentTime = 0;
    const p = thirteenthAudio.play();
    if (p && typeof p.catch === "function") {
      p.catch(() => {});
    }
  } catch (_) {
    /* Autoplay blocked before user gesture */
  }
}

export function playDiscoveryTone() {
  if (!appState.settings.soundEnabled) {
    return;
  }
  try {
    const ctx = getAudioContext();
    if (!ctx) {
      playRegularChime();
      return;
    }
    const now = ctx.currentTime;
    const osc = ctx.createOscillator();
    const gain = ctx.createGain();
    osc.type = "sine";
    osc.frequency.setValueAtTime(523.25, now);
    osc.frequency.exponentialRampToValueAtTime(659.25, now + 0.14);
    gain.gain.setValueAtTime(0.08, now);
    gain.gain.exponentialRampToValueAtTime(0.001, now + 0.35);
    osc.connect(gain);
    gain.connect(ctx.destination);
    osc.start(now);
    osc.stop(now + 0.36);
  } catch (_) {
    /* Ignore WebAudio restrictions */
  }
}

export function playContradictionTone() {
  if (!appState.settings.soundEnabled) {
    return;
  }
  try {
    thirteenthAudio.currentTime = 0;
    const p = thirteenthAudio.play();
    if (p && typeof p.catch === "function") {
      p.catch(() => {});
    }
  } catch (_) {}
}

export function stopAllAudio() {
  [regularAudio, thirteenthAudio].forEach((el) => {
    try {
      el.pause();
      el.currentTime = 0;
    } catch (_) {}
  });
}

export function toggleSound() {
  appState.settings.soundEnabled = !appState.settings.soundEnabled;
  if (!appState.settings.soundEnabled) {
    stopAllAudio();
  }
  saveSettings();
  return appState.settings.soundEnabled;
}
