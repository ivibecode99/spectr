Views.settings = {
    title: 'Settings',
    sub: 'Access point, scanning, and alert configuration',
    async render(root) {
        const s = await API.getSettings();
        root.innerHTML = `
            <div class="grid cols-2">
                <div class="card">
                    <h2>SPECTR Access Point</h2>
                    <div class="field"><label>AP SSID (blank = auto SPECTR-XXXX)</label><input id="s-apssid" value="${escapeHtml(s.apSsid)}"></div>
                    <div class="field"><label>AP Password (leave blank to keep current)</label><input id="s-appass" type="password" placeholder="••••••••"></div>
                    <div class="field"><label>Channel</label><input id="s-apchan" type="number" min="1" max="13" value="${s.apChannel}"></div>
                    <label class="toggle"><input type="checkbox" id="s-aphidden" ${s.apHidden ? 'checked' : ''}> Hide AP SSID</label>
                </div>
                <div class="card">
                    <h2>WebUI Access</h2>
                    <p class="sub">${s.hasWebUiPassword ? 'A WebUI password is currently set.' : 'No WebUI password set — anyone on the AP can access this interface.'}</p>
                    <div class="field"><label>WebUI Password (username: admin)</label><input id="s-uipass" type="password" placeholder="Leave blank to keep current / unset"></div>
                </div>
            </div>
            <div class="grid cols-2" style="margin-top:14px;">
                <div class="card">
                    <h2>Internet Uplink (optional)</h2>
                    <p class="sub">Required for DNS/ping/HTTP tools in Recon. The ESP32-C3 has one radio, so scanning briefly shares airtime with this link.</p>
                    <div class="field"><label>Uplink SSID</label><input id="s-upssid" value="${escapeHtml(s.uplinkSsid)}"></div>
                    <div class="field"><label>Uplink Password</label><input id="s-uppass" type="password" placeholder="Leave blank to keep current"></div>
                </div>
                <div class="card">
                    <h2>Scanning</h2>
                    <div class="field"><label>Wi-Fi scan interval (ms)</label><input id="s-wifiint" type="number" min="3000" step="500" value="${s.wifiScanIntervalMs}"></div>
                    <div class="field"><label>BLE scan interval (ms)</label><input id="s-bleint" type="number" min="3000" step="500" value="${s.bleScanIntervalMs}"></div>
                </div>
            </div>
            <div class="card" style="margin-top:14px;">
                <h2>Alerts</h2>
                <div class="grid cols-4">
                    <label class="toggle"><input type="checkbox" id="s-alwifi" ${s.alertOnNewWifi ? 'checked' : ''}> New Wi-Fi AP</label>
                    <label class="toggle"><input type="checkbox" id="s-alble" ${s.alertOnNewBle ? 'checked' : ''}> New BLE device</label>
                    <label class="toggle"><input type="checkbox" id="s-aldeauth" ${s.alertOnDeauth ? 'checked' : ''}> Deauth burst</label>
                    <label class="toggle"><input type="checkbox" id="s-algone" ${s.alertOnDeviceGone ? 'checked' : ''}> Device disappeared</label>
                </div>
            </div>
            <button class="primary" style="margin-top:16px;" onclick="saveSettings()">Save Settings</button>
            <p class="sub" style="margin-top:8px;">AP/password changes take effect after a reboot (System tab).</p>
        `;
    }
};

async function saveSettings() {
    const body = {
        apSsid: document.getElementById('s-apssid').value,
        apChannel: parseInt(document.getElementById('s-apchan').value, 10) || 6,
        apHidden: document.getElementById('s-aphidden').checked,
        uplinkSsid: document.getElementById('s-upssid').value,
        wifiScanIntervalMs: parseInt(document.getElementById('s-wifiint').value, 10) || 8000,
        bleScanIntervalMs: parseInt(document.getElementById('s-bleint').value, 10) || 6000,
        alertOnNewWifi: document.getElementById('s-alwifi').checked,
        alertOnNewBle: document.getElementById('s-alble').checked,
        alertOnDeauth: document.getElementById('s-aldeauth').checked,
        alertOnDeviceGone: document.getElementById('s-algone').checked,
    };
    const appass = document.getElementById('s-appass').value;
    if (appass) body.apPassword = appass;
    const uipass = document.getElementById('s-uipass').value;
    if (uipass) body.webUiPassword = uipass;
    const uppass = document.getElementById('s-uppass').value;
    if (uppass) body.uplinkPassword = uppass;

    await API.saveSettings(body);
    toast('Settings saved');
    renderRoute();
}
