'use strict';

// ---------------------------------------------------------------------------
// Landmark connection arrays (mirrored from src/renderer/renderer.cc)
// ---------------------------------------------------------------------------

const FACE_OVAL = [
  [10,338],[338,297],[297,332],[332,284],[284,251],
  [251,389],[389,356],[356,454],[454,323],[323,361],
  [361,288],[288,397],[397,365],[365,379],[379,378],
  [378,400],[400,377],[377,152],[152,148],[148,176],
  [176,149],[149,150],[150,136],[136,172],[172,58],
  [58,132],[132,93],[93,234],[234,127],[127,162],
  [162,21],[21,54],[54,103],[103,67],[67,109],
  [109,10],
];

const LEFT_EYE = [
  [33,7],[7,163],[163,144],[144,145],[145,153],
  [153,154],[154,155],[155,133],[133,173],[173,157],
  [157,158],[158,159],[159,160],[160,161],[161,246],
  [246,33],
];

const RIGHT_EYE = [
  [263,249],[249,390],[390,373],[373,374],[374,380],
  [380,381],[381,382],[382,362],[362,398],[398,384],
  [384,385],[385,386],[386,387],[387,388],[388,466],
  [466,263],
];

const LIPS = [
  [61,146],[146,91],[91,181],[181,84],[84,17],
  [17,314],[314,405],[405,321],[321,375],[375,291],
  [291,409],[409,270],[270,269],[269,267],[267,0],
  [0,37],[37,39],[39,40],[40,185],[185,61],
];

// ---------------------------------------------------------------------------
// DOM refs
// ---------------------------------------------------------------------------

const video   = document.getElementById('cam');
const overlay = document.getElementById('overlay');
const ctx     = overlay.getContext('2d');
const btnStart = document.getElementById('btn-start');
const btnStop  = document.getElementById('btn-stop');
const bpmDiv   = document.getElementById('bpm-display');
const status   = document.getElementById('status');

const waveCanvas = document.getElementById('waveform-canvas');
const waveCtx    = waveCanvas.getContext('2d');
const specCanvas = document.getElementById('spectrum-canvas');
const specCtx    = specCanvas.getContext('2d');

// Off-screen canvas for JPEG capture.
const offscreen = document.createElement('canvas');
offscreen.width  = 640;
offscreen.height = 480;
const offCtx = offscreen.getContext('2d');

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

let ws       = null;
let sending  = false;
let lastSend = 0;
const FRAME_MS = 1000 / 15;   // 15 fps cap

// ---------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------

async function startCamera() {
  const stream = await navigator.mediaDevices.getUserMedia({
    video: { width: 640, height: 480, facingMode: 'user' },
    audio: false,
  });
  video.srcObject = stream;
  await video.play();
}

// ---------------------------------------------------------------------------
// WebSocket
// ---------------------------------------------------------------------------

function connect() {
  const proto = location.protocol === 'https:' ? 'wss' : 'ws';
  ws = new WebSocket(`${proto}://${location.host}/ws`);
  ws.binaryType = 'arraybuffer';

  ws.onopen = () => {
    status.textContent = 'Connected — hold still, measuring…';
    sending = false;
    requestAnimationFrame(captureLoop);
  };

  ws.onmessage = (e) => {
    sending = false;
    const data = JSON.parse(e.data);
    drawOverlay(data.landmarks || [], data.rois || []);
    updateBpm(data.bpm, data.measuring);
    drawWaveform(data.waveform || []);
    drawSpectrum(data.spectrum || [], data.spectrum_n || 0);
  };

  ws.onclose = () => {
    status.textContent = 'Disconnected';
    sending = false;
  };

  ws.onerror = (err) => {
    status.textContent = 'WebSocket error';
    console.error(err);
  };
}

// ---------------------------------------------------------------------------
// Capture loop — request/response, no flooding
// ---------------------------------------------------------------------------

function captureLoop(now) {
  requestAnimationFrame(captureLoop);
  if (!ws || ws.readyState !== WebSocket.OPEN) return;
  if (sending || now - lastSend < FRAME_MS) return;

  // Draw video frame to off-screen canvas.
  offCtx.drawImage(video, 0, 0, offscreen.width, offscreen.height);

  lastSend = now;
  sending = true;
  offscreen.toBlob(
    (blob) => blob.arrayBuffer().then((buf) => {
      if (ws && ws.readyState === WebSocket.OPEN) ws.send(buf);
    }),
    'image/jpeg',
    0.7
  );
}

// ---------------------------------------------------------------------------
// Overlay drawing
// ---------------------------------------------------------------------------

function drawOverlay(landmarks, rois) {
  ctx.clearRect(0, 0, overlay.width, overlay.height);

  // Mirror the video feed for a natural selfie view.
  ctx.save();
  ctx.scale(-1, 1);
  ctx.translate(-overlay.width, 0);
  ctx.drawImage(video, 0, 0, overlay.width, overlay.height);
  ctx.restore();

  if (!landmarks.length) return;

  const W = overlay.width;
  const H = overlay.height;

  // Helper — draw connection list.
  function drawConnections(pairs, color) {
    ctx.strokeStyle = color;
    ctx.lineWidth = 1;
    ctx.beginPath();
    for (const [i, j] of pairs) {
      if (i >= landmarks.length || j >= landmarks.length) continue;
      // Mirror x for selfie orientation.
      const x1 = (1 - landmarks[i].x) * W;
      const y1 = landmarks[i].y * H;
      const x2 = (1 - landmarks[j].x) * W;
      const y2 = landmarks[j].y * H;
      ctx.moveTo(x1, y1);
      ctx.lineTo(x2, y2);
    }
    ctx.stroke();
  }

  drawConnections(FACE_OVAL, 'rgba(200,200,200,0.7)');
  drawConnections(LEFT_EYE,  'rgba(0,255,255,0.8)');
  drawConnections(RIGHT_EYE, 'rgba(0,255,255,0.8)');
  drawConnections(LIPS,      'rgba(255,80,80,0.8)');

  // ROI rectangles (yellow).
  ctx.strokeStyle = 'rgba(0,255,255,0.9)';
  ctx.lineWidth = 2;
  for (const r of rois) {
    // Mirror x for selfie orientation.
    const rx = (1 - r.x - r.w) * W;
    const ry = r.y * H;
    const rw = r.w * W;
    const rh = r.h * H;
    ctx.strokeRect(rx, ry, rw, rh);
  }
}

// ---------------------------------------------------------------------------
// BPM display
// ---------------------------------------------------------------------------

function updateBpm(bpm, measuring) {
  if (measuring) {
    bpmDiv.textContent = '--';
    bpmDiv.style.color = '#0cc';
    status.textContent = 'Measuring…';
  } else {
    bpmDiv.textContent = bpm.toFixed(1) + ' BPM';
    bpmDiv.style.color = '#0f0';
    status.textContent = 'Running';
  }
}

// ---------------------------------------------------------------------------
// Waveform chart
// ---------------------------------------------------------------------------

function drawWaveform(waveform) {
  const W = waveCanvas.width;
  const H = waveCanvas.height;
  waveCtx.clearRect(0, 0, W, H);
  waveCtx.fillStyle = '#1a1a1a';
  waveCtx.fillRect(0, 0, W, H);

  if (waveform.length < 2) return;

  let maxAbs = 0;
  for (const v of waveform) maxAbs = Math.max(maxAbs, Math.abs(v));
  if (maxAbs < 1e-10) return;

  const midY = H / 2;
  // Zero line.
  waveCtx.strokeStyle = '#333';
  waveCtx.lineWidth = 1;
  waveCtx.beginPath();
  waveCtx.moveTo(0, midY);
  waveCtx.lineTo(W, midY);
  waveCtx.stroke();

  // Waveform.
  waveCtx.strokeStyle = '#00ff00';
  waveCtx.lineWidth = 1.5;
  waveCtx.beginPath();
  const N = waveform.length;
  for (let i = 0; i < N; i++) {
    const x = i * W / N;
    const y = midY - (waveform[i] / maxAbs) * (midY - 4);
    i === 0 ? waveCtx.moveTo(x, y) : waveCtx.lineTo(x, y);
  }
  waveCtx.stroke();

  // Label.
  waveCtx.fillStyle = '#888';
  waveCtx.font = '10px monospace';
  waveCtx.fillText('Waveform', 4, 12);
}

// ---------------------------------------------------------------------------
// Spectrum chart
// ---------------------------------------------------------------------------

function drawSpectrum(spectrum, n) {
  const W = specCanvas.width;
  const H = specCanvas.height;
  specCtx.clearRect(0, 0, W, H);
  specCtx.fillStyle = '#1a1a1a';
  specCtx.fillRect(0, 0, W, H);

  if (!spectrum.length || n < 2) return;

  const fps = 15;
  const binMin = Math.ceil(0.5 * n / fps);
  const binMax = Math.floor(3.0 * n / fps);
  if (binMin >= binMax || binMax >= spectrum.length) return;

  let maxPow = 0;
  let peakBin = binMin;
  for (let k = binMin; k <= binMax; k++) {
    if (spectrum[k] > maxPow) { maxPow = spectrum[k]; peakBin = k; }
  }
  if (maxPow < 1e-30) return;

  const numBins = binMax - binMin + 1;
  const barW = Math.max(1, Math.floor(W / numBins) - 1);

  for (let k = binMin; k <= binMax; k++) {
    const barH = Math.round((spectrum[k] / maxPow) * (H - 16));
    const bx = Math.round((k - binMin) * W / numBins);
    specCtx.fillStyle = (k === peakBin) ? '#ff5020' : '#c8c800';
    specCtx.fillRect(bx, H - barH, barW, barH);
  }

  // Peak label.
  const peakHz = peakBin * fps / n;
  specCtx.fillStyle = '#fff';
  specCtx.font = '10px monospace';
  specCtx.fillText(
    `Peak: ${peakHz.toFixed(2)}Hz (${(peakHz * 60).toFixed(0)}BPM)`, 4, 12);
}

// ---------------------------------------------------------------------------
// Button handlers
// ---------------------------------------------------------------------------

btnStart.addEventListener('click', async () => {
  btnStart.disabled = true;
  btnStop.disabled = false;
  try {
    await startCamera();
    connect();
  } catch (err) {
    status.textContent = 'Camera error: ' + err.message;
    btnStart.disabled = false;
    btnStop.disabled = true;
  }
});

btnStop.addEventListener('click', () => {
  if (ws) { ws.close(); ws = null; }
  if (video.srcObject) {
    video.srcObject.getTracks().forEach(t => t.stop());
    video.srcObject = null;
  }
  ctx.clearRect(0, 0, overlay.width, overlay.height);
  bpmDiv.textContent = '--';
  bpmDiv.style.color = '#0f0';
  status.textContent = 'Stopped';
  btnStart.disabled = false;
  btnStop.disabled = true;
});
