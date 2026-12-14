Views.utilities = {
    title: 'Utilities',
    sub: 'Network calculators & encoding tools',
    tab: 'ipv4',
    async render(root) {
        const tabs = [
            ['ipv4', 'IPv4 / CIDR'], ['mac', 'MAC / OUI'], ['encode', 'Encode / Decode'],
            ['hash', 'Hash'], ['qr', 'QR Code'], ['uuid', 'UUID / Timestamp'],
            ['gen', 'Random Data'], ['pwstrength', 'Password Strength'],
            ['diff', 'Text Compare'], ['regex', 'Regex Tester'], ['ports', 'Port Reference'],
        ];
        root.innerHTML = `
            <div class="pill-tabs" id="util-tabs">
                ${tabs.map(([k, l]) => `<button data-k="${k}" class="${k === Views.utilities.tab ? 'active' : ''}">${l}</button>`).join('')}
            </div>
            <div id="util-panel" class="card"></div>
        `;
        document.querySelectorAll('#util-tabs button').forEach(btn => {
            btn.addEventListener('click', () => {
                Views.utilities.tab = btn.dataset.k;
                document.querySelectorAll('#util-tabs button').forEach(b => b.classList.toggle('active', b === btn));
                renderPanel();
            });
        });
        renderPanel();
    }
};

function renderPanel() {
    const panel = document.getElementById('util-panel');
    const fns = {
        ipv4: panelIpv4, mac: panelMac, encode: panelEncode, hash: panelHash,
        qr: panelQr, uuid: panelUuid, gen: panelGen, pwstrength: panelPw,
        diff: panelDiff, regex: panelRegex, ports: panelPorts,
    };
    fns[Views.utilities.tab](panel);
}

// ---------------- IPv4 / CIDR / Subnet ----------------
function panelIpv4(panel) {
    panel.innerHTML = `
        <h2>IPv4 / CIDR / Subnet Calculator</h2>
        <div class="row">
            <div class="field" style="flex:2"><label>IP address</label><input id="ipv4-ip" placeholder="192.168.1.10"></div>
            <div class="field" style="flex:1"><label>Prefix (CIDR)</label><input id="ipv4-cidr" placeholder="24" value="24"></div>
        </div>
        <button class="primary" onclick="calcIpv4()">Calculate</button>
        <div id="ipv4-out" style="margin-top:14px;"></div>
    `;
}
function calcIpv4() {
    const ip = document.getElementById('ipv4-ip').value.trim();
    const cidr = parseInt(document.getElementById('ipv4-cidr').value, 10);
    const out = document.getElementById('ipv4-out');
    const parts = ip.split('.').map(Number);
    if (parts.length !== 4 || parts.some(p => isNaN(p) || p < 0 || p > 255) || isNaN(cidr) || cidr < 0 || cidr > 32) {
        out.innerHTML = '<p class="sub">Enter a valid IPv4 address and prefix (0–32).</p>'; return;
    }
    const ipInt = (parts[0] << 24) | (parts[1] << 16) | (parts[2] << 8) | parts[3];
    const mask = cidr === 0 ? 0 : (~0 << (32 - cidr));
    const network = (ipInt & mask) >>> 0;
    const broadcast = (network | (~mask >>> 0)) >>> 0;
    const toIp = n => [(n >>> 24) & 255, (n >>> 16) & 255, (n >>> 8) & 255, n & 255].join('.');
    const hostCount = cidr >= 31 ? Math.pow(2, 32 - cidr) : Math.max(0, Math.pow(2, 32 - cidr) - 2);
    out.innerHTML = kv([
        ['Network', toIp(network) + '/' + cidr],
        ['Netmask', toIp(mask >>> 0)],
        ['Wildcard', toIp((~mask) >>> 0)],
        ['Broadcast', toIp(broadcast)],
        ['First host', cidr >= 31 ? toIp(network) : toIp(network + 1)],
        ['Last host', cidr >= 31 ? toIp(broadcast) : toIp(broadcast - 1)],
        ['Usable hosts', hostCount.toLocaleString()],
        ['Binary netmask', (mask >>> 0).toString(2).padStart(32, '0').match(/.{8}/g).join('.')],
    ]);
}

// ---------------- MAC / OUI ----------------
function panelMac(panel) {
    panel.innerHTML = `
        <h2>MAC Address Formatter & OUI Lookup</h2>
        <div class="field"><label>MAC address (any format)</label><input id="mac-in" placeholder="aa:bb:cc:dd:ee:ff"></div>
        <button class="primary" onclick="calcMac()">Format &amp; Lookup</button>
        <div id="mac-out" style="margin-top:14px;"></div>
    `;
}
async function calcMac() {
    const raw = document.getElementById('mac-in').value.trim();
    const hex = raw.replace(/[^0-9a-fA-F]/g, '').toUpperCase();
    const out = document.getElementById('mac-out');
    if (hex.length < 6) { out.innerHTML = '<p class="sub">Enter at least 3 octets.</p>'; return; }
    const bytes = hex.match(/.{1,2}/g);
    const colon = bytes.join(':');
    const dash = bytes.join('-');
    const cisco = bytes.join('').match(/.{1,4}/g).join('.');
    let ouiHtml = '';
    try {
        const r = await API.netOui(colon);
        ouiHtml = r.ok ? (r.vendor ? r.vendor : (r.randomized ? 'Randomized / locally-administered (no vendor)' : 'Unknown vendor')) : r.error;
    } catch (e) { ouiHtml = 'Lookup failed: ' + e.message; }
    out.innerHTML = kv([
        ['Colon form', colon], ['Dash form', dash], ['Cisco form', cisco.toLowerCase()],
        ['Plain', hex], ['Vendor (OUI)', escapeHtml(ouiHtml)],
    ]);
}

// ---------------- Encode / Decode ----------------
function panelEncode(panel) {
    panel.innerHTML = `
        <h2>Base64 / URL / Hex / Binary / JSON</h2>
        <div class="field"><label>Input</label><textarea id="enc-in" rows="4" placeholder="Type text here…"></textarea></div>
        <div class="row" style="flex-wrap:wrap;gap:8px;">
            <button onclick="enc('b64e')">Base64 Encode</button>
            <button onclick="enc('b64d')">Base64 Decode</button>
            <button onclick="enc('urle')">URL Encode</button>
            <button onclick="enc('urld')">URL Decode</button>
            <button onclick="enc('hexe')">Hex Encode</button>
            <button onclick="enc('hexd')">Hex Decode</button>
            <button onclick="enc('bine')">Binary Encode</button>
            <button onclick="enc('bind')">Binary Decode</button>
            <button onclick="enc('json')">Format JSON</button>
        </div>
        <div class="field" style="margin-top:12px;"><label>Output</label><pre class="codebox" id="enc-out"></pre></div>
    `;
}
function enc(mode) {
    const input = document.getElementById('enc-in').value;
    const out = document.getElementById('enc-out');
    try {
        switch (mode) {
            case 'b64e': out.textContent = btoa(unescape(encodeURIComponent(input))); break;
            case 'b64d': out.textContent = decodeURIComponent(escape(atob(input))); break;
            case 'urle': out.textContent = encodeURIComponent(input); break;
            case 'urld': out.textContent = decodeURIComponent(input); break;
            case 'hexe': out.textContent = Array.from(new TextEncoder().encode(input)).map(b => b.toString(16).padStart(2, '0')).join(''); break;
            case 'hexd': {
                const clean = input.replace(/\s+/g, '');
                const bytes = clean.match(/.{1,2}/g).map(h => parseInt(h, 16));
                out.textContent = new TextDecoder().decode(new Uint8Array(bytes));
                break;
            }
            case 'bine': out.textContent = Array.from(new TextEncoder().encode(input)).map(b => b.toString(2).padStart(8, '0')).join(' '); break;
            case 'bind': {
                const bytes = input.trim().split(/\s+/).map(b => parseInt(b, 2));
                out.textContent = new TextDecoder().decode(new Uint8Array(bytes));
                break;
            }
            case 'json': out.textContent = JSON.stringify(JSON.parse(input), null, 2); break;
        }
    } catch (e) {
        out.textContent = 'Error: ' + e.message;
    }
}

// ---------------- Hash ----------------
function panelHash(panel) {
    panel.innerHTML = `
        <h2>Hash Calculator</h2>
        <div class="field"><label>Input text</label><textarea id="hash-in" rows="3"></textarea></div>
        <button class="primary" onclick="calcHash()">Calculate</button>
        <div id="hash-out" style="margin-top:14px;"></div>
    `;
}
async function calcHash() {
    const input = document.getElementById('hash-in').value;
    const out = document.getElementById('hash-out');
    out.innerHTML = 'Computing…';
    const enc = new TextEncoder().encode(input);
    const sha1 = buf2hex(await crypto.subtle.digest('SHA-1', enc));
    const sha256 = buf2hex(await crypto.subtle.digest('SHA-256', enc));
    const sha512 = buf2hex(await crypto.subtle.digest('SHA-512', enc));
    const m5 = window.md5 ? window.md5(input) : '(md5 lib unavailable)';
    out.innerHTML = kv([['MD5', m5], ['SHA-1', sha1], ['SHA-256', sha256], ['SHA-512', sha512]]);
}
function buf2hex(buf) { return Array.from(new Uint8Array(buf)).map(b => b.toString(16).padStart(2, '0')).join(''); }

// ---------------- QR ----------------
function panelQr(panel) {
    panel.innerHTML = `
        <h2>QR Code Generator</h2>
        <div class="field"><label>Text / URL / Wi-Fi string</label><input id="qr-in" placeholder="https://example.com"></div>
        <button class="primary" onclick="genQr()">Generate</button>
        <div id="qr-output" style="margin-top:14px;"></div>
    `;
}
function genQr() {
    const text = document.getElementById('qr-in').value;
    const out = document.getElementById('qr-output');
    if (!text) { out.innerHTML = ''; return; }
    try {
        const qr = qrcode(0, 'M');
        qr.addData(text);
        qr.make();
        out.innerHTML = qr.createSvgTag(5, 8);
    } catch (e) {
        out.innerHTML = '<p class="sub">Could not encode (text may be too long): ' + escapeHtml(e.message) + '</p>';
    }
}

// ---------------- UUID / Timestamp ----------------
function panelUuid(panel) {
    const now = Date.now();
    panel.innerHTML = `
        <h2>UUID Generator</h2>
        <button class="primary" onclick="genUuid()">Generate UUID v4</button>
        <pre class="codebox" id="uuid-out" style="margin-top:10px;"></pre>
        <h2 style="margin-top:20px;">Timestamp Converter</h2>
        <div class="row">
            <div class="field"><label>Unix (seconds)</label><input id="ts-unix" value="${Math.floor(now / 1000)}"></div>
            <div class="field"><label>ISO 8601</label><input id="ts-iso" value="${new Date(now).toISOString()}"></div>
        </div>
        <div class="row">
            <button onclick="tsFromUnix()">Unix → ISO / Local</button>
            <button onclick="tsFromIso()">ISO → Unix</button>
            <button onclick="tsNow()">Use browser's current time</button>
        </div>
        <pre class="codebox" id="ts-out" style="margin-top:10px;"></pre>
    `;
}
function genUuid() {
    const id = crypto.randomUUID ? crypto.randomUUID() : 'xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx'.replace(/[xy]/g, c => {
        const r = Math.random() * 16 | 0, v = c === 'x' ? r : (r & 0x3 | 0x8);
        return v.toString(16);
    });
    document.getElementById('uuid-out').textContent = id;
}
function tsFromUnix() {
    const s = parseInt(document.getElementById('ts-unix').value, 10);
    const d = new Date(s * 1000);
    document.getElementById('ts-out').textContent = 'ISO: ' + d.toISOString() + '\nLocal: ' + d.toString();
}
function tsFromIso() {
    const d = new Date(document.getElementById('ts-iso').value);
    document.getElementById('ts-out').textContent = isNaN(d) ? 'Invalid date' : 'Unix: ' + Math.floor(d.getTime() / 1000);
}
function tsNow() {
    const now = Date.now();
    document.getElementById('ts-unix').value = Math.floor(now / 1000);
    document.getElementById('ts-iso').value = new Date(now).toISOString();
}

// ---------------- Random data generator ----------------
function panelGen(panel) {
    panel.innerHTML = `
        <h2>Random Test-Data Generator</h2>
        <p class="sub">For populating test forms / configs — not cryptographic key material.</p>
        <div class="row" style="flex-wrap:wrap;gap:8px;">
            <button onclick="genData('mac')">Random MAC</button>
            <button onclick="genData('ip')">Random IPv4</button>
            <button onclick="genData('hex16')">Random Hex (16B)</button>
            <button onclick="genData('text')">Random Text (lorem)</button>
        </div>
        <pre class="codebox" id="gen-out" style="margin-top:10px;"></pre>
    `;
}
function genData(kind) {
    const out = document.getElementById('gen-out');
    const rb = n => crypto.getRandomValues(new Uint8Array(n));
    if (kind === 'mac') {
        const b = rb(6); b[0] = (b[0] & 0xFE) | 0x02; // locally administered, unicast
        out.textContent = Array.from(b).map(x => x.toString(16).padStart(2, '0')).join(':').toUpperCase();
    } else if (kind === 'ip') {
        const b = rb(4);
        out.textContent = Array.from(b).join('.');
    } else if (kind === 'hex16') {
        out.textContent = Array.from(rb(16)).map(x => x.toString(16).padStart(2, '0')).join('');
    } else if (kind === 'text') {
        const words = ['lorem','ipsum','spectr','wireless','signal','packet','vector','relay','beacon','node','channel','cipher'];
        out.textContent = Array.from({ length: 24 }, () => words[Math.floor(Math.random() * words.length)]).join(' ') + '.';
    }
}

// ---------------- Password strength ----------------
function panelPw(panel) {
    panel.innerHTML = `
        <h2>Password Strength Estimator</h2>
        <p class="sub">A rough, offline entropy estimate — not a guarantee against targeted or breach-based attacks.</p>
        <div class="field"><input id="pw-in" type="text" placeholder="Type a password to evaluate…" autocomplete="off"></div>
        <div id="pw-out"></div>
    `;
    document.getElementById('pw-in').addEventListener('input', updatePwStrength);
}
function updatePwStrength() {
    const pw = document.getElementById('pw-in').value;
    const out = document.getElementById('pw-out');
    if (!pw) { out.innerHTML = ''; return; }
    let pool = 0;
    if (/[a-z]/.test(pw)) pool += 26;
    if (/[A-Z]/.test(pw)) pool += 26;
    if (/[0-9]/.test(pw)) pool += 10;
    if (/[^a-zA-Z0-9]/.test(pw)) pool += 32;
    const bitsPerChar = pool > 0 ? Math.log2(pool) : 0;
    let entropy = bitsPerChar * pw.length;
    const common = ['password','123456','qwerty','letmein','admin','welcome','monkey','dragon','spectr'];
    if (common.some(c => pw.toLowerCase().includes(c))) entropy = Math.min(entropy, 20);
    if (/^(.)\1+$/.test(pw)) entropy = 5;
    let label = 'Very Weak', level = 'alert';
    if (entropy >= 80) { label = 'Very Strong'; level = 'ok'; }
    else if (entropy >= 60) { label = 'Strong'; level = 'ok'; }
    else if (entropy >= 40) { label = 'Moderate'; level = 'warn'; }
    else if (entropy >= 25) { label = 'Weak'; level = 'warn'; }
    out.innerHTML = kv([
        ['Length', pw.length],
        ['Char pool', pool + ' symbols'],
        ['Est. entropy', Math.round(entropy) + ' bits'],
        ['Rating', badge(label, level)],
    ]);
}

// ---------------- Text diff ----------------
function panelDiff(panel) {
    panel.innerHTML = `
        <h2>Text Comparison</h2>
        <div class="grid cols-2">
            <div class="field"><label>Text A</label><textarea id="diff-a" rows="8"></textarea></div>
            <div class="field"><label>Text B</label><textarea id="diff-b" rows="8"></textarea></div>
        </div>
        <button class="primary" onclick="runDiff()">Compare</button>
        <pre class="codebox" id="diff-out" style="margin-top:10px;"></pre>
    `;
}
function runDiff() {
    const a = document.getElementById('diff-a').value.split('\n');
    const b = document.getElementById('diff-b').value.split('\n');
    // Standard O(n*m) LCS-based line diff — fine at the line counts this UI will see.
    const n = a.length, m = b.length;
    const dp = Array.from({ length: n + 1 }, () => new Array(m + 1).fill(0));
    for (let i = n - 1; i >= 0; i--)
        for (let j = m - 1; j >= 0; j--)
            dp[i][j] = a[i] === b[j] ? dp[i + 1][j + 1] + 1 : Math.max(dp[i + 1][j], dp[i][j + 1]);
    let i = 0, j = 0, lines = [];
    while (i < n && j < m) {
        if (a[i] === b[j]) { lines.push('  ' + a[i]); i++; j++; }
        else if (dp[i + 1][j] >= dp[i][j + 1]) { lines.push('- ' + a[i]); i++; }
        else { lines.push('+ ' + b[j]); j++; }
    }
    while (i < n) { lines.push('- ' + a[i++]); }
    while (j < m) { lines.push('+ ' + b[j++]); }
    document.getElementById('diff-out').textContent = lines.join('\n') || '(both empty)';
}

// ---------------- Regex tester ----------------
function panelRegex(panel) {
    panel.innerHTML = `
        <h2>Regex Tester</h2>
        <div class="row">
            <div class="field" style="flex:3"><label>Pattern</label><input id="rx-pat" placeholder="\\\\d+"></div>
            <div class="field" style="flex:1"><label>Flags</label><input id="rx-flags" value="g"></div>
        </div>
        <div class="field"><label>Test string</label><textarea id="rx-str" rows="5"></textarea></div>
        <button class="primary" onclick="runRegex()">Test</button>
        <div id="rx-out" style="margin-top:10px;"></div>
    `;
}
function runRegex() {
    const pat = document.getElementById('rx-pat').value;
    const flags = document.getElementById('rx-flags').value;
    const str = document.getElementById('rx-str').value;
    const out = document.getElementById('rx-out');
    try {
        const re = new RegExp(pat, flags);
        const matches = [...str.matchAll(flags.includes('g') ? re : new RegExp(pat, flags + 'g'))];
        if (!matches.length) { out.innerHTML = '<p class="sub">No matches.</p>'; return; }
        out.innerHTML = '<table><thead><tr><th>#</th><th>Match</th><th>Index</th><th>Groups</th></tr></thead><tbody>' +
            matches.map((m, idx) => `<tr><td>${idx + 1}</td><td class="mono">${escapeHtml(m[0])}</td><td>${m.index}</td><td class="mono">${escapeHtml(JSON.stringify(m.slice(1)))}</td></tr>`).join('') +
            '</tbody></table>';
    } catch (e) {
        out.innerHTML = '<p class="sub">Invalid regex: ' + escapeHtml(e.message) + '</p>';
    }
}

// ---------------- Port reference ----------------
async function panelPorts(panel) {
    panel.innerHTML = '<h2>Well-Known Port Reference</h2><div id="ports-list">Loading…</div>';
    const ports = await API.netPorts();
    document.getElementById('ports-list').innerHTML =
        '<table><thead><tr><th>Port</th><th>Protocol</th><th>Service</th></tr></thead><tbody>' +
        ports.map(p => `<tr><td class="mono">${p.port}</td><td>${p.proto}</td><td>${escapeHtml(p.service)}</td></tr>`).join('') +
        '</tbody></table><p class="sub" style="margin-top:8px;">Not exhaustive — see the <a href="https://www.iana.org/assignments/service-names-port-numbers/" target="_blank">IANA registry</a> for the full list.</p>';
}
