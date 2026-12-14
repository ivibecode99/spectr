Views.logs = {
    title: 'Logs',
    sub: 'Full event history & export',
    async render(root) {
        const events = await API.events(200);
        root.innerHTML = `
            <div class="row between" style="margin-bottom:12px;">
                <div class="row">
                    <a class="btn" href="/api/events/export.csv">Export CSV</a>
                    <a class="btn" href="/api/events/export.json">Export JSON</a>
                </div>
                <button class="danger" onclick="clearLogs()">Clear logs</button>
            </div>
            <div class="search-bar"><input id="log-search" placeholder="Filter…"></div>
            <div class="card">${events.length ? renderLogTable(events) : emptyState('No events logged yet.')}</div>
        `;
        wireSearch('log-search', '#log-table tbody tr');
    }
};

function renderLogTable(events) {
    let html = '<table id="log-table"><thead><tr><th>#</th><th>t (ms)</th><th>Severity</th><th>Radio</th><th>Summary</th><th>Detail</th></tr></thead><tbody>';
    for (const e of events) {
        const search = [e.summary, e.detail, e.sev, e.radio].join(' ');
        html += `<tr data-search="${escapeHtml(search.toLowerCase())}"><td>${e.id}</td><td class="mono">${e.t}</td><td>${sevBadge(e.sev)}</td><td>${e.radio}</td><td>${escapeHtml(e.summary)}</td><td class="mono">${escapeHtml(e.detail)}</td></tr>`;
    }
    html += '</tbody></table>';
    return html;
}

async function clearLogs() {
    if (!confirmAction('Clear the entire event log? This cannot be undone.')) return;
    await API.clearEvents();
    renderRoute();
}
