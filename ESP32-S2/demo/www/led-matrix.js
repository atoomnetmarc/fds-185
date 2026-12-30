// Draws the LED matrix on a canvas.

import { HEIGHT, WIDTH } from "./matrix-reader.js";
import { BOTTOM, drawBoard, TOP } from "./pcb.js";

const PITCH = 16; // Pixels between two LEDs
const MODULE = 8; // LEDs per side of one LED module
const LED_RADIUS = 6;
const GLOW_RADIUS = 16;

function drawDot(context, x, y, radius, fill) {
  context.fillStyle = fill;
  context.beginPath();
  context.arc(x, y, radius, 0, 2 * Math.PI);
  context.fill();
}

/** The board and the LED modules with all LEDs off. */
function drawPanel(width, height) {
  const panel = new OffscreenCanvas(width, height);
  const context = panel.getContext("2d");
  drawBoard(context);

  const size = MODULE * PITCH;
  for (let y = TOP; y < height - BOTTOM; y += size) {
    for (let x = 0; x < width; x += size) {
      context.fillStyle = "#3d3936"; // The edge of the module
      context.fillRect(x, y, size, size);
      context.fillStyle = "#15110f";
      context.fillRect(x + 0.75, y + 0.75, size - 1.5, size - 1.5);
    }
  }
  for (let y = 0; y < HEIGHT; y++) {
    for (let x = 0; x < WIDTH; x++) {
      drawDot(context, (x + 0.5) * PITCH, TOP + (y + 0.5) * PITCH, LED_RADIUS, "#8d8773");
    }
  }
  return panel;
}

/** One LED that is on, with its glow. */
function drawLed() {
  const led = new OffscreenCanvas(2 * GLOW_RADIUS, 2 * GLOW_RADIUS);
  const context = led.getContext("2d");
  const glow = context.createRadialGradient(GLOW_RADIUS, GLOW_RADIUS, 0, GLOW_RADIUS, GLOW_RADIUS, GLOW_RADIUS);
  glow.addColorStop(0.3, "rgb(255 90 10 / 0.8)");
  glow.addColorStop(1, "rgb(255 60 0 / 0)");
  drawDot(context, GLOW_RADIUS, GLOW_RADIUS, GLOW_RADIUS, glow);
  drawDot(context, GLOW_RADIUS, GLOW_RADIUS, LED_RADIUS, "#ff9a4a");
  drawDot(context, GLOW_RADIUS, GLOW_RADIUS, LED_RADIUS * 0.7, "#fff0d8");
  return led;
}

export class LedMatrix {
  /** @param {HTMLCanvasElement} canvas */
  constructor(canvas) {
    canvas.width = WIDTH * PITCH;
    canvas.height = TOP + HEIGHT * PITCH + BOTTOM;
    this.context = canvas.getContext("2d");
    this.panel = drawPanel(canvas.width, canvas.height);
    this.led = drawLed();
    this.context.drawImage(this.panel, 0, 0);
  }

  /** @param {Uint8Array} leds one byte per LED, 1 is on, row by row from the top left */
  show(leds) {
    const { canvas } = this.context;
    this.context.clearRect(0, 0, canvas.width, canvas.height);
    this.context.drawImage(this.panel, 0, 0);
    leds.forEach((on, i) => {
      if (!on) return;
      const x = ((i % WIDTH) + 0.5) * PITCH - GLOW_RADIUS;
      const y = TOP + (Math.floor(i / WIDTH) + 0.5) * PITCH - GLOW_RADIUS;
      this.context.drawImage(this.led, x, y);
    });
  }
}
