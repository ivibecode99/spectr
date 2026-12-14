const BASELINE_KEY = 'spectr_baseline_v1';

Views.security = {
    title: 'Security',
    sub: 'Overview, baseline comparison & incident export',
    async render(root) {
        const [dash, aps, bles] = await Promise.all([API.dashboard(), API.wifiAps(), API.bleDevices()]);
        const baseline = loadBaseline();
        const diff = baseline ? compareBaseline(baseline, aps, bles) : null;

        root.innerHTML = `
            <div class="grid cols-3" style="margin-bottom:14px;">
                <div class="card stat"><div class="value">${dash.wifiApCount + dash.bleDeviceCount}</div><div class="label">Total Devices Tracked</div></div>
                <div class="card stat"><div class="value">${dash.hiddenApCount + dash.evilTwinSuspectCount + dash.trackerSuspectCount}</div><div class="label">Flagged Items</div></div>
                <div class="card stat"><div class="value">${dash.eventCount}</div><div class="label">Logged Events</div></div>
            </div>
            <div class="card" style="margin-bottom:14px;">
                <div class="row between">
                    <h2>Baseline Comparison</h2>
                    <div class="row">
                        <button onclick="setBaseline()">Set current state as baseline</button>
                        ${baseline ? '<button class="danger" onclick="clearBaseline()">Clear baseline</button>' : ''}
                    </div>
                </div>
                ${baseline
                    ? `<p class="sub">Baseline set ${new Date(baseline.at).toLocaleString()}</p>` + renderDiff(diff)
                    : emptyState('No baseline set. Set one after confirming the environment looks normal, then revisit this tab to see what changed.')}
            </div>
            <div class="card">
                <h2>Incident Export</h2>
                <p class="sub">Download the full event log as a report for sharing or recordkeeping.</p>
                <div class="row">
                    <a class="btn" href="/api/events/export.csv">Download CSV</a>
                    <a class="btn" href="/api/events/export.json">Download JSON</a>
                </div>
            </div>
        `;
    }
};

function loadBaseline() {
    try { return JSON.parse(localStorage.getItem(BASELINE_KEY)); } catch (_) { return null; }
}

function setBaseline() {
    Promise.all([API.wifiAps(), API.bleDevices()]).then(([aps, bles]) => {
        const baseline = { at: Date.now(), wifi: aps.map(a => a.bssid), ble: bles.map(b => b.addr) };
        localStorage.setItem(BASELINE_KEY, JSON.stringify(baseline));
        toast('Baseline saved');
        renderRoute();
    });
}

function clearBaseline() {
    localStorage.removeItem(BASELINE_KEY);
    renderRoute();
}

function compareBaseline(baseline, aps, bles) {
    const curWifi = new Set(aps.map(a => a.bssid));
    const curBle = new Set(bles.map(b => b.addr));
    const baseWifi = new Set(baseline.wifi);
    const baseBle = new Set(baseline.ble);
    return {
        newWifi: aps.filter(a => !baseWifi.has(a.bssid)),
        goneWifi: baseline.wifi.filter(b => !curWifi.has(b)),
        newBle: bles.filter(b => !baseBle.has(b.addr)),
        goneBle: baseline.ble.filter(a => !curBle.has(a)),
    };
}

function renderDiff(diff) {
    let html = '<div class="grid cols-2">';
    html += diffCol('New Wi-Fi APs', diff.newWifi.map(a => (a.hidden ? '(hidden)' : a.ssid) + ' — ' + a.bssid));
    html += diffCol('Wi-Fi APs No Longer Seen', diff.goneWifi);
    html += diffCol('New BLE Devices', diff.newBle.map(b => (b.name || '(no name)') + ' — ' + b.addr));
    html += diffCol('BLE Devices No Longer Seen', diff.goneBle);
    html += '</div>';
    return html;
}

function diffCol(title, items) {
    return `<div><h3>${title} (${items.length})</h3>${items.length ? '<ul>' + items.map(i => '<li class="mono" style="font-size:11.5px;">' + escapeHtml(i) + '</li>').join('') + '</ul>' : '<p class="sub">None</p>'}</div>`;
}
