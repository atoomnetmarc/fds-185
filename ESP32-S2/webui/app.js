// FDS185 Game of Life Web UI - Vanilla ES6+
(() => {
  "use strict";

  const API = {
    status: "/api/status",
    session: "/api/session",
    login: "/api/login",
    logout: "/api/logout",
    regenerate: "/api/regenerate",
    wifi: "/api/wifi",
    time: "/api/time",
    hostname: "/api/hostname",
    otaUpload: "/api/ota/upload",
    clear: "/api/matrix/clear",
  };

  const WIFI_SLOTS = 10;
  const byId = (id) => document.getElementById(id);
  let unlocked = false;

  const toast = (message, isError = false) => {
    const el = byId("toast");
    el.textContent = message;
    el.className = `toast${isError ? " error" : ""} show`;
    clearTimeout(el._timeout);
    el._timeout = setTimeout(() => {
      el.className = "toast";
    }, 3000);
  };

  const escHtml = (value) =>
    String(value)
      .replace(/&/g, "\\x26amp;")
      .replace(/</g, "\\x26lt;")
      .replace(/>/g, "\\x26gt;")
      .replace(/"/g, "\\x26quot;");

  const formatBytes = (bytes) => {
    if (bytes < 1024) return `${bytes} B`;
    if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KiB`;
    return `${(bytes / (1024 * 1024)).toFixed(1)} MiB`;
  };

  const formatUptime = (seconds) => {
    const d = Math.floor(seconds / 86400);
    const h = Math.floor((seconds % 86400) / 3600);
    const m = Math.floor((seconds % 3600) / 60);
    const s = seconds % 60;
    return [d && `${d}d`, h && `${h}h`, m && `${m}m`, `${s}s`]
      .filter(Boolean)
      .join(" ");
  };

  const setText = (id, value) => {
    const el = byId(id);
    if (el) el.textContent = value || "--";
  };

  const applyState = (state) => {
    const badge = byId("status-badge");
    const apMode = state.portal || state.apActive;
    const online = apMode || state.connected;
    badge.className = `badge ${online ? "online" : "offline"}`;
    badge.textContent = apMode
      ? "config AP"
      : state.connected
        ? "station"
        : "offline";

    setText("ip-display", state.ip);
    setText("sys-ip4", state.ip);
    setText("sys-ip6", state.ip6);
    setText("sys-mdns", state.mdns);
    setText("sys-apip", state.apIP);
    setText("sys-hostname", state.hostname);
    setText("sys-version", state.version);
    setText("sys-uptime", formatUptime(state.uptime));
    setText("sys-heap", formatBytes(state.freeHeap));
    setText("sys-mac", state.mac);
    setText("sys-stations", state.stations);
    setText("sys-wifi", state.connected ? "connected" : "disconnected");
    setText("sys-ssid", state.ssid);
    setText("sys-appassword", apMode ? state.apPassword : "--");
  };

  const connectStream = () => {
    const source = new EventSource("/api/stream");
    const label = byId("stream-status");
    source.onopen = () => {
      label.textContent = "live";
      label.className = "stream-status ok";
    };
    source.onerror = () => {
      label.textContent = "reconnecting";
      label.className = "stream-status warn";
    };
    source.addEventListener("state", (event) =>
      applyState(JSON.parse(event.data)),
    );
  };

  const request = async (url, options = {}) => {
    const response = await fetch(url, options);
    return response.json();
  };

  const postJson = (url, body) =>
    request(url, {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(body),
    });

  const postForm = (url, params) => {
    const body = new URLSearchParams(params);
    return request(url, {
      method: "POST",
      headers: { "Content-Type": "application/x-www-form-urlencoded" },
      body: body.toString(),
    });
  };

  const applyAccess = () => {
    document.querySelectorAll("[data-access='settings']").forEach((el) => {
      el.classList.toggle("hidden", !unlocked);
    });
    byId("btn-login").classList.toggle("hidden", unlocked);
    byId("btn-logout").classList.toggle("hidden", !unlocked);
  };

  const loadSession = async () => {
    const session = await request(API.session);
    unlocked = session.unlocked;
    applyAccess();
  };

  const loadWifi = async () => {
    const data = await request(API.wifi);
    const networks = data.networks || [];
    const host = byId("wifi-slots");
    host.innerHTML = "";
    for (let i = 0; i < WIFI_SLOTS; i++) {
      const net = networks[i] || { ssid: "", pass: "" };
      const row = document.createElement("div");
      row.className = "wifi-row";
      row.innerHTML = `
        <input type="text" maxlength="32" placeholder="SSID ${i + 1}" value="${escHtml(net.ssid)}" />
        <input type="password" maxlength="64" placeholder="Password" value="${escHtml(net.pass)}" />`;
      host.appendChild(row);
    }
  };

  const loadTime = async () => {
    const time = await request(API.time);
    byId("timezone").value = time.timezone || "";
    const servers = time.servers || [];
    for (let i = 0; i < 3; i++) {
      byId(`ntp-server-${i}`).value = servers[i] || "";
    }
  };

  const loadStatus = async () => applyState(await request(API.status));

  const initTabs = () => {
    document.querySelectorAll(".tab").forEach((tab) => {
      tab.addEventListener("click", () => {
        document
          .querySelectorAll(".tab")
          .forEach((t) => t.classList.remove("active"));
        document
          .querySelectorAll(".tab-content")
          .forEach((c) => c.classList.remove("active"));
        tab.classList.add("active");
        byId(`tab-${tab.dataset.tab}`).classList.add("active");
      });
    });
  };

  const initEvents = () => {
    byId("btn-login").addEventListener("click", () => {
      byId("login-overlay").classList.remove("hidden");
      byId("login-password").focus();
    });

    byId("login-cancel").addEventListener("click", () => {
      byId("login-overlay").classList.add("hidden");
      byId("login-error").textContent = "";
    });

    byId("login-form").addEventListener("submit", async (event) => {
      event.preventDefault();
      try {
        const result = await postForm(API.login, {
          password: byId("login-password").value,
        });
        if (!result.ok) throw new Error("wrong password");
        byId("login-overlay").classList.add("hidden");
        byId("login-error").textContent = "";
        unlocked = true;
        applyAccess();
        await Promise.all([loadWifi(), loadTime()]);
        toast("Unlocked");
      } catch {
        byId("login-error").textContent = "Wrong password";
      }
    });

    byId("btn-logout").addEventListener("click", async () => {
      await fetch(API.logout, { method: "POST" });
      unlocked = false;
      applyAccess();
      toast("Logged out");
    });

    byId("show-pass").addEventListener("change", (event) => {
      document.querySelectorAll("#wifi-slots input").forEach((input) => {
        if (event.target.checked && input.type === "password")
          input.type = "text";
        if (!event.target.checked && input.type === "text")
          input.type = "password";
      });
    });

    byId("wifi-form").addEventListener("submit", async (event) => {
      event.preventDefault();
      const networks = [...byId("wifi-slots").children].map((row) => {
        const inputs = row.querySelectorAll("input");
        return { ssid: inputs[0].value, pass: inputs[1].value };
      });
      const result = await postJson(API.wifi, { networks });
      toast(result.ok ? "WiFi settings saved" : "Save failed", !result.ok);
    });

    byId("time-form").addEventListener("submit", async (event) => {
      event.preventDefault();
      const result = await postJson(API.time, {
        timezone: byId("timezone").value,
        servers: [0, 1, 2].map((i) => byId(`ntp-server-${i}`).value),
      });
      toast(result.ok ? "Time settings saved" : "Save failed", !result.ok);
    });

    byId("hostname-form").addEventListener("submit", async (event) => {
      event.preventDefault();
      const result = await postForm(API.hostname, {
        hostname: byId("hostname").value,
      });
      toast(result.ok ? "Hostname saved" : "Save failed", !result.ok);
    });

    byId("btn-regenerate").addEventListener("click", async () => {
      const result = await fetch(API.regenerate, { method: "POST" }).then((r) =>
        r.json(),
      );
      byId("regenerate-result").textContent = result.ok
        ? result.password
        : "Failed";
    });

    byId("btn-clear").addEventListener("click", async () => {
      await fetch(API.clear, { method: "POST" });
      toast("Matrix cleared");
    });

    byId("ota-upload").addEventListener("click", () => {
      const file = byId("ota-file").files[0];
      if (!file) {
        toast("Select a .bin file first", true);
        return;
      }
      const progress = byId("ota-progress");
      const status = byId("ota-status");
      const xhr = new XMLHttpRequest();
      xhr.open("POST", API.otaUpload);
      xhr.upload.onprogress = (event) => {
        if (event.lengthComputable) {
          progress.value = Math.round((event.loaded * 100) / event.total);
        }
      };
      xhr.onload = () => {
        status.textContent =
          xhr.status === 200
            ? "Upload complete. Rebooting..."
            : "Upload failed";
      };
      xhr.onerror = () => {
        status.textContent = "Upload failed";
      };
      xhr.send(file);
    });
  };

  initTabs();
  initEvents();
  connectStream();
  loadStatus();
  loadSession().then(() => {
    if (unlocked) Promise.all([loadWifi(), loadTime()]);
  });
})();
