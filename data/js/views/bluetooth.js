Views.bluetooth = {
    title: 'Bluetooth',
    sub: 'BLE advertisement scanning & classification',
    async render(root) {
        const devs = await API.bleDevices();
        root.innerHTML = `
            <div class="search-bar">
                <input id="ble-search" placeholder="Filter by name, address, class…">
                <button onclick="Views.bluetooth.clearAll()" class="danger">Clear table</button>
            </div>
            ${devs.length ? renderBleTable(devs) : emptyState('No BLE devices observed yet.')}
        `;
        wireSearch('ble-search', '#ble-table tbody tr');
    },
    async clearAll() {
        if (!confirmAction('Clear all observed BLE devices from the table?')) return;
        await API.bleClear();
        renderRoute();
    },
    async toggleFav(addr, cur) { await API.bleFavorite(addr, !cur); renderRoute(); },
    async toggleIgn(addr, cur) { await API.bleIgnore(addr, !cur); renderRoute(); },
};

function renderBleTable(devs) {
    devs.sort((a, b) => b.rssi - a.rssi);
    let html = '<table id="ble-table"><thead><tr><th>Name</th><th>Address</th><th>RSSI</th><th>Class</th><th>Adv#</th><th></th></tr></thead><tbody>';
    for (const d of devs) {
        const search = [d.name, d.addr, d.class].join(' ');
        const trackerFlag = ['Suspected Apple AirTag', 'Suspected Tile Tracker', 'Suspected Samsung SmartTag'].includes(d.class)
            ? badge('tracker?', 'warn') : '';
        html += `<tr data-search="${escapeHtml(search.toLowerCase())}" style="cursor:pointer" onclick="bleDetail('${d.addr}')">
            <td>${d.name ? escapeHtml(d.name) : '<em>(no name)</em>'} ${d.favorite ? '★' : ''}</td>
            <td class="mono">${d.addr}${d.addrRandom ? ' <span class="badge muted">priv</span>' : ''}</td>
            <td class="mono">${d.rssi} dBm</td>
            <td>${confidenceBadge(d.confidence)} ${escapeHtml(d.class)} ${trackerFlag}</td>
            <td>${d.advCount}</td>
            <td onclick="event.stopPropagation()">
                <button class="icon-btn" onclick="Views.bluetooth.toggleFav('${d.addr}', ${d.favorite})">${d.favorite ? '★' : '☆'}</button>
                <button class="icon-btn" onclick="Views.bluetooth.toggleIgn('${d.addr}', ${d.ignored})">${d.ignored ? '🚫' : '◌'}</button>
            </td>
        </tr>`;
    }
    html += '</tbody></table>';
    return html;
}

async function bleDetail(addr) {
    const devs = await API.bleDevices();
    const d = devs.find(x => x.addr === addr);
    if (!d) return;
    openDrawer(`
        <h2 style="margin-top:0;">${d.name ? escapeHtml(d.name) : '(no name)'}</h2>
        ${kv([
            ['Address', d.addr + (d.addrRandom ? ' (randomized)' : ' (public)')],
            ['RSSI', d.rssi + ' dBm'],
            ['Class', confidenceBadge(d.confidence) + ' ' + escapeHtml(d.class)],
            ['Company ID', '0x' + (d.companyId || 0).toString(16).padStart(4, '0')],
            ['Manuf. data', d.manufData || '—'],
            ['Service UUIDs', d.serviceUuids || '—'],
            ['Connectable', d.connectable ? 'yes' : 'no'],
            ['Advertisements', d.advCount],
        ])}
        <h3>Signal History</h3>
        ${sparkline(d.rssiHistory, 330, 60)}
        <h3>Note</h3>
        <textarea id="ble-note" rows="2">${escapeHtml(d.note || '')}</textarea>
        <button class="primary" style="margin-top:8px;" onclick="saveBleNote('${d.addr}')">Save note</button>
    `);
}

async function saveBleNote(addr) {
    const note = document.getElementById('ble-note').value;
    await API.bleNote(addr, note);
    toast('Note saved');
}
