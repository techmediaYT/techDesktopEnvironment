const byId = id => document.getElementById(id);
const desktop = byId('desktop');
const windows = [...document.querySelectorAll('.window[data-window]')];
const overlays = ['app-menu', 'control-panel', 'power-menu', 'users-menu'].map(byId);
const scrim = byId('overlay-scrim');
let toastTimer;
let highestZ = 40;

const defaults = { theme: 'dark', accent: 'magenta', wallpaper: 'moonlight', blur: 30, animation: 65, volume: 72, scale: 100, wifi: false, bluetooth: false, ethernet: false, nightLight: false, powerMode: 'Balanced', screenOff: 'After 10 minutes', suspend: 'After 30 minutes' };
let prefs = { ...defaults };
try { prefs = { ...defaults, ...JSON.parse(localStorage.getItem('tde-desktop-settings') || '{}') }; } catch { /* Start with defaults if saved settings are unavailable. */ }

function savePrefs() {
  try { localStorage.setItem('tde-desktop-settings', JSON.stringify(prefs)); } catch { /* Preferences still work until this tab closes. */ }
}

function applyPrefs() {
  desktop.dataset.theme = prefs.theme;
  desktop.dataset.accent = prefs.accent;
  desktop.dataset.wallpaper = prefs.wallpaper;
  desktop.dataset.nightlight = String(prefs.nightLight);
  desktop.style.setProperty('--acrylic-blur', `${prefs.blur}px`);
  desktop.style.setProperty('--ui-scale', prefs.scale / 100);
  document.documentElement.style.setProperty('--motion-speed', `${Math.round(550 - prefs.animation * 4.5)}ms`);
  document.documentElement.style.setProperty('--accent-color', ({ magenta: '#d532e8', violet: '#8763ff', blue: '#4e9eff', teal: '#44cbb8' })[prefs.accent] || '#d532e8');
  document.documentElement.style.setProperty('--volume-level', `${prefs.volume}%`);
  const volume = byId('volume-status');
  if (volume) volume.setAttribute('d', prefs.volume === 0 ? 'M3 9v6h4l5 4V5L7 9H3Zm13 0 5 6m0-6-5 6' : 'M3 9v6h4l5 4V5L7 9H3Zm13-1a5 5 0 0 1 0 8m2-11a9 9 0 0 1 0 14');
  document.querySelectorAll('[data-toggle-tile="wifi"]').forEach(button => syncQuickTile(button, 'wifi', prefs.wifi));
  document.querySelectorAll('[data-toggle-tile="bluetooth"]').forEach(button => syncQuickTile(button, 'bluetooth', prefs.bluetooth));
  document.querySelectorAll('[data-toggle-tile="ethernet"]').forEach(button => syncQuickTile(button, 'ethernet', prefs.ethernet));
}

function showToast(message) {
  const toast = byId('desktop-toast');
  toast.textContent = message;
  toast.classList.add('visible');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toast.classList.remove('visible'), 2300);
}

function closeOverlays() {
  overlays.forEach(overlay => { overlay.hidden = true; });
  scrim.hidden = true;
  byId('power-main').hidden = false;
  byId('power-logout').hidden = true;
  byId('app-search').value = '';
  filterApps('');
}

function openOverlay(id) {
  closeOverlays();
  const overlay = byId(id);
  if (!overlay) return;
  overlay.hidden = false;
  scrim.hidden = id === 'control-panel';
  if (id === 'app-menu') byId('app-search').focus();
}

function focusWindow(win) {
  windows.forEach(candidate => candidate.classList.remove('active'));
  win.classList.add('active');
  win.classList.remove('minimized');
  win.style.zIndex = String(++highestZ);
}

function openWindow(name) {
  closeOverlays();
  const win = byId(`window-${name}`);
  if (!win) return;
  const wasHidden = win.hidden;
  win.hidden = false;
  focusWindow(win);
  if (wasHidden) win.classList.remove('reopening');
  if (name === 'settings') renderSettings(byId('settings-page').dataset.page || 'network');
  if (name === 'files') renderFiles();
  if (name === 'notepad') { refreshNotepadFiles(); if (!notepadLoaded) loadNotepadFile('Documents/Notes.txt'); setTimeout(() => byId('notepad-editor').focus(), 0); }
  if (name === 'terminal') setTimeout(() => terminalInput.focus(), 0);
}

function filterApps(query) {
  const normalized = query.trim().toLowerCase();
  document.querySelectorAll('.app-item').forEach(item => {
    item.hidden = normalized.length > 0 && !item.dataset.name.toLowerCase().includes(normalized);
  });
}

function updateClock() {
  byId('clock').textContent = new Intl.DateTimeFormat(undefined, { hour: 'numeric', minute: '2-digit', hour12: true }).format(new Date()).replace(/\s/g, '');
}
updateClock();
setInterval(updateClock, 15000);
applyPrefs();

const settingPages = {
  network: { title: 'Network & Wi-Fi', subtitle: 'Manage your network connections', icon: '⌁', rows: [
    { title: 'Wi-Fi', desc: () => prefs.wifi ? 'On · no network connected' : 'Not connected', type: 'toggle', key: 'wifi' },
    { title: 'Ethernet', desc: () => prefs.ethernet ? 'Cable connected' : 'Cable unplugged', type: 'toggle', key: 'ethernet' },
    { title: 'VPN', desc: () => 'Not connected', type: 'action', action: 'VPN settings are ready to configure' },
    { title: 'Airplane mode', desc: () => 'Turn off wireless connections', type: 'toggle', key: 'airplane' }
  ] },
  bluetooth: { title: 'Bluetooth', subtitle: 'Pair and manage nearby devices', icon: 'ᛒ', rows: [
    { title: 'Bluetooth', desc: () => prefs.bluetooth ? 'On · no devices connected' : 'Not connected', type: 'toggle', key: 'bluetooth' },
    { title: 'Paired devices', desc: () => 'No devices paired', type: 'action', action: 'No paired devices' },
    { title: 'Nearby devices', desc: () => 'Device discovery is simulated', type: 'action', action: 'No nearby devices found' }
  ] },
  display: { title: 'Display', subtitle: 'Resolution, scale and night light', icon: '▣', rows: [
    { title: 'Interface scale', desc: () => `${prefs.scale}%`, type: 'range', key: 'scale', min: 85, max: 115, step: 5 },
    { title: 'Resolution', desc: () => '1920 × 1080 · simulated', type: 'action', action: 'Resolution controls are preview-only' },
    { title: 'Refresh rate', desc: () => '60 Hz · simulated', type: 'action', action: 'Refresh rate controls are preview-only' },
    { title: 'Night light', desc: () => prefs.nightLight ? 'On' : 'Off', type: 'toggle', key: 'nightLight' }
  ] },
  sound: { title: 'Sound', subtitle: 'Output, input and volume', icon: '◖', rows: [
    { title: 'Output volume', desc: () => `${prefs.volume}%`, type: 'range', key: 'volume', min: 0, max: 100, step: 1 },
    { title: 'Output device', desc: () => 'Built-in speakers', type: 'action', action: 'Built-in speakers selected' },
    { title: 'Input device', desc: () => 'Built-in microphone', type: 'action', action: 'Built-in microphone selected' },
    { title: 'Alert sounds', desc: () => 'Enabled', type: 'toggle', key: 'sounds' }
  ] },
  power: { title: 'Power & Battery', subtitle: 'Battery and power behavior', icon: '◉', rows: [
    { title: 'Power mode', desc: () => prefs.powerMode, type: 'select', key: 'powerMode', options: ['Balanced', 'Power saver', 'Performance'] },
    { title: 'Screen off', desc: () => prefs.screenOff, type: 'select', key: 'screenOff', options: ['Never', 'After 5 minutes', 'After 10 minutes', 'After 30 minutes'] },
    { title: 'Suspend', desc: () => prefs.suspend, type: 'select', key: 'suspend', options: ['Never', 'After 15 minutes', 'After 30 minutes', 'After 1 hour'] },
    { title: 'Battery percentage', desc: () => '51% · simulated', type: 'action', action: 'Battery status is simulated' }
  ] },
  appearance: { title: 'Appearance', subtitle: 'Make tDE feel like yours', icon: '◐', rows: [
    { title: 'Colour theme', desc: () => prefs.theme === 'dark' ? 'Dark' : 'Light', type: 'select', key: 'theme', options: ['dark', 'light'] },
    { title: 'Accent colour', desc: () => prefs.accent[0].toUpperCase() + prefs.accent.slice(1), type: 'select', key: 'accent', options: ['magenta', 'violet', 'blue', 'teal'] },
    { title: 'Wallpaper style', desc: () => ({ moonlight: 'Moonlight', aurora: 'Aurora', dusk: 'Dusk' })[prefs.wallpaper], type: 'select', key: 'wallpaper', options: ['moonlight', 'aurora', 'dusk'] },
    { title: 'Acrylic blur', desc: () => `${prefs.blur}px`, type: 'range', key: 'blur', min: 0, max: 40, step: 2 },
    { title: 'Animation speed', desc: () => `${prefs.animation}%`, type: 'range', key: 'animation', min: 0, max: 100, step: 5 }
  ] },
  about: { title: 'About tDE', subtitle: 'Desktop environment information', icon: 'ⓘ', rows: [
    { title: 'Operating system', desc: () => 'techOS · Debian-based', type: 'info' },
    { title: 'Desktop environment', desc: () => 'techDesktopEnvironment (tDE)', type: 'info' },
    { title: 'Interface toolkit', desc: () => 'Qt 6 · Qt Quick', type: 'info' },
    { title: 'Display protocol', desc: () => 'Wayland-first', type: 'info' },
    { title: 'Project status', desc: () => 'Early development', type: 'info' }
  ] }
};

function controlFor(row) {
  if (row.type === 'toggle') {
    const on = row.key === 'airplane' ? Boolean(prefs.airplane) : Boolean(prefs[row.key]);
    return `<button class="toggle ${on ? 'on' : ''}" data-setting-toggle="${row.key}" aria-label="Toggle ${row.title}" aria-pressed="${on}"><i></i></button>`;
  }
  if (row.type === 'range') return `<label class="setting-range"><input type="range" data-setting-range="${row.key}" min="${row.min}" max="${row.max}" step="${row.step}" value="${prefs[row.key]}"><span>${row.desc()}</span></label>`;
  if (row.type === 'select') return `<select class="setting-select" data-setting-select="${row.key}" aria-label="${row.title}">${row.options.map(option => `<option value="${option}" ${String(prefs[row.key] ?? row.options[0]) === option ? 'selected' : ''}>${option[0].toUpperCase() + option.slice(1)}</option>`).join('')}</select>`;
  if (row.type === 'action') return '<button class="row-action" aria-label="Open setting">›</button>';
  return '<span class="row-chevron">·</span>';
}

function renderSettings(page) {
  const config = settingPages[page] || settingPages.network;
  const panel = byId('settings-page');
  panel.dataset.page = page;
  document.querySelectorAll('.settings-nav').forEach(button => button.classList.toggle('selected', button.dataset.settingsPage === page));
  panel.innerHTML = `<div class="settings-page-head"><span class="settings-page-icon">${config.icon}</span><div><h2>${config.title}</h2><p>${config.subtitle}</p></div></div>${config.rows.map((row,index) => `<div class="settings-row"><span class="row-icon">${['⌁','▤','▱','⌖'][index%4]}</span><div class="setting-copy"><b>${row.title}</b><small>${row.desc()}</small></div>${controlFor(row)}</div>`).join('')}`;
  panel.querySelectorAll('.setting-range input').forEach(input => input.addEventListener('input', () => {
    prefs[input.dataset.settingRange] = Number(input.value); savePrefs(); applyPrefs();
    const row = input.closest('.settings-row');
    const rowData = config.rows.find(item => item.key === input.dataset.settingRange);
    row.querySelector('.setting-copy small').textContent = rowData.desc();
    input.nextElementSibling.textContent = rowData.desc();
  }));
  panel.querySelectorAll('[data-setting-toggle]').forEach(button => button.addEventListener('click', () => {
    const key = button.dataset.settingToggle;
    prefs[key] = !prefs[key];
    if (key === 'airplane' && prefs.airplane) { prefs.wifi = false; prefs.bluetooth = false; }
    savePrefs(); applyPrefs(); renderSettings(page);
    panel.querySelector(`[data-setting-toggle="${key}"]`)?.focus({ preventScroll: true });
  }));
  panel.querySelectorAll('[data-setting-select]').forEach(select => select.addEventListener('change', () => {
    prefs[select.dataset.settingSelect] = select.value; savePrefs(); applyPrefs(); renderSettings(page);
    showToast(`${config.title} updated`);
  }));
  panel.querySelectorAll('.row-action').forEach((button,index) => button.addEventListener('click', () => showToast(config.rows[index].action)));
}

function syncQuickTile(button, key, enabled) {
  const card = button.closest('.quick-tile');
  if (!card) return;
  card.classList.toggle('is-on', enabled);
  const copy = card.querySelector('small');
  const states = { wifi: enabled ? 'On · no network' : 'Not connected', bluetooth: enabled ? 'On · no devices' : 'Not connected', ethernet: enabled ? 'Cable connected' : 'Cable unplugged' };
  if (copy) copy.textContent = states[key];
}

function showLockScreen() {
  let screen = byId('tde-lock-screen');
  if (!screen) {
    screen = document.createElement('section');
    screen.id = 'tde-lock-screen';
    screen.className = 'tde-lock-screen';
    screen.setAttribute('role', 'dialog');
    screen.setAttribute('aria-label', 'Locked tDE session');
    screen.innerHTML = `
      <div class="lock-wallpaper" aria-hidden="true"></div>
      <div class="lock-top"><span class="lock-brand"><i></i><b>tDE</b></span><span class="lock-status">● &nbsp; SESSION LOCKED</span></div>
      <div class="lock-center">
        <div class="lock-orb" aria-hidden="true"><span></span></div>
        <div class="lock-time" id="lock-time">--:--</div>
        <div class="lock-date" id="lock-date"></div>
        <div class="lock-user"><span class="lock-avatar">T</span><span><b>Tech Entertainment</b><small>tDE Moonlight session</small></span></div>
        <button class="lock-unlock" id="lock-unlock"><span>Unlock desktop</span><b>↗</b></button>
        <p class="lock-hint">Your apps are still open, right where you left them.</p>
      </div>
      <div class="lock-bottom"><span>techDesktopEnvironment</span><span>Moonlight edition</span></div>`;
    document.body.append(screen);
    screen.querySelector('#lock-unlock').addEventListener('click', unlock);
    screen.addEventListener('keydown', event => { if (event.key === 'Enter' || event.key === ' ') { event.preventDefault(); unlock(); } });
  }
  screen.hidden = false;
  screen.classList.remove('unlocking');
  updateLockClock();
  if (window.tDELockClock) clearInterval(window.tDELockClock);
  window.tDELockClock = setInterval(updateLockClock, 15000);
  screen.querySelector('#lock-unlock').focus();
}
function updateLockClock() {
  const time = byId('lock-time'), date = byId('lock-date');
  if (!time || !date) return;
  const now = new Date();
  time.textContent = new Intl.DateTimeFormat(undefined, {hour:'2-digit', minute:'2-digit', hour12:false}).format(now);
  date.textContent = new Intl.DateTimeFormat(undefined, {weekday:'long', month:'long', day:'numeric'}).format(now);
}
function unlock() {
  const screen = byId('tde-lock-screen');
  if (!screen) return;
  screen.classList.add('unlocking');
  if (window.tDELockClock) clearInterval(window.tDELockClock);
  setTimeout(() => { screen.hidden = true; screen.classList.remove('unlocking'); }, 220);
}
function closeAllApps() {
  windows.forEach(win => { win.hidden = true; win.classList.remove('minimized', 'maximized', 'active'); win.style.zIndex = ''; });
  closeOverlays();
  showToast('All tDE app windows closed');
}
function shutdownApp() {
  closeAllApps();
  if (window.tDEAndroid && typeof window.tDEAndroid.exitApp === 'function') {
    window.tDEAndroid.exitApp();
    return;
  }
  const screen = document.createElement('section');
  screen.className = 'tde-exit-screen';
  screen.innerHTML = '<div class="exit-mark"><i></i><b>tDE</b></div><h1>tDE is closed</h1><p>You can leave this page or return to the desktop.</p><button id="exit-return">Return to desktop</button>';
  screen.querySelector('#exit-return').addEventListener('click', () => { screen.remove(); openWindow('about'); });
  document.body.append(screen);
}

document.addEventListener('click', event => {
  const openTarget = event.target.closest('[data-open]');
  if (openTarget) {
    const destination = openTarget.dataset.open;
    if (destination === 'users') openOverlay('users-menu'); else openWindow(destination);
    return;
  }
  const app = event.target.closest('.app-item');
  if (app) { openWindow(app.dataset.app); return; }
  if (event.target.closest('#launcher-button')) { if (!byId('app-menu').hidden) closeOverlays(); else openOverlay('app-menu'); return; }
  if (event.target.closest('#status-button')) { if (!byId('control-panel').hidden) closeOverlays(); else openOverlay('control-panel'); return; }
  if (event.target.closest('#power-button') || event.target.closest('[data-open-power]')) { if (!byId('power-menu').hidden) closeOverlays(); else openOverlay('power-menu'); return; }
  if (event.target.closest('#app-menu-close') || event.target.closest('[data-close-overlay]') || event.target === scrim) { closeOverlays(); return; }
  if (event.target.closest('[data-power-back]')) { byId('power-logout').hidden = true; byId('power-main').hidden = false; return; }
  if (event.target.closest('[data-power-action="Log out"]') && !byId('power-logout').hidden) {
    closeAllApps();
    openWindow('about');
    showToast('Signed out of the current tDE session');
    return;
  }
  if (event.target.closest('[data-power-action="Log out"]')) { byId('power-main').hidden = true; byId('power-logout').hidden = false; return; }
  const powerAction = event.target.closest('[data-power-action]');
  if (powerAction) {
    const action = powerAction.dataset.powerAction;
    closeOverlays();
    if (action === 'Restart') { closeAllApps(); showToast('Restarting tDE…'); setTimeout(() => window.location.reload(), 250); return; }
    if (action === 'Shutdown') { shutdownApp(); return; }
    if (action === 'Lock screen' || action === 'Suspend') { showLockScreen(); return; }
    if (action === 'Close all apps' || action === 'Hibernate') { closeAllApps(); return; }
    return;
  }
  const tile = event.target.closest('[data-toggle-tile]');
  if (tile) {
    const key = tile.dataset.toggleTile;
    if (key === 'project') { showToast('Wireless display is not available in this demo'); return; }
    prefs[key] = !prefs[key]; savePrefs(); applyPrefs(); return;
  }
  const tileMore = event.target.closest('.tile-more');
  if (tileMore) { showToast(`${tileMore.closest('.quick-tile').querySelector('.tile-copy b').textContent} options`); return; }
  const settingsLink = event.target.closest('[data-settings-page]');
  if (settingsLink) { renderSettings(settingsLink.dataset.settingsPage); return; }
  const action = event.target.closest('[data-window-action]');
  if (action) {
    const win = action.closest('.window');
    if (action.dataset.windowAction === 'close') win.hidden = true;
    if (action.dataset.windowAction === 'minimize') win.classList.add('minimized');
    if (action.dataset.windowAction === 'maximize') { win.classList.toggle('maximized'); action.textContent = win.classList.contains('maximized') ? '▢' : '□'; }
    return;
  }
  const windowBody = event.target.closest('.window');
  if (windowBody) focusWindow(windowBody);
  if (event.target.closest('#notifications')) showToast('You’re all caught up');
});

byId('app-search').addEventListener('input', event => filterApps(event.target.value));
byId('app-search').addEventListener('keydown', event => {
  if (event.key === 'Enter') { const first = [...document.querySelectorAll('.app-item')].find(item => !item.hidden); if (first) openWindow(first.dataset.app); }
});
document.querySelector('.settings-search input').addEventListener('input', event => {
  const query = event.target.value.trim().toLowerCase();
  document.querySelectorAll('.settings-nav').forEach(button => { button.hidden = query && !button.textContent.toLowerCase().includes(query); });
});

windows.forEach(win => {
  win.addEventListener('pointerdown', () => focusWindow(win));
  const handle = win.querySelector('[data-drag-handle]');
  handle.addEventListener('pointerdown', event => {
    if (event.target.closest('button') || win.classList.contains('maximized')) return;
    const bounds = win.getBoundingClientRect();
    const deltaX = event.clientX - bounds.left, deltaY = event.clientY - bounds.top;
    handle.setPointerCapture(event.pointerId);
    const move = moveEvent => { win.style.left = `${Math.max(4, Math.min(innerWidth - 80, moveEvent.clientX - deltaX))}px`; win.style.top = `${Math.max(4, Math.min(innerHeight - 70, moveEvent.clientY - deltaY))}px`; win.style.transform = 'none'; };
    const stop = () => { handle.removeEventListener('pointermove', move); handle.removeEventListener('pointerup', stop); handle.removeEventListener('pointercancel', stop); };
    handle.addEventListener('pointermove', move); handle.addEventListener('pointerup', stop); handle.addEventListener('pointercancel', stop);
  });
});

document.addEventListener('keydown', event => {
  if (event.key === 'Escape') closeOverlays();
  if ((event.metaKey || event.ctrlKey) && event.key.toLowerCase() === 'a') { event.preventDefault(); openOverlay('app-menu'); }
});
document.querySelectorAll('.dock-app[data-open]').forEach(button => button.addEventListener('contextmenu', event => { event.preventDefault(); showToast(`${button.getAttribute('aria-label')} · running application`); }));

const terminalHistory = [];
let historyIndex = 0;
const terminalForm = byId('terminal-form');
const terminalInput = byId('terminal-input');
const terminalOutput = byId('terminal-output');
const commandHelp = 'Available commands:\n  help              Show this list\n  clear, cls        Clear the screen\n  fastfetch         Show system information\n  neofetch          Alias for fastfetch\n  ls [folder]       List files and folders\n  cd [folder]       Open a folder (use .. to go up)\n  cat [file]        Read a sample text file\n  mkdir [folder]    Create a virtual folder\n  touch [file]      Create a virtual file\n  pwd               Show the current location\n  whoami            Show the demo user\n  date              Show the current date and time\n  echo [text]       Print text\n  uname -a          Show system information\n  settings          Open tSettings\n  open [app]        Open Firefox, tFiles, tNotepad, or Settings';

function fastfetchOutput() {
  const logo = [
    '       .-----------------------.',
    '      /  tDE                  - |',
    '     |                           |',
    '     |                           |',
    '     |                           |',
    '     |                      .----+---.',
    '     |                    .\'          `.',
    '     |                   /              \\',
    '      \\________________(                )',
    '                          \\              /',
    '                           `.          .\'',
    '                             `-..__..-`'
  ];
  const system = [
    'user@techos',
    '------------------------------',
    'OS: techOS (Debian-based) x86_64',
    'Host: tDE Moonlight · Web demo',
    'Kernel: Linux · simulated',
    'Uptime: 2 hours, 14 mins',
    'Packages: 1,842 (simulated)',
    'Shell: tDE Terminal',
    `Resolution: ${screen.width}x${screen.height}`,
    'DE: tDE Moonlight',
    'WM: tDE Compositor (simulated)',
    `Theme: ${prefs.theme} · ${prefs.accent}`,
    'Icons: tDE Moonlight',
    'CPU: Browser sandbox',
    'GPU: Browser graphics',
    'Memory: Browser-managed'
  ];
  return { logo, system };
}

function addTerminalLine(command, output = '') {
  if (command) {
    const line = document.createElement('div');
    line.className = 'terminal-line';
    const prompt = document.createElement('span'); prompt.className = 'terminal-prompt'; prompt.textContent = 'user@techos';
    const cwd = document.createElement('b'); cwd.textContent = `:${terminalCwd.length ? `~/${terminalCwd.join('/')}` : '~'}$ `;
    const typed = document.createElement('span'); typed.textContent = command;
    line.append(prompt, cwd, typed); terminalOutput.append(line);
  }
  if (output) {
    const result = document.createElement('pre');
    result.className = 'terminal-result';
    if (command && /^(fastfetch|neofetch)$/i.test(command.trim())) {
      result.classList.add('fastfetch-result');
      const { logo, system } = output;
      const rows = Math.max(logo.length, system.length);
      for (let index = 0; index < rows; index++) {
        const art = document.createElement('span'); art.className = 'fastfetch-logo'; art.textContent = (logo[index] || '').padEnd(36);
        const info = document.createElement('span'); info.className = 'fastfetch-info'; info.textContent = system[index] || '';
        result.append(art, document.createTextNode('  '), info);
        if (index < rows - 1) result.append(document.createTextNode('\n'));
      }
    } else result.textContent = output;
    terminalOutput.append(result);
  }
  terminalOutput.scrollTop = terminalOutput.scrollHeight;
}

let terminalCwd = [];
function runTerminalCommand(raw) {
  const command = raw.trim();
  if (!command) return;
  terminalHistory.push(command); historyIndex = terminalHistory.length;
  const [name, ...args] = command.split(/\s+/);
  const argText = command.slice(name.length).trim();
  let output = '';
  switch (name.toLowerCase()) {
    case 'help': output = commandHelp; break;
    case 'clear': case 'cls': terminalOutput.replaceChildren(); return;
    case 'pwd': output = `/home/tech${terminalCwd.length ? `/${terminalCwd.join('/')}` : ''}`; break;
    case 'whoami': output = 'tech'; break;
    case 'date': output = new Date().toString(); break;
    case 'echo': output = argText; break;
    case 'neofetch': case 'fastfetch': output = fastfetchOutput(); break;
    case 'uname': output = args[0] === '-a' ? 'techOS 1.0.0 (Wayland) x86_64 GNU/Linux · simulated' : 'techOS'; break;
    case 'uptime': output = 'up 2 hours, 14 minutes · simulated'; break;
    case 'settings': openWindow('settings'); return;
    case 'cat': {
      const file = getFsEntry(resolveTerminalPath(argText));
      output = !argText ? 'cat: missing file name' : file?.type === 'file' ? file.content : `cat: ${argText}: No such file`;
      break;
    }
    case 'mkdir': {
      const parent = getFsNode(terminalCwd);
      if (!argText) output = 'mkdir: missing folder name';
      else if (parent[argText]) output = `mkdir: ${argText}: already exists`;
      else { parent[argText] = {}; output = ''; }
      if (!byId('window-files').hidden) renderFiles();
      break;
    }
    case 'touch': {
      const parent = getFsNode(terminalCwd);
      if (!argText) output = 'touch: missing file name';
      else if (!parent[argText]) parent[argText] = { type: 'file', content: '' };
      if (!byId('window-files').hidden) renderFiles();
      break;
    }
    case 'open': {
      const apps = { firefox: 'browser', web: 'browser', browser: 'browser', files: 'files', tfiles: 'files', notepad: 'notepad', tnotepad: 'notepad', notes: 'notepad', settings: 'settings', terminal: 'terminal', about: 'about' };
      const appName = apps[argText.toLowerCase()];
      if (appName) { addTerminalLine(command); openWindow(appName); return; }
      output = `open: unknown app: ${argText || '(missing name)'} · try firefox, tFiles, tNotepad, or settings`; break;
    }
    case 'ls': {
      const folder = argText ? resolveTerminalPath(argText) : terminalCwd;
      const entries = getFsNode(folder);
      output = entries ? Object.entries(entries).map(([label, item]) => `${item.type !== 'file' ? `${label}/` : label}`).join('  ') || '(empty directory)' : `ls: cannot access '${argText}': No such folder`;
      break;
    }
    case 'cd': {
      const destination = argText || '~';
      const next = resolveTerminalPath(destination);
      if (getFsNode(next)) { terminalCwd = next; addTerminalLine(command); return; }
      output = `cd: no such directory: ${destination}`; break;
    }
    default: output = `${name}: command not found · type help to see available commands`;
  }
  addTerminalLine(command, output);
}

terminalForm.addEventListener('submit', event => {
  event.preventDefault();
  runTerminalCommand(terminalInput.value);
  terminalInput.value = '';
});
terminalInput.addEventListener('keydown', event => {
  if (event.key === 'ArrowUp') { event.preventDefault(); historyIndex = Math.max(0, historyIndex - 1); terminalInput.value = terminalHistory[historyIndex] || ''; }
  if (event.key === 'ArrowDown') { event.preventDefault(); historyIndex = Math.min(terminalHistory.length, historyIndex + 1); terminalInput.value = terminalHistory[historyIndex] || ''; }
});

// Small, read-only virtual home tree shared with tFiles.
const virtualFs = {
  Desktop: { 'Welcome.txt': { type: 'file', content: 'Welcome to tDE Moonlight.' } },
  Documents: { 'Projects': { 'techOS': { 'README.txt': { type: 'file', content: 'techOS is the operating system. tDE is the desktop environment.' }, 'Roadmap.txt': { type: 'file', content: 'Wayland-first · Qt 6 · modular desktop' } } }, 'Notes.txt': { type: 'file', content: 'A familiar desktop, made for Linux.' } },
  Downloads: { 'tDE-Moonlight.tar.gz': { type: 'file', content: 'Archive · 24.8 MB' }, 'Wallpaper.svg': { type: 'file', content: 'SVG image · Moonlight wallpaper' } },
  Pictures: { 'Wallpapers': { 'Moonlight.svg': { type: 'file', content: 'Current desktop wallpaper' } }, 'Mockups': { 'Desktop.png': { type: 'file', content: 'Desktop interface mockup' }, 'ControlPanel.png': { type: 'file', content: 'Control panel mockup' } } },
  Videos: { 'tDE Preview.mp4': { type: 'file', content: 'Video · 02:31' } },
  Music: { 'Ambient.ogg': { type: 'file', content: 'Audio · 03:42' } }
};

let currentNotePath = 'Documents/Notes.txt';
let notepadLoaded = false;
function noteFiles(node = virtualFs, parts = []) {
  return Object.entries(node).flatMap(([name, item]) => item.type === 'file'
    ? (/\.(txt|md)$/i.test(name) ? [{ path: [...parts, name].join('/'), item }] : [])
    : noteFiles(item, [...parts, name]));
}
function refreshNotepadFiles() {
  const select = byId('notepad-open');
  if (!select) return;
  const selected = currentNotePath;
  select.replaceChildren(new Option('Choose a text file…', ''));
  noteFiles().forEach(({ path }) => select.add(new Option(path, path)));
  select.value = noteFiles().some(file => file.path === selected) ? selected : '';
}
function loadNotepadFile(path) {
  const item = getFsEntry(path.split('/'));
  if (!item || item.type !== 'file') return;
  currentNotePath = path;
  notepadLoaded = true;
  byId('notepad-editor').value = item.content || '';
  byId('notepad-file-name').textContent = path.split('/').pop();
  byId('notepad-open').value = path;
  updateNotepadCount();
  byId('notepad-status').textContent = `Opened ${path}`;
}
function updateNotepadCount() {
  const count = byId('notepad-editor').value.length;
  byId('notepad-count').textContent = `${count} character${count === 1 ? '' : 's'}`;
}
function persistVirtualText(path, content) {
  let node = virtualFs;
  const parts = path.split('/');
  for (const part of parts.slice(0, -1)) node = node[part] ||= {};
  node[parts.at(-1)] = { type: 'file', content };
  try {
    const saved = JSON.parse(localStorage.getItem('tde-notepad-files') || '{}');
    saved[path] = content;
    localStorage.setItem('tde-notepad-files', JSON.stringify(saved));
  } catch { /* Saving still updates the current virtual file. */ }
}
try {
  const saved = JSON.parse(localStorage.getItem('tde-notepad-files') || '{}');
  for (const [path, content] of Object.entries(saved)) persistVirtualText(path, String(content));
} catch { /* Use the sample files when saved notes are unavailable. */ }
byId('notepad-editor').addEventListener('input', () => { updateNotepadCount(); byId('notepad-status').textContent = 'Unsaved changes'; });
byId('notepad-open').addEventListener('change', event => { if (event.target.value) loadNotepadFile(event.target.value); });
byId('notepad-new').addEventListener('click', () => {
  currentNotePath = null;
  notepadLoaded = true;
  byId('notepad-editor').value = '';
  byId('notepad-file-name').textContent = 'Untitled.txt';
  byId('notepad-open').value = '';
  byId('notepad-status').textContent = 'New note';
  updateNotepadCount();
  byId('notepad-editor').focus();
});
byId('notepad-save').addEventListener('click', () => {
  if (!currentNotePath) {
    const dir = getFsEntry(['Documents']);
    let name = 'Untitled.txt', suffix = 2;
    while (dir[name]) name = `Untitled ${suffix++}.txt`;
    currentNotePath = `Documents/${name}`;
  }
  persistVirtualText(currentNotePath, byId('notepad-editor').value);
  byId('notepad-file-name').textContent = currentNotePath.split('/').pop();
  refreshNotepadFiles();
  byId('notepad-open').value = currentNotePath;
  byId('notepad-status').textContent = `Saved ${currentNotePath}`;
  if (!byId('window-files').hidden) renderFiles();
  showToast('Note saved');
});
let filesPath = [];
const filesBackHistory = [];
const filesForwardHistory = [];
let filesPlace = 'Home';

function resolveTerminalPath(path) {
  let parts = path.startsWith('/') ? path.replace(/^\/home\/tech\/?/, '').split('/').filter(Boolean) : [...terminalCwd, ...path.split('/').filter(Boolean)];
  if (path === '~' || path === '/home/tech') parts = [];
  const out = [];
  for (const part of parts) { if (part === '..') out.pop(); else if (part !== '.' && part !== '~') out.push(part); }
  return out;
}
function getFsNode(parts) {
  let node = virtualFs;
  for (const part of parts) { node = node?.[part]; if (!node || node.type === 'file') return null; }
  return node;
}
function getFsEntry(parts) { let node = virtualFs; for (const part of parts) node = node?.[part]; return node; }

function navigateFiles(nextPath, { history = true, place = 'Home' } = {}) {
  if (history && (filesPath.join('/') !== nextPath.join('/') || filesPlace !== place)) { filesBackHistory.push({ path: filesPath, place: filesPlace }); filesForwardHistory.length = 0; }
  filesPath = nextPath; filesPlace = place;
  renderFiles();
}

function renderFiles() {
  const grid = byId('file-grid');
  const query = byId('files-search').value.trim().toLowerCase();
  const special = ['Recent', 'Starred'].includes(filesPlace);
  const entries = special ? [['Welcome.txt', { type: 'file', content: 'Recently opened note' }], ['Documents', virtualFs.Documents], ['Pictures', virtualFs.Pictures]] : Object.entries(getFsNode(filesPath) || {});
  const filtered = entries.filter(([name]) => name.toLowerCase().includes(query));
  byId('file-empty').hidden = filtered.length !== 0;
  grid.replaceChildren();
  filtered.forEach(([name, item]) => {
    const button = document.createElement('button'); button.className = 'file-entry';
    const icon = document.createElement('span'); icon.className = item.type === 'dir' || !item.type ? 'folder-art' : 'document-art';
    if (icon.className === 'folder-art') icon.innerHTML = '<i></i>'; else icon.textContent = item.name?.endsWith?.('.svg') ? '◇' : '▤';
    const label = document.createElement('span'); label.className = 'file-entry-name'; label.textContent = name;
    button.append(icon, label);
    button.addEventListener('click', () => {
      if (item.type === 'dir' || !item.type) navigateFiles([...filesPath, name], { place: 'Home' });
      else showToast(`${name} · ${item.content || 'Preview opened'}`);
    });
    grid.append(button);
  });
  const breadcrumb = byId('files-breadcrumbs'); breadcrumb.replaceChildren();
  const crumbs = filesPath.length ? ['Home', ...filesPath] : [filesPlace];
  crumbs.forEach((name, index) => {
    if (index) { const sep = document.createElement('span'); sep.className = 'crumb-separator'; sep.textContent = '›'; breadcrumb.append(sep); }
    const button = document.createElement('button'); button.className = 'crumb'; button.textContent = name;
    button.addEventListener('click', () => {
      if (['Computer', 'Recent', 'Starred'].includes(name)) navigateFiles([], { place: name });
      else navigateFiles(filesPath.slice(0, index), { place: 'Home' });
    });
    breadcrumb.append(button);
  });
  document.querySelectorAll('[data-files-place]').forEach(button => button.classList.toggle('selected', button.dataset.filesPlace === filesPlace));
  byId('files-back').disabled = filesBackHistory.length === 0;
  byId('files-forward').disabled = filesForwardHistory.length === 0;
  byId('files-up').disabled = filesPath.length === 0 || special;
}

byId('files-back').addEventListener('click', () => {
  const prior = filesBackHistory.pop(); if (!prior) return;
  filesForwardHistory.push({ path: filesPath, place: filesPlace }); filesPath = prior.path; filesPlace = prior.place; renderFiles();
});
byId('files-forward').addEventListener('click', () => {
  const next = filesForwardHistory.pop(); if (!next) return;
  filesBackHistory.push({ path: filesPath, place: filesPlace }); filesPath = next.path; filesPlace = next.place; renderFiles();
});
byId('files-up').addEventListener('click', () => { if (filesPath.length) navigateFiles(filesPath.slice(0, -1), { place: 'Home' }); });
byId('files-search').addEventListener('input', renderFiles);
document.querySelectorAll('[data-files-place]').forEach(button => button.addEventListener('click', () => {
  if (button.dataset.filesPlace === 'Computer') navigateFiles([], { place: 'Computer' });
  else navigateFiles([], { place: button.dataset.filesPlace });
}));
renderFiles();
