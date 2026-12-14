Views.recon = {
    title: 'Recon',
    sub: 'Network reconnaissance & diagnostics',
    async render(root) {
        const [gw, clients, uplink] = await Promise.all([API.netGateway(), API.netDhcpClients(), API.netUplinkStatus()]);
        root.innerHTML = `
            <div class="grid cols-2" style="margin-bottom:14px;">
                <div class="card">
                    <h2>SPECTR Access Point</h2>
                    ${kv([
                        ['Gateway IP', gw.apIp],
                        ['Subnet', gw.apSubnet],
                        ['AP MAC', gw.apMac],
                        ['Connected clients', gw.stationCount],
                        ['DHCP range', gw.dhcpRangeStart + ' – ' + gw.dhcpRangeEnd],
                    ])}
                </div>
                <div class="card">
                    <h2>Internet Uplink</h2>
                    ${uplink.connected
                        ? kv([['Status', badge('connected', 'ok')], ['SSID', uplink.ssid], ['IP', uplink.ip], ['RSSI', uplink.rssi + ' dBm']])
                        : `<p class="sub">${escapeHtml(uplink.note || 'Not connected.')}</p><button onclick="connectUplink()">Try connect</button>`}
                </div>
            </div>
            <div class="card" style="margin-bottom:14px;">
                <h2>Connected DHCP Clients (SPECTR's own AP)</h2>
                ${clients.length ? renderClients(clients) : emptyState('No other devices connected to SPECTR\'s access point.')}
            </div>
            <div class="grid cols-2">
                <div class="card">
                    <h2>DNS Lookup</h2>
                    <div class="field"><input id="dns-host" placeholder="example.com"></div>
                    <button class="primary" onclick="doDns()">Resolve</button>
                    <pre class="codebox" id="dns-out" style="margin-top:10px;"></pre>
                </div>
                <div class="card">
                    <h2>Ping Diagnostics</h2>
                    <div class="field"><input id="ping-host" placeholder="8.8.8.8 or hostname"></div>
                    <button class="primary" onclick="doPing()">Ping ×4</button>
                    <pre class="codebox" id="ping-out" style="margin-top:10px;"></pre>
                </div>
            </div>
            <div class="card" style="margin-top:14px;">
                <h2>HTTP Header Inspector</h2>
                <p class="sub">For endpoints you're authorized to inspect. Performs a HEAD request and lists response headers.</p>
                <div class="field"><input id="http-url" placeholder="https://example.com"></div>
                <button class="primary" onclick="doHttpHeaders()">Inspect</button>
                <pre class="codebox" id="http-out" style="margin-top:10px;"></pre>
            </div>
        `;
    }
};

function renderClients(clients) {
    let html = '<table><thead><tr><th>MAC</th><th>RSSI</th></tr></thead><tbody>';
    for (const c of clients) html += `<tr><td class="mono">${c.mac}</td><td class="mono">${c.rssi} dBm</td></tr>`;
    html += '</tbody></table>';
    return html;
}

async function connectUplink() {
    toast('Connecting…');
    const r = await API.netUplinkConnect();
    toast(r.ok ? 'Uplink connected' : 'Uplink connection failed — check Settings', r.ok ? '' : 'warning');
    renderRoute();
}

async function doDns() {
    const host = document.getElementById('dns-host').value.trim();
    if (!host) return;
    const out = document.getElementById('dns-out');
    out.textContent = 'Resolving…';
    const r = await API.netDns(host);
    out.textContent = JSON.stringify(r, null, 2);
}

async function doPing() {
    const host = document.getElementById('ping-host').value.trim();
    if (!host) return;
    const out = document.getElementById('ping-out');
    out.textContent = 'Pinging…';
    const r = await API.netPing(host, 4);
    out.textContent = JSON.stringify(r, null, 2);
}

async function doHttpHeaders() {
    const url = document.getElementById('http-url').value.trim();
    if (!url) return;
    const out = document.getElementById('http-out');
    out.textContent = 'Requesting…';
    const r = await API.netHttpHeaders(url);
    out.textContent = JSON.stringify(r, null, 2);
}
