#pragma once

#include <Arduino.h>

namespace calib {

// Calibration page is kept in PROGMEM to reduce RAM use on ESP32-CAM.
static const char CALIB_PAGE_HTML[] PROGMEM = R"HTML(
<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width,initial-scale=1,user-scalable=no">
  <title>ESP32-CAM Calibration</title>
  <style>
    :root {
      --bg: #0e1014;
      --panel: #1a1f28;
      --accent: #3ea6ff;
      --text: #e7ecf3;
      --muted: #9aa8bb;
      --good: #4fd17e;
      --bad: #ff6d6d;
    }
    * { box-sizing: border-box; }
    body {
      margin: 0;
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", sans-serif;
      background: radial-gradient(circle at top, #182031, var(--bg) 45%);
      color: var(--text);
      min-height: 100vh;
      padding: 14px;
    }
    main { max-width: 980px; margin: 0 auto; }
    h1 {
      margin: 0 0 8px 0;
      font-size: 20px;
      font-weight: 700;
      letter-spacing: 0.3px;
    }
    .hint {
      color: var(--muted);
      margin: 0 0 12px 0;
      font-size: 14px;
    }
    #stage {
      position: relative;
      display: inline-block;
      width: min(94vw, 920px);
      border-radius: 12px;
      overflow: hidden;
      border: 1px solid #31425f;
      background: #05070b;
      touch-action: none;
    }
    #cam {
      width: 100%;
      height: auto;
      display: block;
      user-select: none;
      -webkit-user-drag: none;
      touch-action: none;
    }
    #overlay {
      position: absolute;
      inset: 0;
      width: 100%;
      height: 100%;
      touch-action: none;
      overflow: visible;
    }
    #poly {
      fill: rgba(62, 166, 255, 0.2);
      stroke: #65c2ff;
      stroke-width: 0.006;
    }
    .handle-hit {
      fill: rgba(62, 166, 255, 0.001);
      cursor: grab;
      touch-action: none;
    }
    .handle-dot {
      fill: #fff;
      stroke: #1e90ff;
      stroke-width: 0.01;
      pointer-events: none;
    }
    .handle-hit:active { cursor: grabbing; }
    .tag {
      fill: #fff;
      font-size: 0.05px;
      font-weight: 700;
      paint-order: stroke;
      stroke: #16243d;
      stroke-width: 0.008;
      user-select: none;
      pointer-events: none;
    }
    .panel {
      margin-top: 12px;
      background: linear-gradient(160deg, var(--panel), #12161e);
      border: 1px solid #2a3447;
      border-radius: 10px;
      padding: 12px;
    }
    .row {
      display: flex;
      gap: 8px;
      flex-wrap: wrap;
      align-items: center;
    }
    button {
      border: 1px solid #3a4a63;
      background: #233148;
      color: #e9f1ff;
      border-radius: 8px;
      padding: 8px 12px;
      font-size: 14px;
      font-weight: 600;
      min-height: 36px;
      cursor: pointer;
    }
    button:active { transform: translateY(1px); }
    #status {
      margin-left: 6px;
      font-size: 13px;
      color: var(--muted);
      min-height: 18px;
    }
    #status.ok { color: var(--good); }
    #status.err { color: var(--bad); }
    #coords {
      margin: 10px 0 0 0;
      color: #d4deec;
      font-size: 13px;
      line-height: 1.4;
      white-space: pre;
      overflow: auto;
    }
  </style>
</head>
<body>
<main>
  <h1>TV Corner Calibration</h1>
  <p class="hint">Drag TL, TR, BR, BL to TV corners. Values are normalized 0..1 and persisted in NVS.</p>

  <div id="stage">
    <img id="cam" src="/jpg?t=0" alt="Camera snapshot">
    <svg id="overlay" viewBox="0 0 1 1" preserveAspectRatio="none">
      <polygon id="poly" points="0,0 1,0 1,1 0,1"></polygon>
      <circle class="handle-hit" data-key="tl" cx="0" cy="0" r="0.05"></circle>
      <circle class="handle-dot" data-key="tl" cx="0" cy="0" r="0.018"></circle>
      <text class="tag" data-key="tl">TL</text>
      <circle class="handle-hit" data-key="tr" cx="1" cy="0" r="0.05"></circle>
      <circle class="handle-dot" data-key="tr" cx="1" cy="0" r="0.018"></circle>
      <text class="tag" data-key="tr">TR</text>
      <circle class="handle-hit" data-key="br" cx="1" cy="1" r="0.05"></circle>
      <circle class="handle-dot" data-key="br" cx="1" cy="1" r="0.018"></circle>
      <text class="tag" data-key="br">BR</text>
      <circle class="handle-hit" data-key="bl" cx="0" cy="1" r="0.05"></circle>
      <circle class="handle-dot" data-key="bl" cx="0" cy="1" r="0.018"></circle>
      <text class="tag" data-key="bl">BL</text>
    </svg>
  </div>

  <section class="panel">
    <div class="row">
      <button id="btnLoad" type="button">Load</button>
      <button id="btnSave" type="button">Save</button>
      <button id="btnReset" type="button">Reset to defaults</button>
      <span id="status"></span>
    </div>
    <pre id="coords"></pre>
  </section>
</main>

<script>
(() => {
  const corners = {
    tl: {x: 0, y: 0},
    tr: {x: 1, y: 0},
    br: {x: 1, y: 1},
    bl: {x: 0, y: 1}
  };
  const order = ["tl", "tr", "br", "bl"];
  const labels = {tl: "TL", tr: "TR", br: "BR", bl: "BL"};
  const frame = {w: 640, h: 480};
  const SNAPSHOT_MS = 350;
  const HANDLE_UI_MARGIN = 0.03;
  const PICK_RADIUS_PX = 56;

  const img = document.getElementById("cam");
  const overlay = document.getElementById("overlay");
  const polygon = document.getElementById("poly");
  const statusEl = document.getElementById("status");
  const coordsEl = document.getElementById("coords");
  const loadBtn = document.getElementById("btnLoad");
  const saveBtn = document.getElementById("btnSave");
  const resetBtn = document.getElementById("btnReset");

  const handleHits = {};
  const handleDots = {};
  const tags = {};
  for (const key of order) {
    handleHits[key] = overlay.querySelector(`.handle-hit[data-key="${key}"]`);
    handleDots[key] = overlay.querySelector(`.handle-dot[data-key="${key}"]`);
    tags[key] = overlay.querySelector(`.tag[data-key="${key}"]`);
  }

  let activeKey = null;
  let activePointerId = -1;

  function clamp01(value) {
    if (!Number.isFinite(value)) return 0;
    return Math.max(0, Math.min(1, value));
  }

  function clampRange(value, min, max) {
    return Math.max(min, Math.min(max, value));
  }

  // Keep visible handles slightly inside the frame while preserving real corner values.
  function displayPoint(point) {
    return {
      x: clampRange(point.x, HANDLE_UI_MARGIN, 1 - HANDLE_UI_MARGIN),
      y: clampRange(point.y, HANDLE_UI_MARGIN, 1 - HANDLE_UI_MARGIN)
    };
  }

  function setStatus(text, isError = false) {
    statusEl.textContent = text;
    statusEl.className = isError ? "err" : "ok";
  }

  function toPixels(nx, ny) {
    const x = Math.round(clamp01(nx) * Math.max(1, frame.w - 1));
    const y = Math.round(clamp01(ny) * Math.max(1, frame.h - 1));
    return {x, y};
  }

  function renderCoords() {
    const lines = [`frame: ${frame.w} x ${frame.h}`];
    for (const key of order) {
      const p = corners[key];
      const px = toPixels(p.x, p.y);
      lines.push(
        `${labels[key]}: n=(${p.x.toFixed(4)}, ${p.y.toFixed(4)}) px=(${px.x}, ${px.y})`
      );
    }
    coordsEl.textContent = lines.join("\n");
  }

  function renderOverlay() {
    polygon.setAttribute(
      "points",
      order.map((key) => `${corners[key].x},${corners[key].y}`).join(" ")
    );

    for (const key of order) {
      const p = displayPoint(corners[key]);
      handleHits[key].setAttribute("cx", p.x);
      handleHits[key].setAttribute("cy", p.y);
      handleDots[key].setAttribute("cx", p.x);
      handleDots[key].setAttribute("cy", p.y);

      const labelX = p.x > 0.86 ? p.x - 0.07 : p.x + 0.02;
      const labelY = p.y < 0.14 ? p.y + 0.05 : p.y - 0.02;
      tags[key].setAttribute("x", clamp01(labelX));
      tags[key].setAttribute("y", clamp01(labelY));
    }
    renderCoords();
  }

  function normalizePointer(clientX, clientY) {
    const rect = img.getBoundingClientRect();
    if (!rect.width || !rect.height) return null;
    return {
      x: clamp01((clientX - rect.left) / rect.width),
      y: clamp01((clientY - rect.top) / rect.height)
    };
  }

  function updatePointFromEvent(event) {
    if (!activeKey) return;
    const p = normalizePointer(event.clientX, event.clientY);
    if (!p) return;
    corners[activeKey].x = p.x;
    corners[activeKey].y = p.y;
    renderOverlay();
  }

  function onHandlePointerDown(event) {
    const key = event.target && event.target.dataset ? event.target.dataset.key : "";
    if (!key || !corners[key]) return;
    activeKey = key;
    activePointerId = event.pointerId;
    if (event.target && event.target.setPointerCapture) {
      event.target.setPointerCapture(event.pointerId);
    }
    updatePointFromEvent(event);
    event.preventDefault();
  }

  function nearestCornerKey(clientX, clientY) {
    const p = normalizePointer(clientX, clientY);
    if (!p) return null;
    const rect = img.getBoundingClientRect();

    let bestKey = null;
    let bestDist2 = Number.POSITIVE_INFINITY;
    for (const key of order) {
      const d = displayPoint(corners[key]);
      const dx = (p.x - d.x) * rect.width;
      const dy = (p.y - d.y) * rect.height;
      const dist2 = dx * dx + dy * dy;
      if (dist2 < bestDist2) {
        bestDist2 = dist2;
        bestKey = key;
      }
    }

    if (bestDist2 <= PICK_RADIUS_PX * PICK_RADIUS_PX) {
      return bestKey;
    }
    return null;
  }

  function onOverlayPointerDown(event) {
    if (event.target && event.target.dataset && event.target.dataset.key) return;
    const key = nearestCornerKey(event.clientX, event.clientY);
    if (!key) return;
    activeKey = key;
    activePointerId = event.pointerId;
    if (overlay.setPointerCapture) {
      overlay.setPointerCapture(event.pointerId);
    }
    updatePointFromEvent(event);
    event.preventDefault();
  }

  function onPointerMove(event) {
    if (!activeKey || event.pointerId !== activePointerId) return;
    updatePointFromEvent(event);
    event.preventDefault();
  }

  function onPointerUp(event) {
    if (event.pointerId !== activePointerId) return;
    activeKey = null;
    activePointerId = -1;
  }

  async function requestJson(url, options = {}) {
    const response = await fetch(url, options);
    if (!response.ok) {
      const text = await response.text();
      throw new Error(text || `HTTP ${response.status}`);
    }
    const contentType = response.headers.get("content-type") || "";
    if (contentType.includes("application/json")) {
      return response.json();
    }
    return null;
  }

  function applyState(data) {
    frame.w = Number(data.frame_w) > 0 ? Number(data.frame_w) : frame.w;
    frame.h = Number(data.frame_h) > 0 ? Number(data.frame_h) : frame.h;

    const src = data.corners || {};
    for (const key of order) {
      if (!src[key]) continue;
      corners[key].x = clamp01(Number(src[key].x));
      corners[key].y = clamp01(Number(src[key].y));
    }
    renderOverlay();
  }

  async function loadState() {
    setStatus("Loading...");
    const state = await requestJson("/calib/state", {cache: "no-store"});
    applyState(state);
    setStatus("Loaded");
  }

  async function saveState() {
    setStatus("Saving...");
    const payload = {
      corners: {
        tl: {x: corners.tl.x, y: corners.tl.y},
        tr: {x: corners.tr.x, y: corners.tr.y},
        br: {x: corners.br.x, y: corners.br.y},
        bl: {x: corners.bl.x, y: corners.bl.y}
      }
    };

    const state = await requestJson("/calib/state", {
      method: "POST",
      headers: {"Content-Type": "application/json"},
      body: JSON.stringify(payload)
    });
    if (state) applyState(state);
    setStatus("Saved OK");
  }

  async function resetState() {
    setStatus("Resetting...");
    const state = await requestJson("/calib/reset", {method: "POST"});
    if (state) applyState(state);
    setStatus("Reset OK");
  }

  function refreshSnapshot() {
    img.src = `/jpg?t=${Date.now()}`;
  }

  for (const key of order) {
    handleHits[key].addEventListener("pointerdown", onHandlePointerDown, {passive: false});
  }
  overlay.addEventListener("pointerdown", onOverlayPointerDown, {passive: false});
  window.addEventListener("pointermove", onPointerMove, {passive: false});
  window.addEventListener("pointerup", onPointerUp);
  window.addEventListener("pointercancel", onPointerUp);
  window.addEventListener("resize", renderOverlay);
  img.addEventListener("load", renderOverlay);

  loadBtn.addEventListener("click", async () => {
    try {
      await loadState();
    } catch (error) {
      setStatus(`Load error: ${error.message}`, true);
    }
  });

  saveBtn.addEventListener("click", async () => {
    try {
      await saveState();
    } catch (error) {
      setStatus(`Save error: ${error.message}`, true);
    }
  });

  resetBtn.addEventListener("click", async () => {
    try {
      await resetState();
    } catch (error) {
      setStatus(`Reset error: ${error.message}`, true);
    }
  });

  setInterval(refreshSnapshot, SNAPSHOT_MS);
  renderOverlay();
  refreshSnapshot();
  loadState().catch((error) => setStatus(`Init error: ${error.message}`, true));
})();
</script>
</body>
</html>
)HTML";

}  // namespace calib
