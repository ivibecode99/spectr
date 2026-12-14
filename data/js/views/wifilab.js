Views.wifilab = {
    title: 'Wi-Fi Lab',
    sub: 'Passive management-frame analysis & security scoring',
    async render(root) {
        const aps = await API.wifiAps();
        const scored = aps.map(ap => ({ ap, score: scoreAp(ap) })).sort((a, b) => a.score.score - b.score.score);
        root.innerHTML = `
            <div class="card edu-card" style="margin-bottom:14px;">
                <h3>What this lab does — and doesn't — do</h3>
                <p>This tab analyzes management frames SPECTR has <strong>passively observed</strong> (beacons, probe
                responses, deauthentication/disassociation frames) to score nearby networks and surface suspicious
                patterns. It does <strong>not</strong> transmit deauthentication frames, broadcast a cloned "evil twin"
                access point, or run a credential-capturing captive portal — those are active attack techniques, and
                building a general-purpose version of them isn't something this project does, regardless of a "lab
                mode" toggle, because the same code works against any target. For the concepts themselves (how evil
                twins, deauth attacks and captive-portal abuse actually work), see the <a href="#/laboratory">Education</a> tab.</p>
            </div>
            <div class="card">
                <div class="row between"><h2>Network Security Scoreboard</h2><span class="sub">lower score = more concerning</span></div>
                ${scored.length ? renderScoreTable(scored) : emptyState('No networks observed yet.')}
            </div>
        `;
    }
};

// A simple, transparent heuristic score (100 = best). This is an opinionated
// summary for triage, not a vulnerability assessment — always shown next to
// the raw observations so the person can judge for themselves.
function scoreAp(ap) {
    let score = 100;
    const reasons = [];
    if (ap.encType === 0) { score -= 40; reasons.push('Open network (no encryption)'); }
    else if (ap.encType === 1) { score -= 35; reasons.push('WEP (broken cipher)'); }
    else if (ap.encType === 2 || ap.encType === 3) { score -= 10; reasons.push('WPA/WPA2-PSK (consider WPA3 if supported)'); }
    if (ap.hidden) { score -= 5; reasons.push('Hidden SSID (minor obscurity, not real security)'); }
    if (ap.evilTwinSuspect) { score -= 30; reasons.push('Duplicate SSID with differing security — possible evil twin'); }
    else if (ap.duplicateSuspect) { score -= 10; reasons.push('Duplicate SSID seen (may be legitimate mesh/enterprise AP)'); }
    if (ap.deauthAlert) { score -= 25; reasons.push('Deauthentication burst observed nearby'); }
    score = Math.max(0, Math.min(100, score));
    return { score, reasons };
}

function scoreBadge(score) {
    if (score >= 80) return badge(score, 'ok');
    if (score >= 50) return badge(score, 'warn');
    return badge(score, 'alert');
}

function renderScoreTable(scored) {
    let html = '<table><thead><tr><th>Score</th><th>SSID</th><th>BSSID</th><th>Why</th></tr></thead><tbody>';
    for (const { ap, score } of scored) {
        html += `<tr><td>${scoreBadge(score.score)}</td><td>${ap.hidden ? '<em>(hidden)</em>' : escapeHtml(ap.ssid)}</td>
            <td class="mono">${ap.bssid}</td><td>${score.reasons.length ? escapeHtml(score.reasons.join('; ')) : 'No issues observed'}</td></tr>`;
    }
    html += '</tbody></table>';
    return html;
}
