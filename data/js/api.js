// SPECTR — thin fetch wrapper for the REST API. Every call returns a Promise
// that resolves to parsed JSON, or rejects with an Error carrying a readable
// message (surfaced by components.js's toast()).
const API = (() => {
    async function req(method, path, body) {
        const opts = { method, headers: {} };
        if (body !== undefined) {
            opts.headers['Content-Type'] = 'application/json';
            opts.body = JSON.stringify(body);
        }
        let res;
        try {
            res = await fetch(path, opts);
        } catch (e) {
            throw new Error('Network error — device unreachable');
        }
        if (res.status === 401) throw new Error('Authentication required');
        if (!res.ok) {
            let msg = 'Request failed (' + res.status + ')';
            try { const j = await res.json(); if (j.error) msg = j.error; } catch (_) {}
            throw new Error(msg);
        }
        const ct = res.headers.get('content-type') || '';
        if (ct.includes('application/json')) return res.json();
        return res.text();
    }

    return {
        get: (p) => req('GET', p),
        post: (p, b) => req('POST', p, b || {}),
        del: (p) => req('DELETE', p),

        system: () => req('GET', '/api/system'),
        dashboard: () => req('GET', '/api/dashboard'),
        reboot: () => req('POST', '/api/system/reboot'),
        factoryReset: () => req('POST', '/api/system/factory-reset'),

        wifiAps: () => req('GET', '/api/wifi/aps'),
        wifiFavorite: (bssid, fav) => req('POST', '/api/wifi/aps/favorite', { bssid, fav }),
        wifiIgnore: (bssid, ignored) => req('POST', '/api/wifi/aps/ignore', { bssid, ignored }),
        wifiNote: (bssid, note) => req('POST', '/api/wifi/aps/note', { bssid, note }),
        wifiClear: () => req('POST', '/api/wifi/clear'),

        bleDevices: () => req('GET', '/api/ble/devices'),
        bleFavorite: (addr, fav) => req('POST', '/api/ble/devices/favorite', { addr, fav }),
        bleIgnore: (addr, ignored) => req('POST', '/api/ble/devices/ignore', { addr, ignored }),
        bleNote: (addr, note) => req('POST', '/api/ble/devices/note', { addr, note }),
        bleClear: () => req('POST', '/api/ble/clear'),

        signatures: () => req('GET', '/api/signatures'),
        addSignature: (sig) => req('POST', '/api/signatures', sig),
        deleteSignature: (idx) => req('DELETE', '/api/signatures?index=' + idx),

        events: (max) => req('GET', '/api/events?max=' + (max || 50)),
        clearEvents: () => req('DELETE', '/api/events'),

        netGateway: () => req('GET', '/api/net/gateway'),
        netDhcpClients: () => req('GET', '/api/net/dhcp-clients'),
        netPorts: () => req('GET', '/api/net/ports'),
        netUplinkStatus: () => req('GET', '/api/net/uplink/status'),
        netUplinkConnect: () => req('POST', '/api/net/uplink/connect'),
        netDns: (host) => req('GET', '/api/net/dns?host=' + encodeURIComponent(host)),
        netPing: (host, count) => req('GET', '/api/net/ping?host=' + encodeURIComponent(host) + '&count=' + (count || 4)),
        netHttpHeaders: (url) => req('GET', '/api/net/http-headers?url=' + encodeURIComponent(url)),
        netOui: (mac) => req('GET', '/api/net/oui?mac=' + encodeURIComponent(mac)),

        getSettings: () => req('GET', '/api/settings'),
        saveSettings: (s) => req('POST', '/api/settings', s),
        importConfig: (cfg) => req('POST', '/api/config/import', cfg),
    };
})();
