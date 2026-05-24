#pragma once
// ─────────────────────────────────────────────────────────────
//  global.h  –  Web UI HTML page (served from Flash via PROGMEM)
// ─────────────────────────────────────────────────────────────

#include <Arduino.h>

static const char INDEX_HTML[] PROGMEM = R"MODBUS_PAGE(
<!DOCTYPE html>
<html lang="id">

<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Modbus Configuration</title>
  <style>
    :root {
      color-scheme: light;

      --bg: #f4f7f6;
      --panel: #ffffff;
      --panel-2: #eef4f2;

      --text: #17211f;
      --muted: #66736f;
      --line: #d8e2df;

      --accent: #0f766e;
      --danger: #dc2626;
      --ok: #16803c;

      font-family: Inter, system-ui, sans-serif;
    }

    /* RESET */
    * {
      box-sizing: border-box;
    }

    body {
      margin: 0;
      background: var(--bg);
      color: var(--text);
    }

    /* LAYOUT WRAPPER */
    .shell {
      width: min(1120px, calc(100% - 24px));
      margin: 0 auto;
    }

    /* HEADER */
    header {
      background: #fbfdfc;
      border-bottom: 1px solid var(--line);
    }

    .topbar {
      display: flex;
      justify-content: space-between;
      align-items: center;
      min-height: 60px;
      gap: 12px;
    }

    /* TYPOGRAPHY */
    h1 {
      margin: 0;
      font-size: 20px;
      font-weight: 700;
    }

    .subtitle {
      margin-top: 2px;
      font-size: 12px;
      color: var(--muted);
    }

    /* STATUS */
    .status-pill {
      display: flex;
      align-items: center;
      gap: 6px;
      padding: 6px 10px;
      border: 1px solid var(--line);
      border-radius: 6px;
      font-size: 12px;
      background: var(--panel);
    }

    .dot {
      width: 8px;
      height: 8px;
      border-radius: 50%;
      background: var(--danger);
    }

    .dot.ok {
      background: var(--ok);
    }

    /* MAIN */
    main {
      padding: 12px 0 28px;
    }

    /* GRID */
    .grid {
      display: grid;
      grid-template-columns: 1fr 340px;
      gap: 12px;
    }

    /* PANEL */
    .panel {
      background: var(--panel);
      border: 1px solid var(--line);
      border-radius: 6px;
      overflow: hidden;
    }

    .panel-head {
      padding: 10px 14px;
      border-bottom: 1px solid var(--line);
      display: flex;
      justify-content: space-between;
      align-items: center;
    }

    .panel-title {
      margin: 0;
      font-size: 14px;
      font-weight: 700;
    }

    .panel-body {
      padding: 14px;
    }

    /* METRICS */
    .metrics {
      display: grid;
      grid-template-columns: repeat(4, 1fr);
      gap: 10px;
    }

    .metric {
      padding: 10px;
      background: var(--panel-2);
      border: 1px solid var(--line);
      border-radius: 6px;
      min-height: 80px;
    }

    .metric label {
      font-size: 11px;
      color: var(--muted);
      text-transform: uppercase;
    }

    .metric strong {
      display: block;
      margin-top: 6px;
      font-size: 20px;
    }

    /* TABLE */
    table {
      width: 100%;
      border-collapse: collapse;
      font-size: 13px;
    }

    th,
    td {
      padding: 9px 10px;
      border-bottom: 1px solid var(--line);
    }

    th {
      font-size: 11px;
      color: var(--muted);
      text-transform: uppercase;
      background: #fbfdfc;
    }

    .register-value {
      font-family: monospace;
      font-size: 12px;
    }

    /* FORM */
    .form-grid {
      display: grid;
      gap: 10px;
    }

    .field label {
      font-size: 12px;
      color: var(--muted);
    }

    input,
    select {
      width: 100%;
      height: 36px;
      padding: 0 10px;
      border: 1px solid var(--line);
      border-radius: 6px;
    }

    /* BUTTON */
    button {
      height: 36px;
      padding: 0 12px;
      border-radius: 6px;
      font-weight: 600;
      cursor: pointer;
    }

    .primary {
      background: var(--accent);
      color: #fff;
    }

    .secondary {
      background: #fff;
      border: 1px solid var(--line);
    }

    /* ACTIONS */
    .actions {
      display: flex;
      gap: 8px;
      margin-top: 6px;
    }

    /* NOTICE */
    .notice {
      margin-top: 10px;
      padding: 8px 10px;
      font-size: 12px;
      border-radius: 6px;
      display: none;
    }

    .notice.show {
      display: block;
    }

    /* STATUS BIT */
    .bits {
      display: grid;
      grid-template-columns: repeat(2, 1fr);
      gap: 8px;
    }

    .bit {
      display: flex;
      justify-content: space-between;
      align-items: center;
      height: 36px;
      padding: 0 8px;
      border: 1px solid var(--line);
      border-radius: 6px;
      font-size: 12px;
    }

    .bit span:last-child {
      font-weight: 700;
      color: var(--danger);
    }

    .bit.on span:last-child {
      color: var(--ok);
    }

    .config-status {
      margin-top: 10px;
    }

    .config-item span:last-child {
      color: var(--text);
    }

    /* RESPONSIVE */
    @media (max-width: 900px) {
      .grid {
        grid-template-columns: 1fr;
      }

      .metrics {
        grid-template-columns: repeat(2, 1fr);
      }
    }

    @media (max-width: 560px) {
      .topbar {
        flex-direction: column;
        align-items: flex-start;
      }

      .metrics,
      .bits {
        grid-template-columns: 1fr;
      }
    }
  </style>
</head>

<body>
  <header>
    <div class="shell topbar">
      <div>
        <h1>Modbus TCP Configuration</h1>
        <p class="subtitle">ESP32-S3 Industrial IoT</p>
      </div>
      <div class="status-pill"><span id="statusDot" class="dot"></span><span id="statusText">Memuat status</span></div>
    </div>
  </header>

  <main class="shell">
    <div class="grid">
      <section class="panel">
        <div class="panel-head">
          <h2 class="panel-title">Monitoring</h2>
          <button class="secondary" id="refreshBtn" type="button">Refresh</button>
        </div>
        <div class="panel-body">
          <div class="metrics">
            <div class="metric"><label>Temperature</label><strong id="tempValue">--.- C</strong></div>
            <div class="metric"><label>Vibration X</label><strong id="vibXValue">--.-</strong></div>
            <div class="metric"><label>Vibration Y</label><strong id="vibYValue">--.-</strong></div>
            <div class="metric"><label>Vibration Z</label><strong id="vibZValue">--.-</strong></div>
          </div>
        </div>
      </section>

      <aside class="panel">
        <div class="panel-head">
          <h2 class="panel-title">Konfigurasi</h2>
        </div>
        <div class="panel-body">
          <form id="configForm" class="form-grid">
            <div class="field">
              <label for="wifiSsid">WiFi SSID</label>
              <input id="wifiSsid" name="wifiSsid" type="text" autocomplete="off" value="">
            </div>
            <div class="field">
              <label for="wifiPassword">WiFi Password</label>
              <input id="wifiPassword" name="wifiPassword" type="password" autocomplete="new-password" placeholder="Kosongkan untuk tetap memakai password lama">
            </div>
            <div class="field">
              <label for="enabled">Server Modbus</label>
              <select id="enabled" name="enabled">
                <option value="1">Aktif</option>
                <option value="0">Nonaktif</option>
              </select>
            </div>
            <div class="field">
              <label for="unitId">Unit ID</label>
              <input id="unitId" name="unitId" type="number" min="1" max="247" value="1">
            </div>
            <div class="field">
              <label for="port">TCP Port</label>
              <input id="port" name="port" type="number" min="1" max="65535" value="502">
            </div>
            <div class="field">
              <label for="maxClients">Max Clients</label>
              <input id="maxClients" name="maxClients" type="number" min="1" max="8" value="4">
            </div>
            <div class="field">
              <label for="timeout">Timeout Client (ms)</label>
              <input id="timeout" name="timeout" type="number" min="500" max="30000" step="100" value="5000">
            </div>
            <div class="actions">
              <button class="primary" type="submit">Simpan</button>
              <button class="secondary" id="reloadBtn" type="button">Muat Ulang</button>
            </div>
          </form>
          <div id="notice" class="notice"></div>
        </div>
      </aside>

      <section class="panel">
        <div class="panel-head">
          <h2 class="panel-title">Holding Register</h2>
          <span id="ipInfo" class="subtitle">IP: -</span>
        </div>
        <table>
          <thead>
            <tr>
              <th>Address</th>
              <th>Nama</th>
              <th>Skala</th>
              <th>Raw</th>
            </tr>
          </thead>
          <tbody id="registerRows"></tbody>
        </table>
      </section>

      <section class="panel">
        <div class="panel-head">
          <h2 class="panel-title">Status Bit</h2>
        </div>
        <div class="panel-body">
          <div class="bits" id="statusBits"></div>
          <div class="bits config-status" id="modbusConfigBits"></div>
        </div>
      </section>
    </div>
  </main>

  <script>
    const registers = [
      ["40001", "Temperature", "x10 C"],
      ["40002", "Vibration X", "x10 m/s2"],
      ["40003", "Vibration Y", "x10 m/s2"],
      ["40004", "Vibration Z", "x10 m/s2"],
      ["40005", "System Status", "bitmask"],
      ["40006", "Error Code", "bitmask"],
      ["40007", "Connection Flag", "0/1"],
      ["40008", "Reserved", "-"],
      ["40009", "Reserved", "-"],
      ["40010", "Reserved", "-"]
    ];

    const statusLabels = [
      ["Sensor", 1],
      ["SD Card", 2],
      ["WiFi", 4],
      ["Modbus", 8]
    ];

    let configDirty = false;

    function signed16(value) {
      return value > 32767 ? value - 65536 : value;
    }

    function showNotice(message, ok = false) {
      const notice = document.getElementById("notice");
      notice.textContent = message;
      notice.style.background = ok ? "#ecfdf5" : "#fff7ed";
      notice.style.color = ok ? "#166534" : "#9a3412";
      notice.classList.add("show");
      window.setTimeout(() => notice.classList.remove("show"), 3500);
    }

    function setOnline(online, label) {
      document.getElementById("statusDot").classList.toggle("ok", online);
      document.getElementById("statusText").textContent = label;
    }

    function renderRegisters(values = []) {
      document.getElementById("registerRows").innerHTML = registers.map((row, index) => {
        const raw = values[index] !== undefined ? values[index] : 0;
        return `<tr><td>${row[0]}</td><td>${row[1]}</td><td>${row[2]}</td><td class="register-value">${raw}</td></tr>`;
      }).join("");
    }

    function renderBits(status = 0) {
      document.getElementById("statusBits").innerHTML = statusLabels.map(([label, bit]) => {
        const on = (status & bit) !== 0;
        return `<div class="bit ${on ? "on" : ""}"><span>${label}</span><span>${on ? "OK" : "OFF"}</span></div>`;
      }).join("");
    }

    function renderModbusConfig(data = {}) {
      const config = data.config || {};
      const enabled = config.enabled ? "Aktif" : "Nonaktif";
      const items = [
        ["WiFi Mode", data.mode !== undefined ? data.mode : "-"],
        ["WiFi SSID", data.wifiSsid !== undefined ? data.wifiSsid : "-"],
        ["Server", enabled],
        ["Unit ID", config.unitId !== undefined ? config.unitId : "-"],
        ["TCP Port", config.port !== undefined ? config.port : "-"],
        ["Max Clients", config.maxClients !== undefined ? config.maxClients : "-"],
        ["Timeout", `${config.timeoutMs !== undefined ? config.timeoutMs : "-"} ms`]
      ];
      document.getElementById("modbusConfigBits").innerHTML = items.map(([label, value]) => {
        return `<div class="bit config-item"><span>${label}</span><span>${value}</span></div>`;
      }).join("");
    }

    function syncConfigForm(config = {}) {
      if (configDirty) return;
      document.getElementById("wifiSsid").value = config.wifiSsid !== undefined ? config.wifiSsid : "";
      document.getElementById("wifiPassword").value = "";
      document.getElementById("enabled").value = config.enabled ? "1" : "0";
      document.getElementById("unitId").value = config.unitId !== undefined ? config.unitId : "";
      document.getElementById("port").value = config.port !== undefined ? config.port : "";
      document.getElementById("maxClients").value = config.maxClients !== undefined ? config.maxClients : "";
      document.getElementById("timeout").value = config.timeoutMs !== undefined ? config.timeoutMs : "";
    }

    async function loadStatus() {
      try {
        const response = await fetch("/api/modbus", { cache: "no-store" });
        if (!response.ok) throw new Error("HTTP " + response.status);
        const data = await response.json();
        const values = data.registers || [];
        document.getElementById("tempValue").textContent = (signed16(values[0] || 0) / 10).toFixed(1) + " C";
        document.getElementById("vibXValue").textContent = (signed16(values[1] || 0) / 10).toFixed(1);
        document.getElementById("vibYValue").textContent = (signed16(values[2] || 0) / 10).toFixed(1);
        document.getElementById("vibZValue").textContent = (signed16(values[3] || 0) / 10).toFixed(1);
        document.getElementById("ipInfo").textContent = `IP: ${data.ethernetIp || "-"}:${data.config.port}`;
        syncConfigForm({
          wifiSsid: data.wifiSsid,
          enabled: data.config.enabled,
          unitId: data.config.unitId,
          port: data.config.port,
          maxClients: data.config.maxClients,
          timeoutMs: data.config.timeoutMs
        });
        renderRegisters(values);
        renderBits(values[4] || 0);
        renderModbusConfig(data);
        setOnline(data.mode === "STA" && data.wifiConnected, data.mode === "AP" ? "AP konfigurasi" : (data.modbusRunning ? "Modbus aktif" : "Modbus nonaktif"));
      } catch (error) {
        setOnline(false, "Tidak terhubung");
        showNotice("Gagal membaca status perangkat");
      }
    }

    async function saveConfig(event) {
      event.preventDefault();
      const body = new URLSearchParams(new FormData(event.currentTarget));
      try {
        const response = await fetch("/api/modbus/config", {
          method: "POST",
          headers: { "Content-Type": "application/x-www-form-urlencoded" },
          body
        });
        if (!response.ok) throw new Error("HTTP " + response.status);
        configDirty = false;
        showNotice("Konfigurasi tersimpan", true);
        await loadStatus();
      } catch (error) {
        showNotice("Konfigurasi gagal disimpan");
      }
    }

    const configForm = document.getElementById("configForm");
    configForm.addEventListener("input", () => { configDirty = true; });
    configForm.addEventListener("change", () => { configDirty = true; });
    configForm.addEventListener("submit", saveConfig);
    document.getElementById("refreshBtn").addEventListener("click", loadStatus);
    document.getElementById("reloadBtn").addEventListener("click", () => {
      configDirty = false;
      loadStatus();
    });
    renderRegisters();
    renderBits();
    renderModbusConfig();
    loadStatus();
    window.setInterval(loadStatus, 2500);
  </script>
</body>

</html>
)MODBUS_PAGE";
