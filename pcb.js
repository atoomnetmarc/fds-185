// Draws the circuit board behind the LED modules, after the photo in the repository.

export const TOP = 58; // Visible board above the LED modules
export const BOTTOM = 36; // Visible board below the LED modules
const STRIP = 20; // Copper strip along the modules
const HOLE_RADIUS = 11;

const SILKSCREEN = "#c9d8b4";
const TRACE = "#3a3315";

function drawCircle(context, x, y, radius, fill) {
  context.fillStyle = fill;
  context.beginPath();
  context.arc(x, y, radius, 0, 2 * Math.PI);
  context.fill();
}

function drawHole(context, x, y) {
  const ring = context.createLinearGradient(x - HOLE_RADIUS, y - HOLE_RADIUS, x + HOLE_RADIUS, y + HOLE_RADIUS);
  ring.addColorStop(0, "#f4f4f0");
  ring.addColorStop(0.5, "#8f918c");
  ring.addColorStop(1, "#deded8");
  drawCircle(context, x, y, HOLE_RADIUS + 1.5, "#0d3a0c");
  drawCircle(context, x, y, HOLE_RADIUS, ring);
  drawCircle(context, x, y, HOLE_RADIUS * 0.68, "#0c0b0b"); // The page behind the board
}

function drawVia(context, x, y) {
  drawCircle(context, x, y, 2.8, "#d5d3c4");
  drawCircle(context, x, y, 1.2, "#1c1a10");
}

function drawTrace(context, points) {
  context.strokeStyle = TRACE;
  context.lineWidth = 1.2;
  context.beginPath();
  points.forEach(([x, y]) => context.lineTo(x, y));
  context.stroke();
}

function drawText(context, text, x, y, size, color) {
  context.font = `${size}px monospace`;
  context.textBaseline = "middle";
  context.fillStyle = color;
  context.fillText(text, x, y);
}

/** @param {OffscreenCanvasRenderingContext2D} context canvas with the size of the modules plus TOP and BOTTOM */
export function drawBoard(context) {
  const { width, height } = context.canvas;
  const at = (fraction) => Math.round(fraction * width);
  const stripTop = TOP - STRIP;

  // Solder mask
  const mask = context.createLinearGradient(0, 0, width, 0);
  mask.addColorStop(0, "#2b701d");
  mask.addColorStop(0.45, "#37902a");
  mask.addColorStop(1, "#26651b");
  context.fillStyle = mask;
  context.fillRect(0, 0, width, height);
  context.fillStyle = "rgb(255 255 255 / 0.18)"; // Light on the edge
  context.fillRect(0, 0, width, 1.5);

  // Copper strip with traces and vias
  context.fillStyle = "#6e6226";
  context.fillRect(0, stripTop, width, STRIP);
  for (let i = 0; i < 3; i++) {
    const y = stripTop + 9 + i * 3;
    drawTrace(context, [[at(0.31) - i * 3, y], [at(0.53) - i * 3, y], [at(0.545) - i * 3, TOP]]);
  }
  for (let i = 0; i < 6; i++) drawVia(context, at(0.472 + i * 0.0135), stripTop + 5);
  for (const [x, y] of [[0.252, 2], [0.26, 8], [0.27, 13], [0.31, 9], [0.837, 2], [0.819, 8], [0.829, 13]]) {
    drawVia(context, at(x), stripTop + y);
  }
  drawVia(context, at(0.03), stripTop + 7);
  drawVia(context, at(0.975), stripTop + 6);

  // Silkscreen
  context.fillStyle = "#2a2410";
  context.fillRect(at(0.048), stripTop + 3, at(0.178), 13);
  drawText(context, "FDS185 REV.0.0 COMP-SIDE", at(0.051), stripTop + 10, 9.2, "#c2ab5e");
  drawText(context, "Yr2003Wk02", at(0.28), 20, 12, SILKSCREEN);
  drawText(context, "Hi", at(0.255), 19, 9, SILKSCREEN);
  context.strokeStyle = SILKSCREEN;
  context.lineWidth = 1;
  context.beginPath();
  context.arc(at(0.255) + 5.5, 19, 9, 0, 2 * Math.PI);
  context.stroke();

  for (const x of [0.068, 0.503, 0.938]) {
    drawHole(context, at(x), 18);
    drawHole(context, at(x), height - 18);
  }
}
