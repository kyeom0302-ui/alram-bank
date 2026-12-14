// ============================================================
//  갓생 저금통 - app.js (PC 프로그램)
//  Web Serial API로 아두이노와 통신한다. (크롬, 엣지에서만 동작)
//
//  통신 설정: 9600 bps, 8N1
//  패킷: '<' + 내용 + '>'
//    PC → UNO : <TIME,초> <ALARM,분> <ALARMOFF> <GOAL,원> <TEST> <COIN> <OPEN> <LOCK> <RESET> <CAL> <LAMP,0|1> <GAUGE,0~100> <STATUS> <PING>
//    UNO → PC : <ST,...> 상태 / <EV,...> 이벤트 / <OK,...> 성공 / <ERR,...> 오류
// ============================================================

const $ = (id) => document.getElementById(id);

// ---------------- 시리얼 연결 상태 ----------------
let port = null;          // 연결된 시리얼 포트
let writer = null;        // 보내기용
let reader = null;        // 받기용
let rxBuffer = '';        // 아직 '>'가 안 온 글자들을 모아두는 곳
let lastPacketTime = 0;   // 마지막으로 패킷을 받은 시각 (연결 끊김 감지용)
let pendingTimer = null;  // 응답을 기다리는 타이머

// ---------------- 화면에 쓰는 값 ----------------
let lastStatus = null;    // 가장 최근 상태 패킷
let envHistory = loadHistory();   // 온습도 기록 [{t, temp, hum}]
let lastEnvSave = 0;

const STATE_KO = {
  IDLE: '평상시 😌',
  SUNRISE: '🌅 일출 중...',
  RINGING: '⏰ 알람 울리는 중!',
  SNOOZE: '💤 스누즈 (벌금 냄)',
  MISSION: '🎯 다이얼 미션 중',
  WOKE: '🎉 기상 성공!',
};

const ERR_KO = {
  UNKNOWN_CMD: '모르는 명령이에요',
  BAD_ARG: '명령 형식(인자)이 잘못됐어요',
  OUT_OF_RANGE: '숫자가 허용 범위를 벗어났어요',
  TOO_LONG: '패킷이 너무 길어요',
  BUSY: '지금은 할 수 없어요 (알람 진행 중)',
  GOAL_REACHED: '목표를 채운 상태라 문을 열어둬요. 돈을 꺼냈으면 [저축 0원으로]를 눌러주세요',
};

// ============================================================
//  연결
// ============================================================
if (!('serial' in navigator)) {
  $('unsupported').classList.remove('hidden');
  $('btnConnect').disabled = true;
}

$('btnConnect').addEventListener('click', async () => {
  if (port) { await disconnect(); return; }
  try {
    port = await navigator.serial.requestPort();   // 포트 선택 창
    await port.open({ baudRate: 9600, dataBits: 8, parity: 'none', stopBits: 1 });
    writer = port.writable.getWriter();
    setConnBadge('on', '연결됨');
    $('btnConnect').textContent = '연결 끊기';
    addLog('sys', '아두이노 연결됨 (9600bps 8N1). 보드가 재시작되는 데 2초쯤 걸려요.');
    lastPacketTime = Date.now();
    readLoop();
  } catch (e) {
    addLog('bad', '연결 실패: ' + e.message);
    port = null;
  }
});

async function disconnect() {
  try {
    if (reader) await reader.cancel();
    if (writer) writer.releaseLock();
    if (port) await port.close();
  } catch (e) { /* 이미 끊긴 경우 무시 */ }
  port = null; writer = null; reader = null;
  setConnBadge('off', '연결 안 됨');
  $('btnConnect').textContent = '아두이노 연결';
  addLog('sys', '연결 끊김');
}

function setConnBadge(cls, text) {
  $('connState').className = 'badge ' + cls;
  $('connState').textContent = text;
}

// 3초 넘게 아무 패킷도 안 오면 "신호 없음" (UNO는 1초마다 상태를 보냄)
setInterval(() => {
  if (port && Date.now() - lastPacketTime > 3000) setConnBadge('lost', '신호 없음');
}, 1000);

// 1시간마다 PC 시각으로 다시 맞춰서 오차가 쌓이지 않게
setInterval(() => { if (writer) syncTime(); }, 3600 * 1000);

// ============================================================
//  받기: 글자를 모아서 '<' ... '>' 패킷 단위로 잘라낸다
// ============================================================
async function readLoop() {
  const decoder = new TextDecoder();
  reader = port.readable.getReader();
  try {
    while (true) {
      const { value, done } = await reader.read();
      if (done) break;
      rxBuffer += decoder.decode(value);
      extractPackets();
    }
  } catch (e) {
    addLog('bad', '수신 오류: ' + e.message);
  } finally {
    reader.releaseLock();
  }
}

function extractPackets() {
  while (true) {
    const start = rxBuffer.indexOf('<');
    if (start < 0) { rxBuffer = ''; return; }          // 시작 기호가 없으면 다 버림
    const end = rxBuffer.indexOf('>', start);
    if (end < 0) {                                      // 아직 덜 받음
      rxBuffer = rxBuffer.slice(start);
      if (rxBuffer.length > 200) rxBuffer = '';         // 쓰레기가 쌓이면 비움
      return;
    }
    const body = rxBuffer.slice(start + 1, end);
    rxBuffer = rxBuffer.slice(end + 1);
    handlePacket(body.split(','));
  }
}

// ============================================================
//  받은 패킷 처리
// ============================================================
function handlePacket(f) {
  lastPacketTime = Date.now();
  setConnBadge('on', '연결됨');
  const type = f[0];

  if (type === 'ST') {
    updateStatus(f);
  } else if (type === 'EV') {
    handleEvent(f);
  } else if (type === 'OK') {
    clearPending();
    if (f[1] !== 'TIME') addLog('good', '✔ ' + okText(f));
  } else if (type === 'ERR') {
    clearPending();
    addLog('bad', '✖ 오류: ' + (ERR_KO[f[1]] || f[1]) + ' (' + f[1] + ')');
  } else if (type === 'PONG') {
    clearPending();
    addLog('good', '퐁! 연결 정상');
  } else if (type === 'HELLO') {
    addLog('sys', '갓생 저금통 v' + f[2] + ' 준비 완료');
    syncTime();                                         // 켜지자마자 시각 맞춰주기
  } else {
    addLog('sys', '알 수 없는 패킷: ' + f.join(','));
  }
}

function okText(f) {
  switch (f[1]) {
    case 'ALARM':    return '알람을 ' + minToText(parseInt(f[2])) + '에 맞췄어요';
    case 'ALARMOFF': return '알람을 껐어요';
    case 'GOAL':     return '목표 금액 ' + won(f[2]) + '원';
    case 'TEST':     return '테스트 알람 시작! (일출 15초 → 알람)';
    case 'COIN':     return '동전 수동 추가';
    case 'OPEN':     return '비상 출금: 걸쇠가 풀렸어요. 돈을 꺼내고 문을 닫은 뒤 [잠그기]를 눌러주세요';
    case 'LOCK':     return '다시 잠갔어요 🔒';
    case 'RESET':    return '저축을 0원으로 초기화했어요';
    case 'CAL':      return '동전 센서 보정 완료 (기준값 ' + f[2] + ')';
    case 'LAMP':     return '스탠드 ' + (f[2] === '1' ? '켬' : '끔');
    case 'GAUGE':    return '게이지 바늘을 ' + f[2] + '% 위치로 이동 (다음 동전 때 실제 저축 위치로 돌아가요)';
    default:         return f.slice(1).join(' ');
  }
}

// <ST,상태,시각초,알람분,저축,목표,벌금,거리,온도,습도,잠금,스탠드>
function updateStatus(f) {
  if (f.length !== 12) return;                         // 필드 개수가 안 맞으면 깨진 패킷 → 무시
  const [, state, clock, alarm, saved, goal, debt, dist, temp, hum, locked, lamp] = f;
  lastStatus = { state, clock: +clock, alarm: +alarm, saved: +saved, goal: +goal, debt: +debt };

  $('stateText').textContent = STATE_KO[state] || state;
  $('clockText').textContent = +clock < 0 ? '--:--:--' : secToText(+clock);
  $('alarmText').textContent = +alarm < 0 ? '없음' : minToText(+alarm);

  $('savedText').textContent = won(saved);
  $('goalText').textContent = won(goal);
  $('barFill').style.width = Math.min(100, (+saved / Math.max(1, +goal)) * 100) + '%';
  $('debtText').textContent = won(debt) + '원';
  $('debtText').style.color = +debt > 0 ? '#a32d2d' : '';
  $('doorText').textContent = locked === '1' ? '🔒 잠김' : '🔓 열림';
  $('lampText').textContent = lamp === '1' ? '💡 켜짐' : '꺼짐';

  $('tempText').textContent = temp === 'NA' ? '-' : temp + ' ℃';
  $('humText').textContent = hum === 'NA' ? '-' : hum + ' %';

  $('btnTest').disabled = state !== 'IDLE';
  $('btnCal').disabled = state !== 'IDLE';

  // 온습도는 1분에 한 번만 기록
  if (temp !== 'NA' && hum !== 'NA' && Date.now() - lastEnvSave >= 60000) {
    lastEnvSave = Date.now();
    envHistory.push({ t: Date.now(), temp: +temp, hum: +hum });
    if (envHistory.length > 720) envHistory.shift();   // 최근 12시간만
    saveHistory();
    drawChart();
  }
}

function handleEvent(f) {
  switch (f[1]) {
    case 'COIN':       addLog('good', `🪙 500원 저축! (총 ${won(f[2])}원, 남은 벌금 ${won(f[3])}원)`); break;
    case 'GOAL':       addLog('good', `🏆 목표 달성! ${won(f[2])}원 모았어요. 출금 문이 열렸어요`); break;
    case 'SUNRISE':    addLog('sys', '🌅 일출 조명 시작'); break;
    case 'RING':       addLog('sys', '⏰ 알람!'); break;
    case 'SNOOZE':     addLog('bad', `💤 스누즈 ${f[2]}번째 → 벌금 500원 (미납 ${won(f[3])}원)`); break;
    case 'LATE':       addLog('bad', `😴 10분 안에 못 일어남 → 늦잠 벌금 1,000원 (미납 ${won(f[2])}원)`); break;
    case 'NEED_STAND': addLog('bad', '🛏️ 누워서 끄기 시도 감지! 저금통 앞에 서야 해요'); break;
    case 'MISSION':    addLog('sys', '🎯 일어난 거 확인! 다이얼 미션 시작'); break;
    case 'MISSION_OK': addLog('good', `🎯 미션 ${f[2]}/3 성공`); break;
    case 'MISSION_FAIL': addLog('bad', '❌ 미션 실패, 처음부터!'); break;
    case 'LEFT':       addLog('bad', '🚶 미션 중에 자리를 떴어요 → 다시 알람'); break;
    case 'TIMEOUT':    addLog('bad', '😪 미션 중에 1분 동안 반응 없음 → 다시 알람'); break;
    case 'WAKE':       morningReport(+f[2], +f[3]); break;
    case 'LAMP':       addLog('sys', '스탠드 ' + (f[2] === '1' ? '켬' : '끔') + ' (버튼)'); break;
    default:           addLog('sys', '이벤트: ' + f.slice(1).join(','));
  }
}

// 기상 성공 리포트
function morningReport(snoozes, sec) {
  const fine = snoozes * 500;
  const m = Math.floor(sec / 60), s = sec % 60;
  let msg = `☀️ 기상 성공! 알람 후 ${m}분 ${s}초 만에 일어남 · 스누즈 ${snoozes}회`;
  msg += fine > 0 ? ` (벌금 ${won(fine)}원)` : ' · 벌금 0원, 완벽한 갓생!';
  addLog('good', msg);
}

// ============================================================
//  보내기
// ============================================================
async function sendCommand(text, quiet) {
  if (!writer) { addLog('bad', '먼저 아두이노를 연결하세요'); return; }
  const packet = '<' + text + '>\n';
  await writer.write(new TextEncoder().encode(packet));
  if (!quiet) addLog('sys', '→ 보냄: ' + packet.trim());

  // 2초 안에 OK/ERR/PONG 응답이 없으면 경고
  clearPending();
  pendingTimer = setTimeout(() => {
    addLog('bad', '응답이 없어요 (' + text + '). 연결을 확인하세요');
    pendingTimer = null;
  }, 2000);
}

function clearPending() {
  if (pendingTimer) { clearTimeout(pendingTimer); pendingTimer = null; }
}

// PC 시각을 "자정부터 몇 초째"로 바꿔서 보냄
function syncTime() {
  const d = new Date();
  const sec = d.getHours() * 3600 + d.getMinutes() * 60 + d.getSeconds();
  sendCommand('TIME,' + sec, true);
}

// ---- 입력값 검사 (PC 쪽에서 먼저 걸러냄) ----
$('btnAlarm').addEventListener('click', () => {
  const v = $('inpAlarm').value;                       // "07:30" 형식
  if (!/^\d{2}:\d{2}$/.test(v)) { $('errAlarm').textContent = '알람 시각을 입력하세요'; return; }
  $('errAlarm').textContent = '';
  const [h, m] = v.split(':').map(Number);
  sendCommand('ALARM,' + (h * 60 + m));
});
$('inpAlarm').addEventListener('input', () => { $('errAlarm').textContent = ''; });
$('btnAlarmOff').addEventListener('click', () => sendCommand('ALARMOFF'));
$('btnTest').addEventListener('click', () => sendCommand('TEST'));

$('btnGoal').addEventListener('click', () => {
  const raw = $('inpGoal').value.trim();
  const n = Number(raw);
  if (raw === '' || !Number.isInteger(n) || n < 500 || n > 1000000 || n % 500 !== 0) {
    $('errGoal').textContent = '500원 ~ 1,000,000원 사이, 500원 단위로 입력하세요';
    return;
  }
  $('errGoal').textContent = '';
  sendCommand('GOAL,' + n);
});
$('inpGoal').addEventListener('input', () => { $('errGoal').textContent = ''; });

$('btnCoin').addEventListener('click', () => {
  if (confirm('센서가 놓친 동전을 500원 추가할까요? (정직하게!)')) sendCommand('COIN');
});
$('btnOpen').addEventListener('click', () => {
  if (confirm('목표를 못 채웠는데 비상 출금할까요? 걸쇠가 풀려요.')) sendCommand('OPEN');
});
$('btnLock').addEventListener('click', () => {
  if (confirm('출금 문을 닫았나요? 닫지 않고 잠그면 문이 안 닫혀요.')) sendCommand('LOCK');
});
$('btnReset').addEventListener('click', () => {
  if (confirm('돈을 꺼내고 문을 닫았나요? 저축을 0원으로 하고 다시 잠가요.')) sendCommand('RESET');
});
$('btnCal').addEventListener('click', () => {
  if (confirm('동전이 지나가지 않는 상태에서 보정하세요. 진행할까요?')) sendCommand('CAL');
});
$('btnGauge').addEventListener('click', () => {
  const raw = $('inpGauge').value.trim();
  const n = Number(raw);
  if (raw === '' || !Number.isInteger(n) || n < 0 || n > 100) { $('errGauge').textContent = '0~100 사이의 정수를 입력하세요'; return; }
  $('errGauge').textContent = '';
  sendCommand('GAUGE,' + n);
});
$('inpGauge').addEventListener('input', () => { $('errGauge').textContent = ''; });
$('btnLampOn').addEventListener('click', () => sendCommand('LAMP,1'));
$('btnLampOff').addEventListener('click', () => sendCommand('LAMP,0'));

$('btnRaw').addEventListener('click', () => {
  const text = $('inpRaw').value.trim();
  if (text === '') return;
  sendCommand(text);          // 일부러 검사 없이 보냄 → 아두이노의 오류 처리를 시연
  $('inpRaw').value = '';
});
$('inpRaw').addEventListener('keydown', (e) => { if (e.key === 'Enter') $('btnRaw').click(); });

// ============================================================
//  수면 환경 그래프 (canvas에 직접 그리기)
// ============================================================
function drawChart() {
  const cv = $('envChart');
  const ctx = cv.getContext('2d');
  const W = cv.width, H = cv.height, pad = 30;
  ctx.clearRect(0, 0, W, H);

  ctx.strokeStyle = '#f0e0c0';
  ctx.lineWidth = 1;
  for (let i = 0; i <= 4; i++) {                       // 가로 눈금선
    const y = pad + (H - 2 * pad) * i / 4;
    ctx.beginPath(); ctx.moveTo(pad, y); ctx.lineTo(W - 10, y); ctx.stroke();
  }

  if (envHistory.length < 2) {
    ctx.fillStyle = '#ba7517';
    ctx.font = '14px sans-serif';
    ctx.fillText('기록이 쌓이면 그래프가 그려져요 (1분마다)', pad, H / 2);
    $('envAdvice').textContent = '';
    return;
  }

  // 한 줄 그리기: 값의 최소~최대를 그래프 높이에 맞춘다
  function line(key, color) {
    const vals = envHistory.map(p => p[key]);
    let lo = Math.min(...vals), hi = Math.max(...vals);
    if (hi - lo < 2) { lo -= 1; hi += 1; }
    ctx.strokeStyle = color;
    ctx.lineWidth = 2;
    ctx.beginPath();
    envHistory.forEach((p, i) => {
      const x = pad + (W - pad - 10) * i / (envHistory.length - 1);
      const y = H - pad - (H - 2 * pad) * (p[key] - lo) / (hi - lo);
      if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y);
    });
    ctx.stroke();
    ctx.fillStyle = color;
    ctx.font = '12px sans-serif';
    ctx.fillText(hi.toFixed(1), key === 'temp' ? 2 : W - 40, pad - 8);
  }
  line('temp', '#d85a30');
  line('hum', '#378add');

  // 간단한 조언 (일반적으로 권장되는 침실 범위 기준)
  const last = envHistory[envHistory.length - 1];
  const tips = [];
  if (last.temp > 26) tips.push('방이 좀 더워요');
  if (last.temp < 16) tips.push('방이 좀 추워요');
  if (last.hum < 30) tips.push('건조해요');
  if (last.hum > 65) tips.push('습해요');
  $('envAdvice').textContent = tips.length ? '💡 ' + tips.join(', ') : '💡 잠자기 괜찮은 환경이에요';
}

// 브라우저에 기록 저장 (새로고침해도 유지). 저장이 막힌 환경이면 그냥 메모리에만.
function loadHistory() {
  try { return JSON.parse(localStorage.getItem('envHistory') || '[]'); }
  catch (e) { return []; }
}
function saveHistory() {
  try { localStorage.setItem('envHistory', JSON.stringify(envHistory)); } catch (e) { /* 무시 */ }
}

// ============================================================
//  도우미
// ============================================================
function won(n) { return Number(n).toLocaleString('ko-KR'); }
function pad2(n) { return String(n).padStart(2, '0'); }
function secToText(s) { return pad2(Math.floor(s / 3600)) + ':' + pad2(Math.floor(s / 60) % 60) + ':' + pad2(s % 60); }
function minToText(m) { return pad2(Math.floor(m / 60)) + ':' + pad2(m % 60); }

function addLog(kind, text) {
  const li = document.createElement('li');
  const time = document.createElement('time');
  time.textContent = new Date().toTimeString().slice(0, 8);   // "19:20:05"
  const span = document.createElement('span');
  span.className = kind;
  span.textContent = text;
  li.append(time, span);
  $('log').prepend(li);          // 최신 기록이 위로
  while ($('log').children.length > 200) $('log').lastChild.remove();
}

drawChart();

// 기록 지우기: 화면의 로그 목록만 비운다 (아두이노의 저축액·벌금은 그대로)
$('btnClearLog').addEventListener('click', () => {
  $('log').replaceChildren();
  addLog('sys', '기록을 지웠어요');
});
