// SPECTR — router + bootstrap. Each view module registers itself on
// `Views[name]` with { title, sub, render(root) }. Hash-based routing keeps
// everything on one HTML page (SPA fallback is also handled server-side).
const Views = {};

const ROUTES = ['overview','wifi','wifilab','bluetooth','detection','intelligence',
                 'security','recon','laboratory','utilities','logs','system','settings'];

let currentRoute = null;

async function renderRoute() {
    let route = (location.hash || '#/overview').replace('#/', '').split('?')[0];
    if (!ROUTES.includes(route)) route = 'overview';
    currentRoute = route;

    document.querySelectorAll('#navlinks a').forEach(a => {
        a.classList.toggle('active', a.dataset.route === route);
    });

    const view = Views[route];
    const root = document.getElementById('view-root');
    document.getElementById('page-title').textContent = view.title;
    document.getElementById('page-sub').textContent = view.sub || '';
    root.innerHTML = '<div class="empty-state">Loading…</div>';
    try {
        await view.render(root);
    } catch (e) {
        root.innerHTML = '<div class="empty-state">⚠ ' + escapeHtml(e.message || String(e)) + '</div>';
    }
}

function refreshCurrent() { renderRoute(); }

window.addEventListener('hashchange', renderRoute);
document.getElementById('refresh-btn').addEventListener('click', refreshCurrent);

SpectrWS.on('event', (ev) => {
    const level = ev.sev === 'alert' ? 'alert' : (ev.sev === 'warning' ? 'warning' : '');
    toast(ev.summary + (ev.detail ? ' — ' + ev.detail : ''), level);
});

async function pollFooterInfo() {
    try {
        const sys = await API.system();
        document.getElementById('fw-ver').textContent = 'v' + sys.version;
        document.getElementById('footer-ver').textContent = 'SPECTR ' + sys.version + ' · ' + sys.chipModel;
    } catch (_) {}
}

document.addEventListener('DOMContentLoaded', () => {
    SpectrWS.connect();
    renderRoute();
    pollFooterInfo();
    setInterval(pollFooterInfo, 30000);
});
