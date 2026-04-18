const connectBtn = document.getElementById("connectBtn");
const disconnectBtn = document.getElementById("disconnectBtn");
const statusChip = document.getElementById("connectionStatus");
const stateValue = document.getElementById("stateValue");
const vocValue = document.getElementById("vocValue");
const lockValue = document.getElementById("lockValue");
const timeValue = document.getElementById("timeValue");
const freqValue = document.getElementById("freqValue");
const ampValue = document.getElementById("ampValue");
const confidenceValue = document.getElementById("confidenceValue");
const sourceValue = document.getElementById("sourceValue");
const logs = document.getElementById("logs");

let port;
let reader;
let keepReading = false;

function setStatus(text, alert = false) {
  const dotClass = alert ? "dot alert" : "dot";
  statusChip.innerHTML = `<span class="${dotClass}"></span>${text}`;
}

function logLine(line) {
  const p = document.createElement("p");
  p.className = "log-line";
  p.textContent = line;
  logs.prepend(p);
  while (logs.childElementCount > 250) {
    logs.removeChild(logs.lastChild);
  }
}

function updateCards(data) {
  stateValue.textContent = data.state ?? "-";
  vocValue.textContent = data.voc === true ? "ALERT" : "OK";
  lockValue.textContent = data.locked === true ? "LOCKED" : "UNLOCKED";
  timeValue.textContent = new Date().toLocaleTimeString();
  freqValue.textContent = Number.isFinite(data.freq) ? data.freq.toFixed(1) : "-";
  ampValue.textContent = Number.isFinite(data.amp) ? data.amp.toFixed(1) : "-";
  confidenceValue.textContent = Number.isFinite(data.confidence) ? `${(data.confidence * 100).toFixed(0)}%` : "-";
  sourceValue.textContent = data.source ?? "-";

  if (data.voc === true || data.state === "PRYING") {
    setStatus("Connected - Active Alert", true);
  } else {
    setStatus("Connected");
  }
}

async function readLoop() {
  const decoder = new TextDecoder();
  let chunkBuffer = "";

  while (keepReading && reader) {
    const { value, done } = await reader.read();
    if (done) {
      break;
    }

    chunkBuffer += decoder.decode(value, { stream: true });
    const lines = chunkBuffer.split("\n");
    chunkBuffer = lines.pop() || "";

    for (const rawLine of lines) {
      const line = rawLine.trim();
      if (!line) {
        continue;
      }

      try {
        const parsed = JSON.parse(line);
        updateCards(parsed);
        logLine(`[JSON] ${line}`);
      } catch {
        logLine(line);
      }
    }
  }
}

connectBtn.addEventListener("click", async () => {
  if (!("serial" in navigator)) {
    alert("Web Serial is not supported in this browser. Use Chromium-based browser.");
    return;
  }

  try {
    port = await navigator.serial.requestPort();
    await port.open({ baudRate: 115200 });

    keepReading = true;
    reader = port.readable.getReader();
    setStatus("Connected");
    logLine("Connected to serial port at 115200 baud.");

    readLoop().catch((err) => {
      logLine(`Read error: ${err.message}`);
      setStatus("Connection Error", true);
    });
  } catch (err) {
    logLine(`Connect failed: ${err.message}`);
    setStatus("Disconnected", true);
  }
});

disconnectBtn.addEventListener("click", async () => {
  keepReading = false;

  try {
    if (reader) {
      await reader.cancel();
      reader.releaseLock();
      reader = null;
    }

    if (port) {
      await port.close();
      port = null;
    }
  } catch (err) {
    logLine(`Disconnect error: ${err.message}`);
  }

  setStatus("Disconnected");
  logLine("Disconnected from serial port.");
});
