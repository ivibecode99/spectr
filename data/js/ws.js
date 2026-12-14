// SPECTR — WebSocket live-update channel. Server pushes dashboard counters
// every ~2s and a message for every newly logged security event; this file
// just maintains the connection and fans events out via a tiny pub/sub so
// views don't need to know about the socket at all.
const SpectrWS = (() => {
    let socket = null;
    let retryMs = 1000;
    const listeners = { dashboard: [], event: [] };

    function connect() {
        const proto = location.protocol === 'https:' ? 'wss' : 'ws';
        socket = new WebSocket(proto + '://' + location.host + '/ws');

        socket.onopen = () => {
            retryMs = 1000;
            setConn(true);
        };
        socket.onclose = () => {
            setConn(false);
            setTimeout(connect, retryMs);
            retryMs = Math.min(retryMs * 1.5, 15000);
        };
        socket.onerror = () => { try { socket.close(); } catch (_) {} };
        socket.onmessage = (ev) => {
            let msg;
            try { msg = JSON.parse(ev.data); } catch (_) { return; }
            if (msg.type === 'dashboard') listeners.dashboard.forEach(fn => fn(msg));
            else if (msg.type === 'event') listeners.event.forEach(fn => fn(msg.event));
        };
    }

    function setConn(up) {
        const dot = document.getElementById('conn-dot');
        const txt = document.getElementById('conn-text');
        if (!dot) return;
        dot.classList.toggle('up', up);
        if (txt) txt.textContent = up ? 'live' : 'reconnecting…';
    }

    function on(type, fn) { if (listeners[type]) listeners[type].push(fn); }

    return { connect, on };
})();
