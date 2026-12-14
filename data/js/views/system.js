Views.system = {
    title: 'System',
    sub: 'Device information & maintenance',
    async render(root) {
        const sys = await API.system();
        root.innerHTML = `
            <div class="grid cols-2" style="margin-bottom:14px;">
                <div class="card">
                    <h2>Firmware</h2>
                    ${kv([
                        ['Product', sys.firmware],
                        ['Version', sys.version],
                        ['SDK', sys.sdkVersion],
                        ['Sketch size', (sys.sketchSizeBytes / 1024).toFixed(1) + ' KB'],
                        ['Free sketch space', (sys.freeSketchSpaceBytes / 1024).toFixed(1) + ' KB'],
                    ])}
                </div>
                <div class="card">
                    <h2>Hardware</h2>
                    ${kv([
                        ['Chip', sys.chipModel],
                        ['Revision', sys.chipRevision],
                        ['Cores', sys.chipCores],
                        ['CPU frequency', sys.cpuFreqMHz + ' MHz'],
                        ['Flash size', (sys.flashSizeBytes / 1024 / 1024).toFixed(1) + ' MB'],
                        ['AP MAC', sys.macAp],
                    ])}
                </div>
            </div>
            <div class="grid cols-2" style="margin-bottom:14px;">
                <div class="card">
                    <h2>Resources</h2>
                    ${kv([
                        ['Uptime', fmtUptime(sys.uptimeMs)],
                        ['Free heap', (sys.freeHeapBytes / 1024).toFixed(1) + ' KB'],
                        ['Min free heap (session)', (sys.minFreeHeapBytes / 1024).toFixed(1) + ' KB'],
                    ])}
                </div>
                <div class="card">
                    <h2>Configuration Backup</h2>
                    <p class="sub">Settings and custom signatures only — passwords are never exported.</p>
                    <div class="row">
                        <a class="btn" href="/api/config/export">Export config</a>
                        <button onclick="document.getElementById('cfg-file').click()">Import config</button>
                        <input type="file" id="cfg-file" accept="application/json" style="display:none" onchange="importCfg(this)">
                    </div>
                </div>
            </div>
            <div class="grid cols-2" style="margin-bottom:14px;">
                <div class="card">
                    <h2>Firmware Update (OTA)</h2>
                    <p class="sub">Upload a <code>firmware.bin</code> built by the project's GitHub Actions workflow. The device reboots automatically on success.</p>
                    <input type="file" id="ota-file" accept=".bin">
                    <button class="primary" style="margin-top:10px;" onclick="doOta()">Upload &amp; Flash</button>
                    <div id="ota-progress" class="sub" style="margin-top:8px;"></div>
                </div>
                <div class="card">
                    <h2>Device Actions</h2>
                    <div class="row" style="flex-direction:column;align-items:stretch;gap:8px;">
                        <button onclick="doReboot()">Reboot</button>
                        <button class="danger" onclick="doFactoryReset()">Factory Reset</button>
                    </div>
                </div>
            </div>
        `;
    }
};

async function doReboot() {
    if (!confirmAction('Reboot SPECTR now?')) return;
    await API.reboot();
    toast('Rebooting…');
}
async function doFactoryReset() {
    if (!confirmAction('Factory reset will erase ALL settings, custom signatures, and the AP password. Continue?')) return;
    await API.factoryReset();
    toast('Factory reset — device is restarting with defaults.');
}

async function importCfg(input) {
    const file = input.files[0];
    if (!file) return;
    const text = await file.text();
    try {
        const json = JSON.parse(text);
        await API.importConfig(json);
        toast('Configuration imported');
        renderRoute();
    } catch (e) {
        toast('Import failed: ' + e.message, 'alert');
    }
}

async function doOta() {
    const file = document.getElementById('ota-file').files[0];
    const progress = document.getElementById('ota-progress');
    if (!file) { toast('Choose a firmware.bin first', 'warning'); return; }
    if (!confirmAction('Flash ' + file.name + ' (' + (file.size / 1024).toFixed(0) + ' KB) and reboot?')) return;
    progress.textContent = 'Uploading…';
    try {
        const xhr = new XMLHttpRequest();
        xhr.open('POST', '/api/ota');
        xhr.upload.onprogress = (e) => {
            if (e.lengthComputable) progress.textContent = 'Uploading… ' + Math.round(100 * e.loaded / e.total) + '%';
        };
        xhr.onload = () => {
            if (xhr.status === 200) { progress.textContent = 'Flashed. Rebooting…'; toast('OTA update applied — rebooting'); }
            else { progress.textContent = 'Failed: ' + xhr.responseText; toast('OTA update failed', 'alert'); }
        };
        xhr.onerror = () => { progress.textContent = 'Network error during upload.'; };
        const fd = new FormData();
        fd.append('firmware', file);
        xhr.send(fd);
    } catch (e) {
        progress.textContent = 'Error: ' + e.message;
    }
}
