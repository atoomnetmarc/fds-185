// Reads the picture of the LED matrix from the emulated ESP32-S2.
//
// The firmware sends the picture with DMA: a chain of buffers with 16-bit words. Each word is one
// clock pulse for the shift registers. This reader follows the chain as the hardware does, so it
// needs no addresses from the firmware.

export const WIDTH = 48;
export const HEIGHT = 80;
const ROWS = 16;
const LEDS_PER_ROW = (WIDTH * HEIGHT) / ROWS;

// ESP32-S2: I2S_OUT_LINK_REG holds the low 20 bits of the address of the first descriptor
const I2S_OUT_LINK_REG = 0x3f40f030;
const LINK_ADDRESS_MASK = 0xfffff;
const LINK_ADDRESS_BASE = 0x3ff00000;
const DESCRIPTOR_SIZE = 12;
const MAX_DESCRIPTORS = 16;

// Same bits as include/hardware/MatrixDisplay.h
const BIT_DIN = 1 << 0;
const BIT_STROBE = 1 << 1;
const BIT_OE = 1 << 2; // Active low
const ROW_ADDRESS_SHIFT = 3;
const BIT_RSU3CS = 1 << 6;

const readWords = (emulator, address, count) =>
  new Uint32Array(emulator.read_memory(address, count * 4).slice().buffer);

/** Yields the 16-bit words of one full scan of the matrix. */
function* dmaWords(emulator) {
  const [link] = readWords(emulator, I2S_OUT_LINK_REG, 1);
  const first = link & LINK_ADDRESS_MASK;
  if (!first) return; // The firmware has not started the matrix

  let address = LINK_ADDRESS_BASE + first;
  for (let i = 0; i < MAX_DESCRIPTORS; i++) {
    const [control, buffer, next] = readWords(emulator, address, DESCRIPTOR_SIZE / 4);
    const length = (control >>> 12) & 0xfff;
    yield* new Uint16Array(emulator.read_memory(buffer, length).slice().buffer);
    address = next;
    if (address === LINK_ADDRESS_BASE + first) return;
  }
}

/** Returns one byte per LED, 1 is on, row by row from the top left. */
export function readMatrix(emulator) {
  const leds = new Uint8Array(WIDTH * HEIGHT);
  const shifted = new Uint8Array(LEDS_PER_ROW);
  let position = 0;
  let latched = false;

  for (const word of dmaWords(emulator)) {
    if (word & BIT_STROBE) {
      latched = true;
      position = 0;
    } else if (word & BIT_OE) {
      shifted[position++ % LEDS_PER_ROW] = word & BIT_DIN;
    } else if (latched) {
      latched = false;
      const row = (word & BIT_RSU3CS ? 7 : 15) - ((word >> ROW_ADDRESS_SHIFT) & 7);
      shifted.forEach((on, i) => {
        const x = WIDTH - 1 - (i % WIDTH);
        const y = HEIGHT - 1 - row - ROWS * Math.floor(i / WIDTH);
        leds[y * WIDTH + x] = on;
      });
    }
  }
  return leds;
}
