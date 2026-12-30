// Demo page: runs the emulated ESP32-S2 and shows the LED matrix and the serial console.

import { LedMatrix } from "./led-matrix.js";

const CONSOLE_LINES = 500;

const statusElement = document.getElementById("status");
const consoleElement = document.getElementById("console");
const commandForm = document.getElementById("command-form");
const commandInput = document.getElementById("command");
const restartButton = document.getElementById("restart");

function showError(text) {
  statusElement.textContent = `The demo stopped: ${text}`;
  statusElement.className = "error";
}

function showOutput(text) {
  consoleElement.textContent = (consoleElement.textContent + text).split("\n").slice(-CONSOLE_LINES).join("\n");
  consoleElement.scrollTop = consoleElement.scrollHeight;
}

async function start() {
  const matrix = new LedMatrix(document.getElementById("matrix"));
  const response = await fetch("firmware.bin");
  if (!response.ok) throw new Error(`cannot load the firmware (HTTP ${response.status})`);
  const firmware = await response.arrayBuffer();

  const worker = new Worker("emulator-worker.js", { type: "module" });
  worker.onmessage = ({ data }) => {
    if (data.error) showError(data.error);
    else if (data.leds) {
      statusElement.textContent = "Running";
      matrix.show(data.leds);
    }
    else showOutput(data.output);
  };
  worker.onerror = (event) => showError(event.message);
  worker.postMessage({ firmware }, [firmware]);

  const send = (command) => worker.postMessage({ input: `${command}\r` });
  commandForm.onsubmit = (event) => {
    event.preventDefault();
    send(commandInput.value);
    commandInput.value = "";
  };
  restartButton.onclick = () => send("clear"); // The firmware starts a new pattern on an empty matrix
  statusElement.textContent = "Starting...";
}

start().catch((error) => showError(error.message));
