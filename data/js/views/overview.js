Views.overview = {
    title: 'Overview',
    sub: 'Live dashboard',
    async render(root) {
        const [dash, sys] = await Promise.all([API.dashboard(), API.system()]);
        root.innerHTML = `
            <div class="grid cols-4" style="margin-bottom:14px;">
                ${statCard('Wi-Fi APs', dash.wifiApCount)}
                ${statCard('BLE Devices', dash.bleDeviceCount)}
                ${statCard('Security Events', dash.eventCount)}
                ${statCard('Monitoring', dash.monitoringEnabled ? 'ACTIVE' : 'PAUSED')}
            </div>
            <div class="grid cols-3" style="margin-bottom:14px;">
                ${statCard('Hidden APs', dash.hiddenApCount)}
                ${statCard('Evil-Twin Suspects', dash.evilTwinSuspectCount)}
                ${statCard('Tracker Suspects', dash.trackerSuspectCount)}
            </div>
            <div class="grid cols-2">
                <div class="card">
                    <h2>Channel Congestion (2.4GHz)</h2>
                    ${channelBars(ChChart(dash.channelCongestion))}
                </div>
                <div class="card">
                    <h2>System</h2>
                    ${kv([
                        ['Uptime', fmtUptime(dash.uptimeMs)],
                        ['Free Heap', (dash.freeHeap / 1024).toFixed(1) + ' KB'],
                        ['Firmware', sys.version],
                        ['Chip', sys.chipModel + ' rev' + sys.chipRevision],
                    ])}
                </div>
            </div>
            <div class="card" style="margin-top:14px;">
                <div class="row between"><h2>Recent Detections</h2><a href="#/logs">View all →</a></div>
                <div id="ov-recent"></div>
            </div>
        `;
        const events = await API.events(8);
        document.getElementById('ov-recent').innerHTML = events.length ? renderEventTable(events) : emptyState('No events yet');
    }
};

function ChChart(arr) { return arr || new Array(13).fill(0); }

function statCard(label, value) {
    return `<div class="card stat"><div class="value">${escapeHtml(String(value))}</div><div class="label">${escapeHtml(label)}</div></div>`;
}

function emptyState(msg) {
    return `<div class="empty-state"><div class="big">—</div>${escapeHtml(msg)}</div>`;
}

function sevBadge(sev) {
    const map = { alert: 'alert', warning: 'warn', notice: 'info', info: 'muted' };
    return badge(sev, map[sev] || 'muted');
}

function renderEventTable(events) {
    let html = '<table><thead><tr><th>Severity</th><th>Radio</th><th>Summary</th><th>Detail</th></tr></thead><tbody>';
    for (const e of events) {
        html += `<tr><td>${sevBadge(e.sev)}</td><td>${e.radio.toUpperCase()}</td><td>${escapeHtml(e.summary)}</td><td class="mono">${escapeHtml(e.detail)}</td></tr>`;
    }
    html += '</tbody></table>';
    return html;
}
