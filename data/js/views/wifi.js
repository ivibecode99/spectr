Views.wifi = {
    title: 'Wi-Fi',
    sub: 'Access point discovery & analysis',
    async render(root) {
        const aps = await API.wifiAps();
        root.innerHTML = `
            <div class="search-bar">
                <input id="wifi-search" placeholder="Filter by SSID, BSSID, vendor…">
                <button onclick="Views.wifi.clearAll()" class="danger">Clear table</button>
            </div>
            ${aps.length ? renderApTable(aps) : emptyState('No access points observed yet. A scan runs every few seconds.')}
        `;
        wireSearch('wifi-search', '#ap-table tbody tr');
    },
    async clearAll() {
        if (!confirmAction('Clear all observed Wi-Fi access points from the table?')) return;
        await API.wifiClear();
        renderRoute();
    },
    async toggleFav(bssid, cur) { await API.wifiFavorite(bssid, !cur); renderRoute(); },
    async toggleIgn(bssid, cur) { await API.wifiIgnore(bssid, !cur); renderRoute(); },
};

function renderApTable(aps) {
    aps.sort((a, b) => b.rssi - a.rssi);
    let html = '<table id="ap-table"><thead><tr><th>SSID</th><th>BSSID</th><th>Ch</th><th>RSSI</th><th>Security</th><th>Vendor</th><th>Class</th><th>Flags</th><th></th></tr></thead><tbody>';
    for (const ap of aps) {
        const search = [ap.ssid, ap.bssid, ap.vendor, ap.class].join(' ');
        let flags = '';
        if (ap.hidden) flags += badge('hidden', 'muted') + ' ';
        if (ap.evilTwinSuspect) flags += badge('evil-twin?', 'alert') + ' ';
        else if (ap.duplicateSuspect) flags += badge('dup-ssid', 'warn') + ' ';
        if (ap.deauthAlert) flags += badge('deauth burst', 'alert') + ' ';
        html += `<tr data-search="${escapeHtml(search.toLowerCase())}" style="cursor:pointer" onclick="apDetail('${ap.bssid}')">
            <td>${ap.hidden ? '<em>(hidden)</em>' : escapeHtml(ap.ssid)} ${ap.favorite ? '★' : ''}</td>
            <td class="mono">${ap.bssid}</td>
            <td>${ap.channel}</td>
            <td class="mono">${ap.rssi} dBm</td>
            <td>${escapeHtml(encTypeName(ap.encType))}</td>
            <td>${escapeHtml(ap.vendor || '—')}</td>
            <td>${confidenceBadge(ap.confidence)} ${escapeHtml(ap.class)}</td>
            <td>${flags}</td>
            <td onclick="event.stopPropagation()">
                <button class="icon-btn" onclick="Views.wifi.toggleFav('${ap.bssid}', ${ap.favorite})">${ap.favorite ? '★' : '☆'}</button>
                <button class="icon-btn" onclick="Views.wifi.toggleIgn('${ap.bssid}', ${ap.ignored})">${ap.ignored ? '🚫' : '◌'}</button>
            </td>
        </tr>`;
    }
    html += '</tbody></table>';
    return html;
}

async function apDetail(bssid) {
    const aps = await API.wifiAps();
    const ap = aps.find(a => a.bssid === bssid);
    if (!ap) return;
    openDrawer(`
        <h2 style="margin-top:0;">${ap.hidden ? '(hidden network)' : escapeHtml(ap.ssid)}</h2>
        ${kv([
            ['BSSID', ap.bssid],
            ['Channel', ap.channel],
            ['RSSI', ap.rssi + ' dBm'],
            ['Security', encTypeName(ap.encType)],
            ['Vendor', ap.vendor || 'Unknown'],
            ['Class', confidenceBadge(ap.confidence) + ' ' + escapeHtml(ap.class)],
            ['Beacons seen', ap.beaconCount],
            ['Probe responses', ap.probeRespCount],
            ['Deauth frames', ap.deauthCount],
        ])}
        <h3>Signal History</h3>
        ${sparkline(ap.rssiHistory, 330, 60)}
        <h3>Note</h3>
        <textarea id="ap-note" rows="2">${escapeHtml(ap.note || '')}</textarea>
        <button class="primary" style="margin-top:8px;" onclick="saveApNote('${ap.bssid}')">Save note</button>
    `);
}

async function saveApNote(bssid) {
    const note = document.getElementById('ap-note').value;
    await API.wifiNote(bssid, note);
    toast('Note saved');
}
