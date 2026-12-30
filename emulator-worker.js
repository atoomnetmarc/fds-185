// Runs the ESP32-S2 emulator, so that the page stays responsive.
//
// Receives { firmware: ArrayBuffer } once, then { input: string } for serial input.
// Posts { output: string } for serial output, { leds: Uint8Array } for the LED matrix
// and { error: string } when the emulator stops.

import init, { WasmEmulator } from "./emulator/pkg/esp_emu.js";
import { CosimPump } from "./emulator/cosim.js";
import { readMatrix } from "./matrix-reader.js";

const FRAME_INTERVAL_MS = 50;
const BOOT_US = 3e6;
const NEW_PATTERN_US = 1.5e6;
const BATCH_INSTRUCTIONS = 20000;

let emulator;

const postError = (error) => postMessage({ error: String(error?.message ?? error) });

/** Returns a function that posts the state of the LEDs, at most once per frame interval. */
function matrixWatcher() {
  let nextFrame = 0;
  return () => {
    if (performance.now() < nextFrame) return;
    nextFrame = performance.now() + FRAME_INTERVAL_MS;
    postMessage({ leds: readMatrix(emulator) });
  };
}

const sendInput = (text) => emulator.uart_input(new TextEncoder().encode(text));

/** Runs the emulator at full speed until the given emulated time. */
function fastForward(untilUs) {
  while (emulator.emulated_us() < untilUs) emulator.run_batch(BATCH_INSTRUCTIONS);
}

/**
 * Skips the boot and starts a new pattern at a random moment. The random numbers of the emulator
 * depend only on the emulated time and the MAC address, so each visit would show the same patterns.
 */
function startRandomPattern() {
  const startUs = BOOT_US + Math.random() * 4e6;
  fastForward(startUs);
  sendInput("clear\r");
  fastForward(startUs + NEW_PATTERN_US);
}

async function run(firmware) {
  await init();
  emulator = new WasmEmulator("esp32s2");
  emulator.load_default_rom();
  emulator.set_console("usb-cdc");
  emulator.set_base_mac(Uint8Array.of(2, 0, 0, ...crypto.getRandomValues(new Uint8Array(3))));
  emulator.load_firmware(new Uint8Array(firmware));
  startRandomPattern();
  new CosimPump(emulator).start((output) => postMessage({ output }), postError, { onBatch: matrixWatcher() });
}

onmessage = ({ data }) => {
  if (data.firmware) run(data.firmware).catch(postError);
  else if (emulator) sendInput(data.input);
};
