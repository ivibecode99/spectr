Views.intelligence = {
    title: 'Intelligence',
    sub: 'Device classification engine & custom signatures',
    async render(root) {
        const [aps, bles, sigs] = await Promise.all([API.wifiAps(), API.bleDevices(), API.signatures()]);
        const combined = [
            ...aps.map(a => ({ radio: 'wifi', id: a.bssid, label: a.hidden ? '(hidden)' : a.ssid, class: a.class, confidence: a.confidence, rssi: a.rssi })),
            ...bles.map(b => ({ radio: 'ble', id: b.addr, label: b.name || '(no name)', class: b.class, confidence: b.confidence, rssi: b.rssi })),
        ].filter(x => x.class !== 'Unknown' && x.class !== 'Wi-Fi Access Point');
        combined.sort((a, b) => ({ high: 0, medium: 1, low: 2, none: 3 }[a.confidence] - { high: 0, medium: 1, low: 2, none: 3 }[b.confidence]));

        root.innerHTML = `
            <div class="card" style="margin-bottom:14px;">
                <h2>Classified Devices</h2>
                ${combined.length ? renderClassTable(combined) : emptyState('Nothing classified yet — SPECTR only labels devices it has a signature match for.')}
            </div>
            <div class="card">
                <div class="row between"><h2>Custom Signatures</h2><button class="primary" onclick="showAddSig()">+ Add signature</button></div>
                ${sigs.length ? renderSigTable(sigs) : emptyState('No custom signatures defined.')}
            </div>
        `;
    }
};

function renderClassTable(rows) {
    let html = '<table><thead><tr><th>Radio</th><th>Device</th><th>ID</th><th>Class</th><th>Confidence</th><th>RSSI</th></tr></thead><tbody>';
    for (const r of rows) {
        html += `<tr><td>${r.radio.toUpperCase()}</td><td>${escapeHtml(r.label)}</td><td class="mono">${r.id}</td>
            <td>${escapeHtml(r.class)}</td><td>${confidenceBadge(r.confidence)}</td><td class="mono">${r.rssi} dBm</td></tr>`;
    }
    html += '</tbody></table>';
    return html;
}

function renderSigTable(sigs) {
    let html = '<table><thead><tr><th>Label</th><th>Radio</th><th>Match text</th><th>OUI</th><th></th></tr></thead><tbody>';
    for (const s of sigs) {
        html += `<tr><td>${escapeHtml(s.label)}</td><td>${s.radio}</td><td class="mono">${escapeHtml(s.matchSubstr || '—')}</td>
            <td class="mono">${s.hasOui ? s.oui : '—'}</td>
            <td><button class="icon-btn danger" onclick="delSig(${s.index})">Delete</button></td></tr>`;
    }
    html += '</tbody></table>';
    return html;
}

function showAddSig() {
    openDrawer(`
        <h2 style="margin-top:0;">New Custom Signature</h2>
        <div class="field"><label>Label</label><input id="sig-label" placeholder="e.g. My Lab ESP32"></div>
        <div class="field"><label>Radio</label>
            <select id="sig-radio"><option value="ble">Bluetooth LE</option><option value="wifi">Wi-Fi</option></select>
        </div>
        <div class="field"><label>Match text (name / SSID contains)</label><input id="sig-match" placeholder="optional"></div>
        <div class="field"><label>Match OUI (first 3 MAC bytes, XX:XX:XX)</label><input id="sig-oui" placeholder="optional"></div>
        <button class="primary" onclick="submitSig()">Save signature</button>
    `);
}

async function submitSig() {
    const label = document.getElementById('sig-label').value.trim();
    const radio = document.getElementById('sig-radio').value;
    const matchSubstr = document.getElementById('sig-match').value.trim();
    const oui = document.getElementById('sig-oui').value.trim();
    if (!label || (!matchSubstr && !oui)) { toast('Provide a label and at least one match rule', 'warning'); return; }
    await API.addSignature({ label, radio, matchSubstr, oui, hasOui: !!oui });
    closeDrawer();
    toast('Signature added');
    renderRoute();
}

async function delSig(idx) {
    if (!confirmAction('Delete this signature?')) return;
    await API.deleteSignature(idx);
    renderRoute();
}
