// SPECTR — shared UI building blocks used by every view module.

function escapeHtml(s) {
    return String(s == null ? '' : s).replace(/[&<>"']/g, c => ({
        '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;'
    }[c]));
}

function toast(message, level) {
    const wrap = document.getElementById('toast-wrap');
    const el = document.createElement('div');
    el.className = 'toast' + (level ? ' ' + level : '');
    el.textContent = message;
    wrap.appendChild(el);
    setTimeout(() => el.remove(), 4500);
}

function confirmAction(message) {
    return window.confirm(message);
}

function fmtUptime(ms) {
    let s = Math.floor(ms / 1000);
    const d = Math.floor(s / 86400); s %= 86400;
    const h = Math.floor(s / 3600); s %= 3600;
    const m = Math.floor(s / 60); s %= 60;
    const parts = [];
    if (d) parts.push(d + 'd');
    if (h || d) parts.push(h + 'h');
    parts.push(m + 'm');
    parts.push(s + 's');
    return parts.join(' ');
}

// Device millis() values aren't wall-clock time, so "ago" is computed
// relative to the device's own current uptime (passed in explicitly by
// each view from the last /api/dashboard or /api/system poll), not
// Date.now().
function fmtAgoDeviceMs(deviceNowMs, thenMs) {
    const diff = Math.max(0, deviceNowMs - thenMs);
    if (diff < 1000) return 'just now';
    if (diff < 60000) return Math.floor(diff / 1000) + 's ago';
    if (diff < 3600000) return Math.floor(diff / 60000) + 'm ago';
    return Math.floor(diff / 3600000) + 'h ago';
}

function badge(text, level) {
    return '<span class="badge ' + (level || 'muted') + '">' + escapeHtml(text) + '</span>';
}

function confidenceBadge(conf) {
    const map = { high: 'ok', medium: 'warn', low: 'muted', none: 'muted' };
    return badge(conf, map[conf] || 'muted');
}

function sparkline(values, width, height) {
    width = width || 100; height = height || 32;
    if (!values || values.length < 2) {
        return '<svg class="sparkline" viewBox="0 0 ' + width + ' ' + height + '"></svg>';
    }
    const min = Math.min(...values), max = Math.max(...values);
    const range = (max - min) || 1;
    const step = width / (values.length - 1);
    const pts = values.map((v, i) => {
        const x = i * step;
        const y = height - ((v - min) / range) * (height - 4) - 2;
        return x.toFixed(1) + ',' + y.toFixed(1);
    }).join(' ');
    return '<svg class="sparkline" viewBox="0 0 ' + width + ' ' + height + '" preserveAspectRatio="none">' +
        '<polyline points="' + pts + '" fill="none" stroke="#39ff6a" stroke-width="1.5" /></svg>';
}

function channelBars(perChannel) {
    const max = Math.max(1, ...perChannel);
    let html = '<div class="channel-bars">';
    for (let ch = 1; ch <= 13; ch++) {
        const n = perChannel[ch - 1] || 0;
        const h = Math.max(2, Math.round((n / max) * 80));
        html += '<div style="display:flex;flex-direction:column;flex:1;">' +
            '<div class="bar" style="height:' + h + 'px;"><span class="n">' + (n || '') + '</span></div>' +
            '<div class="lbl">' + ch + '</div></div>';
    }
    html += '</div>';
    return html;
}

function openDrawer(html) {
    const d = document.getElementById('detail-drawer');
    const b = document.getElementById('drawer-backdrop');
    d.innerHTML = '<span class="close-x" onclick="closeDrawer()">&times;</span>' + html;
    d.classList.add('open');
    b.classList.add('open');
}
function closeDrawer() {
    document.getElementById('detail-drawer').classList.remove('open');
    document.getElementById('drawer-backdrop').classList.remove('open');
}
document.addEventListener('DOMContentLoaded', () => {
    document.getElementById('drawer-backdrop').addEventListener('click', closeDrawer);
});

function kv(pairs) {
    let html = '<div class="kv">';
    for (const [k, v] of pairs) {
        html += '<div class="k">' + escapeHtml(k) + '</div><div class="v">' + v + '</div>';
    }
    html += '</div>';
    return html;
}

// Simple client-side filter: shows/hides table rows whose data-search
// attribute doesn't include the query (case-insensitive).
function wireSearch(inputId, rowSelector) {
    const input = document.getElementById(inputId);
    if (!input) return;
    input.addEventListener('input', () => {
        const q = input.value.toLowerCase();
        document.querySelectorAll(rowSelector).forEach(row => {
            const hay = (row.getAttribute('data-search') || '').toLowerCase();
            row.style.display = hay.includes(q) ? '' : 'none';
        });
    });
}

function encTypeName(code) {
    // Mirrors Arduino's wifi_auth_mode_t ordering as exposed by WiFi.encryptionType().
    const names = ['Open', 'WEP', 'WPA-PSK', 'WPA2-PSK', 'WPA/WPA2-PSK', 'WPA2-Enterprise', 'WPA3-PSK', 'WPA2/WPA3-PSK', 'WAPI-PSK', 'OWE'];
    return names[code] !== undefined ? names[code] : ('Type ' + code);
}
