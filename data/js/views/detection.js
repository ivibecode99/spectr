Views.detection = {
    title: 'Detection',
    sub: 'Live security monitoring',
    filterSev: 'all',
    async render(root) {
        const [events, settings] = await Promise.all([API.events(100), API.getSettings()]);
        root.innerHTML = `
            <div class="card" style="margin-bottom:14px;">
                <div class="row between">
                    <h2>Monitoring</h2>
                    <label class="toggle">
                        <input type="checkbox" id="mon-toggle" ${settings.monitoringEnabled ? 'checked' : ''}>
                        Active scanning enabled
                    </label>
                </div>
            </div>
            <div class="pill-tabs" id="sev-tabs">
                ${['all','alert','warning','notice','info'].map(s =>
                    `<button data-sev="${s}" class="${s === Views.detection.filterSev ? 'active' : ''}">${s}</button>`).join('')}
            </div>
            <div class="card">
                <h2>Event Timeline</h2>
                <div id="det-list">${renderList(events, Views.detection.filterSev)}</div>
            </div>
        `;
        document.getElementById('mon-toggle').addEventListener('change', async (e) => {
            await API.saveSettings({ monitoringEnabled: e.target.checked });
            toast('Monitoring ' + (e.target.checked ? 'enabled' : 'paused'));
        });
        document.querySelectorAll('#sev-tabs button').forEach(btn => {
            btn.addEventListener('click', () => {
                Views.detection.filterSev = btn.dataset.sev;
                document.querySelectorAll('#sev-tabs button').forEach(b => b.classList.toggle('active', b === btn));
                document.getElementById('det-list').innerHTML = renderList(events, Views.detection.filterSev);
            });
        });
    }
};

function renderList(events, filter) {
    const filtered = filter === 'all' ? events : events.filter(e => e.sev === filter);
    if (!filtered.length) return emptyState('No matching events.');
    let html = '<table><thead><tr><th>Severity</th><th>Radio</th><th>Summary</th><th>Detail</th></tr></thead><tbody>';
    for (const e of filtered) {
        html += `<tr><td>${sevBadge(e.sev)}</td><td>${e.radio.toUpperCase()}</td><td>${escapeHtml(e.summary)}</td><td class="mono">${escapeHtml(e.detail)}</td></tr>`;
    }
    html += '</tbody></table>';
    return html;
}
