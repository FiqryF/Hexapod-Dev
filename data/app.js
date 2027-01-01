'use strict';

const byId = id => document.getElementById(id);
const text = (id, value) => { byId(id).textContent = value; };
const joints = ['Coxa', 'Femur', 'Tibia'];
const cameraBase = () => {
  const url = new URL(location.href);
  url.port = '81';
  return url.origin;
};
let state;
let online = false;
let pollFailures = 0;
let ownsArm = false;
let leaseBusy = false;
let streamPending = false;
let wantsStream = false;
let capturing = false;
let key = sessionStorage.getItem('hexapod-control-key') || '';
const statusBefore = new Map();

function activity(message) {
  const item = document.createElement('li');
  const time = document.createElement('time');
  const now = new Date();
  time.dateTime = now.toISOString();
  time.textContent = now.toLocaleTimeString([], { hour12: false });
  item.append(time, document.createTextNode(message));
  const list = byId('events');
  list.prepend(item);
  while (list.children.length > 24) list.lastElementChild.remove();
}

async function command(name, fields = {}, quiet = false) {
  try {
    const response = await fetch('/api/action', {
      method: 'POST',
      headers: { 'X-Hexapod-Key': key },
      body: new URLSearchParams({ command: name, ...fields }),
      signal: AbortSignal.timeout(name === 'lease' ? 750 : 5500)
    });
    const message = await response.text();
    if (!quiet) activity(message || name);
    return response.ok;
  } catch {
    if (!quiet) activity('ESP32 did not answer ' + name + '.');
    return false;
  }
}

function drawDiagram() {
  const ctx = byId('hexapod').getContext('2d');
  ctx.clearRect(0, 0, 370, 300);
  ctx.font = '12px Consolas, monospace';
  ctx.textAlign = 'center';
  ctx.fillStyle = '#a6b8cd';
  ctx.fillText('FRONT', 185, 26);
  ctx.strokeStyle = '#46637f';
  ctx.beginPath();
  ctx.moveTo(185, 87); ctx.lineTo(185, 38);
  ctx.lineTo(178, 46); ctx.moveTo(185, 38); ctx.lineTo(192, 46);
  ctx.stroke();
  const hull = [[145, 86], [225, 86], [250, 150], [225, 218], [145, 218], [120, 150]];
  ctx.beginPath();
  hull.forEach(([x, y]) => ctx.lineTo(x, y));
  ctx.closePath();
  ctx.fillStyle = '#152b43'; ctx.fill();
  ctx.strokeStyle = '#61809d'; ctx.lineWidth = 2; ctx.stroke();
  ctx.fillStyle = '#b8c9da'; ctx.fillText('N16R8', 185, 155);
  for (const side of [-1, 1]) {
    for (let row = 0; row < 3; row++) {
      const x = 185 + side * (row === 1 ? 64 : 48);
      const y = 111 + row * 47;
      const bend = (row - 1) * 24;
      const active = side === -1 && row === 0;
      const color = active ? '#54bdff' : '#58718c';
      ctx.strokeStyle = ctx.fillStyle = color;
      ctx.lineWidth = active ? 4 : 2;
      ctx.setLineDash(active ? [] : [5, 5]);
      ctx.beginPath();
      ctx.moveTo(x, y); ctx.lineTo(x + side * 37, y + bend);
      ctx.lineTo(x + side * 81, y + 1.8 * bend);
      ctx.stroke(); ctx.setLineDash([]);
      for (const [jx, jy] of [[x,y], [x + side * 37,y + bend], [x + side * 81,y + 1.8 * bend]]) {
        ctx.beginPath(); ctx.arc(jx, jy, active ? 5 : 3, 0, Math.PI * 2); ctx.fill();
      }
      ctx.fillText((row === 0 ? 'F' : row === 1 ? 'M' : 'R') + (side < 0 ? 'L' : 'R'),
        x + side * 90, y + 1.8 * bend + (row === 2 ? 20 : -12));
    }
  }
}

function drawWave(wave) {
  const canvas = byId('wave');
  const ctx = canvas.getContext('2d');
  const { width, height } = canvas;
  ctx.clearRect(0, 0, width, height);
  ctx.strokeStyle = '#263a52';
  ctx.beginPath();
  for (let x = 0; x <= width; x += width / 10) { ctx.moveTo(x, 0); ctx.lineTo(x, height); }
  ctx.moveTo(0, height / 2); ctx.lineTo(width, height / 2); ctx.stroke();
  if (!wave) return;
  ctx.strokeStyle = '#54bdff'; ctx.lineWidth = 1.7; ctx.beginPath();
  wave.forEach((value, i) => {
    const amplitude = Math.max(-1, Math.min(1, value / 9000));
    ctx.lineTo(i * width / (wave.length - 1), height * (.5 - .46 * amplitude));
  });
  ctx.stroke();
}

function mediaOff() {
  const img = byId('feed');
  if (img.hasAttribute('src')) img.removeAttribute('src');
  img.hidden = true;
  byId('camera-empty').hidden = false;
}

function viewStream() {
  const img = byId('feed');
  if (img.hasAttribute('src')) return;
  img.src = cameraBase() + '/stream?t=' + Date.now();
  img.hidden = false;
  byId('camera-empty').hidden = true;
}

function controlStates() {
  const servo = state?.servo;
  const moving = online && ownsArm && Boolean(servo?.armed);
  byId('arm').disabled = !online || !key || !servo?.available || Boolean(servo?.armed) ||
    !byId('bench-confirm').checked || !servo.calibration.every(row => row[6] !== 0);
  byId('test-leg').disabled = !moving;
  byId('capture').disabled = !online || !state?.camera.enabled || capturing;
  byId('download').disabled = !online || !key || !state?.mic.recording;
  for (const button of document.querySelectorAll('[data-command]')) {
    const name = button.dataset.command;
    if (button.id === 'arm' || button.id === 'test-leg') continue;
    const emergency = name === 'stop' || name === 'disable';
    button.disabled = !key || (!emergency && !online) ||
      (Boolean(servo?.armed) && !['stop', 'disable', 'move', 'test', 'camera-stop'].includes(name)) ||
      (['move', 'test'].includes(name) && !moving) ||
      (name.startsWith('camera-') && (streamPending || capturing));
  }
  for (const input of byId('joints').querySelectorAll('input')) input.disabled = !moving;
}

function render(next) {
  state = next;
  if (!next.servo.armed) ownsArm = false;
  const connection = byId('connection');
  connection.dataset.state = 'PASS';
  connection.textContent = 'Connected';
  text('ip', next.ip);
  text('rssi', next.rssi + ' dBm');
  text('uptime', new Date(next.uptime * 1000).toISOString().slice(11, 19) + (next.uptime >= 86400 ? ' +' + Math.floor(next.uptime / 86400) + 'd' : ''));

  for (const badge of document.querySelectorAll('[data-status]')) {
    const name = badge.dataset.status;
    const status = next.status[name] || 'NOT TESTED';
    badge.textContent = status;
    badge.dataset.state = status;
    if (statusBefore.get(name) !== status && (statusBefore.has(name) || status !== 'NOT TESTED')) {
      activity(badge.closest('section, .component')?.querySelector('h3,h2')?.textContent + ' · ' + status);
    }
    statusBefore.set(name, status);
  }
  const mib = bytes => (bytes / 1048576).toFixed(1) + ' MiB';
  text('esp-detail', next.chip + ' r' + next.revision + ' · Flash ' + mib(next.flash) + ' · PSRAM ' +
    mib(next.psram) + ' · Heap ' + Math.round(next.heap / 1024) + ' KiB free');
  const imu = next.imu;
  text('imu-detail', imu.valid ?
    'Accel ' + imu.accel.join(' / ') + ' g\nGyro ' + imu.gyro.join(' / ') + ' °/s\nRoll ' + imu.roll +
    '° · Pitch ' + imu.pitch + '°' + (imu.calibration !== 'Idle' ? '\n' + imu.calibration : '') :
    imu.paused ? 'Paused during servo tests' : 'Awaiting valid sample');
  text('tof-detail', next.tof.model + (next.tof.valid ?
    ' · ' + next.tof.mm + ' mm / ' + (next.tof.mm / 10).toFixed(1) + ' cm' :
    imu.paused ? ' · Paused during servo tests' : ' · No valid range'));
  text('mic-detail', next.mic.busy ? 'Recording' : next.mic.calibrating ? 'Measuring noise floor' :
    next.mic.rate ? 'Sampling on ADC1' : 'Sampling idle');
  text('speaker-detail', next.speakerBusy ? 'Sending audio over I2S' : 'I2S output · verify sound at speaker');
  text('addresses', next.addresses.length ? next.addresses.map(value => '0x' + value.toString(16)).join(' · ') : 'No addresses reported');
  if (next.diagnosticRun) text('last-run', 'Last safe run at ' + Math.max(0, next.diagnosticRun - 1) + ' s uptime.');
  text('fps', next.camera.streaming ? next.camera.fps.toFixed(1) + ' FPS' : '— FPS');
  text('resolution', next.camera.width ? next.camera.width + ' × ' + next.camera.height : '—');
  text('camera-detail', next.camera.error ? 'Error 0x' + next.camera.error.toString(16) :
    next.camera.pid ? 'Sensor ID 0x' + next.camera.pid.toString(16) : 'Sensor pending');
  if (wantsStream && next.camera.enabled && !capturing && !streamPending) viewStream();
  if (!next.camera.enabled && !streamPending) mediaOff();
  text('mic-rate', next.mic.rate ? next.mic.rate + ' Hz' : '— Hz');
  byId('level').value = next.mic.level;
  text('noise', next.mic.rate ? 'Floor ' + next.mic.floor : '—');
  drawWave(next.mic.rate ? next.mic.wave : null);
  const voiceWaiting = next.mic.voiceJob && next.voice.id !== next.mic.voiceJob;
  text('speech', next.voice.id && !voiceWaiting ? (next.voice.hi ? 'Hi' : 'No keyword match') : '—');
  text('reply', next.voice.id && !voiceWaiting ? (next.voice.reply ? 'Halo sent to I2S' :
    next.voice.hi ? 'Speaker unavailable' : '—') : '—');
  text('voice-status', voiceWaiting ? 'Waiting for the offline laptop recognizer.' :
    next.mic.busy ? 'Capturing microphone audio.' : 'Start the offline laptop recognizer before listening.');
  text('servo-state', next.servo.armed ? 'Armed' : 'Disabled');
  byId('servo-state').dataset.state = next.servo.armed ? 'WARNING' : 'NOT TESTED';
  text('servo-message', next.servo.message);
  next.servo.calibration.forEach(([low, neutral, high, , , , direction], index) => {
    const slider = byId('joint-' + index);
    if (direction && (Number(slider.min) !== low || Number(slider.max) !== high)) {
      slider.min = low; slider.max = high; slider.value = neutral;
    }
    text('angle-' + index, direction ? slider.value + '°' : '—');
  });
  controlStates();
}

async function poll() {
  try {
    const response = await fetch('/api/status', { cache: 'no-store', signal: AbortSignal.timeout(3500) });
    if (!response.ok) throw new Error('Telemetry unavailable');
    const next = await response.json();
    if (!online) activity('ESP32 connected');
    online = true;
    pollFailures = 0;
    render(next);
  } catch {
    pollFailures += 1;
    if (!online || pollFailures >= 3) {
      if (online) activity('Connection lost. Servo lease expires on the ESP32.');
      online = false;
      ownsArm = false;
      wantsStream = false;
      byId('connection').dataset.state = 'FAIL';
      text('connection', 'Offline');
      mediaOff();
      controlStates();
    }
  } finally {
    setTimeout(poll, 650);
  }
}

function loadCalibration() {
  const form = byId('calibration');
  const values = state?.servo.calibration[Number(form.elements.joint.value)];
  const names = ['low', 'neutral', 'high', 'lowUs', 'neutralUs', 'highUs', 'direction'];
  names.forEach((name, i) => { form.elements[name].value = values?.[6] ? values[i] : i === 6 ? 1 : ''; });
}

function saveFile(blob, name) {
  const link = document.createElement('a');
  link.href = URL.createObjectURL(blob);
  link.download = name;
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 1000);
}

joints.forEach((name, joint) => {
  const row = document.createElement('div');
  row.className = 'joint';
  row.innerHTML = '<label for="joint-' + joint + '">' + name + '</label><output id="angle-' + joint +
    '">—</output><input id="joint-' + joint + '" type="range" min="0" max="180" value="90" disabled>' +
    '<button data-command="move" data-joint="' + joint + '" aria-label="Move ' + name +
    '">Move</button><button data-command="test" data-joint="' + joint + '" aria-label="Test ' + name + '">Test</button>';
  byId('joints').append(row);
  byId('joint-' + joint).addEventListener('input', event => text('angle-' + joint, event.target.value + '°'));
});

byId('key').value = key;
byId('key-form').addEventListener('submit', event => {
  event.preventDefault();
  key = byId('key').value;
  sessionStorage.setItem('hexapod-control-key', key);
  activity('Control key set for this tab');
  controlStates();
});

byId('bench-confirm').addEventListener('change', controlStates);
byId('volume').addEventListener('input', event => text('volume-label', event.target.value + '%'));
byId('calibration').elements.joint.addEventListener('change', loadCalibration);
byId('calibration').closest('details').addEventListener('toggle', event => { if (event.target.open) loadCalibration(); });
byId('calibration').addEventListener('submit', event => {
  event.preventDefault();
  void command('servo-calibrate', Object.fromEntries(new FormData(event.currentTarget)));
});

document.addEventListener('click', async event => {
  const button = event.target.closest('button[data-command]');
  if (!button) return;
  const name = button.dataset.command;
  const joint = button.dataset.joint;
  if (name === 'arm') {
    ownsArm = await command(name, { confirmed: byId('bench-confirm').checked ? 1 : 0 });
    return;
  }
  if (name === 'stop' || name === 'disable') {
    ownsArm = false;
    byId('bench-confirm').checked = false;
    controlStates();
  }
  if (name === 'camera-start' || name === 'camera-stop') {
    streamPending = true;
    wantsStream = false;
    controlStates();
    mediaOff();
    if (name === 'camera-start' && state?.camera.enabled) {
      await command('camera-stop', {}, true);
      await new Promise(resolve => setTimeout(resolve, 650));
    }
    const ok = await command(name, { resolution: byId('camera-size').value });
    wantsStream = ok && name === 'camera-start';
    streamPending = false;
    controlStates();
    return;
  }
  const fields = joint === undefined ? {} : { joint };
  if (name === 'move') fields.angle = byId('joint-' + joint).value;
  if (name === 'tone' || name === 'halo') fields.volume = byId('volume').value;
  await command(name, fields);
});

byId('feed').addEventListener('error', () => {
  if (byId('feed').hasAttribute('src')) {
    wantsStream = false;
    mediaOff();
    activity('MJPEG feed unavailable');
  }
});

byId('capture').addEventListener('click', async () => {
  const resume = byId('feed').hasAttribute('src');
  capturing = true;
  mediaOff();
  controlStates();
  try {
    const response = await fetch(cameraBase() + '/capture', { signal: AbortSignal.timeout(7500) });
    if (!response.ok) throw new Error('Camera could not capture a JPEG');
    saveFile(await response.blob(), 'hexapod.jpg');
    activity('JPEG captured');
  } catch (error) {
    activity(error.message);
  } finally {
    capturing = false;
    if (resume && online && state?.camera.enabled) viewStream();
    controlStates();
  }
});

byId('download').addEventListener('click', async () => {
  try {
    const response = await fetch('/api/recording?id=' + state.mic.recording, {
      headers: { 'X-Hexapod-Key': key }, signal: AbortSignal.timeout(5500)
    });
    if (!response.ok) throw new Error(await response.text());
    saveFile(await response.blob(), 'hexapod-microphone.wav');
  } catch (error) {
    activity(error.message);
  }
});

setInterval(async () => {
  if (!ownsArm || leaseBusy || document.hidden) return;
  leaseBusy = true;
  if (!await command('lease', {}, true)) {
    ownsArm = false;
    byId('bench-confirm').checked = false;
    controlStates();
  }
  leaseBusy = false;
}, 400);

document.addEventListener('visibilitychange', () => {
  if (!document.hidden || !ownsArm) return;
  ownsArm = false;
  byId('bench-confirm').checked = false;
  void command('stop', {}, true);
});

drawDiagram();
drawWave();
controlStates();
poll();
