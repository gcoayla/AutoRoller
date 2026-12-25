// AutoRoller — UI embebida (sin frameworks, XSS-safe, auth + WS backoff)

(() => {
    const $ = (id) => document.getElementById(id);
    const TOKEN_KEY = "autoroller.token";
    const DAY_LABELS = ["L", "M", "X", "J", "V", "S", "D"];

    const getToken = () => localStorage.getItem(TOKEN_KEY) || "";
    const setToken = (t) => {
        if (t) localStorage.setItem(TOKEN_KEY, t);
        else localStorage.removeItem(TOKEN_KEY);
    };

    let lastState = null;
    let configLoaded = false;
    let isDragging = false;
    let sliderTimer = null;
    let ws = null;
    let wsRetryTimer = null;
    let wsBackoffMs = 1000;
    let wsAuthBlocked = false;
    let promptActive = false;

    const showBanner = (msg) => {
        $("auth-banner-text").textContent = msg;
        $("auth-banner").classList.remove("hidden");
    };
    const hideBanner = () => $("auth-banner").classList.add("hidden");

    const promptForToken = (reason) => {
        if (promptActive) return false;
        promptActive = true;
        try {
            const t = prompt(reason || "Este nodo requiere un token de API. Introdúcelo:");
            if (t !== null && t.trim() !== "") {
                setToken(t.trim());
                wsAuthBlocked = false;
                wsBackoffMs = 1000;
                hideBanner();
                return true;
            }
            showBanner("Token requerido para consultar o controlar este nodo.");
            return false;
        } finally {
            setTimeout(() => { promptActive = false; }, 0);
        }
    };

    const authHeaders = () => {
        const t = getToken();
        return t ? { "X-AutoRoller-Token": t } : {};
    };

    async function call(path, init = {}, retried = false) {
        const usedToken = getToken();
        const headers = { ...authHeaders(), ...(init.headers || {}) };
        const r = await fetch(path, { ...init, headers });
        if (r.status === 401) {
            const currentToken = getToken();
            if (!retried && currentToken && currentToken !== usedToken) {
                return call(path, init, true);
            }
            if (!retried && promptForToken("Token inválido o requerido. Introdúcelo:")) {
                connectWs();
                return call(path, init, true);
            }
            showBanner("No autorizado (401). Configura el token de API.");
            throw new Error("unauthorized");
        }
        if (r.status === 429) {
            const retry = r.headers.get("Retry-After") || "30";
            showBanner(`Demasiados intentos fallidos. Espera ${retry} s.`);
            throw new Error("rate_limited");
        }
        return r;
    }

    const getJson = async (path) => {
        const r = await call(path);
        const data = await r.json().catch(() => ({}));
        if (!r.ok) throw new Error(data.error || `HTTP ${r.status}`);
        return data;
    };

    const postJson = async (path, body) => {
        const init = { method: "POST" };
        if (body !== undefined) {
            init.headers = { "Content-Type": "application/json" };
            init.body = JSON.stringify(body);
        }
        const r = await call(path, init);
        const data = await r.json().catch(() => ({}));
        if (!r.ok) throw new Error(data.error || `HTTP ${r.status}`);
        return data;
    };

    const delJson = async (path) => {
        const r = await call(path, { method: "DELETE" });
        const data = await r.json().catch(() => ({}));
        if (!r.ok) throw new Error(data.error || `HTTP ${r.status}`);
        return data;
    };

    const fmtUptime = (sec) => {
        if (sec == null) return "—";
        const d = Math.floor(sec / 86400);
        const h = Math.floor((sec % 86400) / 3600);
        const m = Math.floor((sec % 3600) / 60);
        return d ? `${d}d ${h}h ${m}m` : h ? `${h}h ${m}m` : `${m}m`;
    };

    // ---- WebSocket con wss:/ws: auto, auth primer mensaje y backoff exponencial
    const wsUrl = () => {
        const proto = location.protocol === "https:" ? "wss:" : "ws:";
        return `${proto}//${location.host}/ws`;
    };

    const scheduleWsReconnect = () => {
        if (wsAuthBlocked) return;
        clearTimeout(wsRetryTimer);
        wsRetryTimer = setTimeout(connectWs, wsBackoffMs);
        wsBackoffMs = Math.min(15000, wsBackoffMs * 2);
    };

    const connectWs = () => {
        clearTimeout(wsRetryTimer);
        if (ws) {
            try { ws.onclose = null; ws.close(); } catch {}
            ws = null;
        }
        try {
            ws = new WebSocket(wsUrl());
        } catch {
            scheduleWsReconnect();
            return;
        }
        ws.onopen = () => {
            wsBackoffMs = 1000;
            const tok = getToken();
            if (tok) {
                try { ws.send(JSON.stringify({ auth: tok })); } catch {}
            }
        };
        ws.onmessage = (ev) => {
            try {
                renderState(JSON.parse(ev.data));
                hideBanner();
            } catch {}
        };
        ws.onclose = (ev) => {
            if (ev && ev.code === 1008) {
                // No entrar en bucle de reconexión hasta que el usuario cambie el token.
                wsAuthBlocked = true;
                showBanner("WebSocket rechazado (token requerido o inválido).");
                return;
            }
            scheduleWsReconnect();
        };
    };

    // ---- render estado y configuración
    const renderState = (s) => {
        if (!s) return;
        lastState = s;
        $("device-name").textContent = s.device || "—";
        $("fw").textContent          = s.fw || "—";
        $("ip").textContent          = s.wifi_ip || "—";
        $("ssid").textContent        = s.wifi_ssid || "—";
        $("rssi").textContent        = s.wifi_rssi != null ? s.wifi_rssi : "—";
        $("time").textContent        = s.time || "—";
        $("mqtt-state").textContent  = s.mqtt_on ? (s.mqtt_conn ? "ok" : "desc.") : "off";
        $("ble").textContent         = s.ble_on ? (s.ble_conn ? "conectado" : "anunciando") : "off";
        $("uptime").textContent      = fmtUptime(s.uptime_s);

        const pct = s.percent ?? 0;
        if (!isDragging) {
            $("position-label").textContent = `${pct} %`;
            $("curtain").style.height = `${pct}%`;
            $("slider").value = pct;
        }

        const pill = $("state-pill");
        pill.textContent = (s.state || "·").replace("_", " ");
        pill.className = "pill " +
            (s.state === "idle"        ? "idle" :
             s.state === "calibrating" ? "calib" :
             s.state === "fault"       ? "fault" :
                                         "moving");

        const calibBadge = $("calib-badge");
        calibBadge.textContent = s.calibrated ? "Calibrado" : "Sin calibrar";
        calibBadge.className = "pill " + (s.calibrated ? "idle" : "calib");
        $("steps-badge").textContent = `${s.position ?? 0} / ${s.max ?? 0} pasos`;
        $("hw-badge").textContent = (s.hw_board && s.hw_driver)
            ? `${s.hw_board} · ${s.hw_driver}` : "—";
    };

    const setSecretPlaceholder = (id, isSet) => {
        const el = $(id);
        if (!el) return;
        el.value = "";
        el.placeholder = isSet ? "Configurada (vacío = mantener)" : "No configurada";
    };

    const renderConfig = (c) => {
        if (!c) return;
        const fields = [
            "hostname", "wifi_ssid",
            "mqtt_enabled", "mqtt_tls", "mqtt_host", "mqtt_port", "mqtt_user", "mqtt_base_topic",
            "mechanism_type", "limit_open", "limit_close",
            "max_speed_hz", "accel_hz_per_s", "led_brightness",
            "invert_direction", "use_endstops", "hold_torque",
            "ble_enabled", "ble_policy",
            "ntp_enabled", "ntp_server", "timezone",
        ];
        for (const k of fields) {
            const el = $(k);
            if (!el || c[k] === undefined) continue;
            if (el.type === "checkbox") el.checked = !!c[k];
            else el.value = c[k];
        }
        setSecretPlaceholder("wifi_password", c.wifi_password_set);
        setSecretPlaceholder("mqtt_password", c.mqtt_password_set);
        setSecretPlaceholder("api_token", c.api_token_set);
        setSecretPlaceholder("ble_passkey", c.ble_passkey_set);
        for (const id of ["clear_wifi_password", "clear_mqtt_password", "clear_api_token", "clear_ble_passkey"]) {
            if ($(id)) $(id).checked = false;
        }
        configLoaded = true;
        $("btn-save").disabled = false;
    };

    // ---- favoritas
    let cachedFavs = [];
    const renderFavorites = (list) => {
        cachedFavs = list || [];
        const host = $("favorites-list");
        host.textContent = "";
        const enabled = cachedFavs.filter((f) => f.enabled);
        if (!enabled.length) {
            host.textContent = "Sin favoritas guardadas.";
            return;
        }
        for (const f of enabled) {
            const item = document.createElement("div");
            item.className = "list-item list-row";
            const label = document.createElement("span");
            label.style.flex = "1";
            label.textContent = `#${f.i} ${f.name || "Favorita"} (${f.target_pct}%)`;
            const goBtn = document.createElement("button");
            goBtn.className = "primary tiny";
            goBtn.type = "button";
            goBtn.textContent = "Ir";
            goBtn.onclick = () => postJson(`/api/favorites/go?i=${f.i}`).catch((e) => alert(e.message));
            const delBtn = document.createElement("button");
            delBtn.className = "danger tiny";
            delBtn.type = "button";
            delBtn.textContent = "Borrar";
            delBtn.onclick = async () => {
                await delJson(`/api/favorites?i=${f.i}`);
                loadFavorites();
            };
            item.append(label, goBtn, delBtn);
            host.appendChild(item);
        }
    };

    const loadFavorites = () =>
        getJson("/api/favorites").then((d) => renderFavorites(d.favorites)).catch(() => {
            $("favorites-list").textContent = "No disponible (requiere auth).";
        });

    $("btn-add-fav").addEventListener("click", async () => {
        const host = $("favorites-list");
        const idx = cachedFavs.findIndex((f) => !f.enabled);
        const slot = idx >= 0 ? idx : 0;
        const editor = document.createElement("div");
        editor.className = "list-item";
        const row = document.createElement("div");
        row.className = "list-row";
        const sel = document.createElement("select");
        sel.style.width = "64px";
        sel.style.marginTop = "0";
        for (let i = 0; i < 6; i++) {
            const o = document.createElement("option");
            o.value = String(i); o.textContent = `#${i}`;
            if (i === slot) o.selected = true;
            sel.appendChild(o);
        }
        const nameIn = document.createElement("input");
        nameIn.type = "text"; nameIn.placeholder = "Nombre (máx 15 B)";
        nameIn.value = (cachedFavs[slot] && cachedFavs[slot].name) || "";
        const pctIn = document.createElement("input");
        pctIn.type = "number"; pctIn.min = "0"; pctIn.max = "100";
        pctIn.value = String(lastState ? (lastState.percent ?? 50) : 50);
        const saveBtn = document.createElement("button");
        saveBtn.className = "primary tiny"; saveBtn.type = "button"; saveBtn.textContent = "Guardar";
        saveBtn.onclick = async () => {
            try {
                await postJson("/api/favorites", {
                    i: Number(sel.value),
                    enabled: true,
                    name: nameIn.value,
                    target_pct: Number(pctIn.value),
                });
                loadFavorites();
            } catch (e) { alert(e.message); }
        };
        row.append(sel, nameIn, pctIn, saveBtn);
        editor.appendChild(row);
        host.prepend(editor);
    });

    // ---- horarios
    let cachedScheds = [];
    const renderSchedules = (list) => {
        cachedScheds = list || [];
        const host = $("schedules-list");
        host.textContent = "";
        const active = cachedScheds.filter((s) => s.enabled);
        if (!active.length) {
            host.textContent = "Sin horarios activos.";
            return;
        }
        for (const s of active) {
            const item = document.createElement("div");
            item.className = "list-item list-row";
            const hh = String(s.hour).padStart(2, "0");
            const mm = String(s.minute).padStart(2, "0");
            const days = DAY_LABELS.filter((_, bit) => s.days_mask & (1 << bit)).join("");
            const span = document.createElement("span");
            span.style.flex = "1";
            span.textContent = `#${s.i} ${hh}:${mm} → ${s.target_pct}% (${days || "—"})`;
            const delBtn = document.createElement("button");
            delBtn.className = "danger tiny"; delBtn.type = "button"; delBtn.textContent = "Borrar";
            delBtn.onclick = async () => {
                await delJson(`/api/schedules?i=${s.i}`);
                loadSchedules();
            };
            item.append(span, delBtn);
            host.appendChild(item);
        }
    };

    const loadSchedules = () =>
        getJson("/api/schedules").then((d) => renderSchedules(d.schedules)).catch(() => {
            $("schedules-list").textContent = "No disponible (requiere auth).";
        });

    $("btn-add-sched").addEventListener("click", () => {
        const host = $("schedules-list");
        const idx = cachedScheds.findIndex((s) => !s.enabled);
        const slot = idx >= 0 ? idx : 0;
        const editor = document.createElement("div");
        editor.className = "list-item";
        const row = document.createElement("div");
        row.className = "list-row";
        const sel = document.createElement("select");
        sel.style.width = "64px"; sel.style.marginTop = "0";
        for (let i = 0; i < 8; i++) {
            const o = document.createElement("option");
            o.value = String(i); o.textContent = `#${i}`;
            if (i === slot) o.selected = true;
            sel.appendChild(o);
        }
        const timeIn = document.createElement("input");
        timeIn.type = "time"; timeIn.value = "08:00";
        const pctIn = document.createElement("input");
        pctIn.type = "number"; pctIn.min = "0"; pctIn.max = "100"; pctIn.value = "0";
        const picker = document.createElement("div");
        picker.className = "day-picker";
        const dayInputs = [];
        DAY_LABELS.forEach((lbl, bit) => {
            const chip = document.createElement("label");
            chip.className = "day-chip on";
            const cb = document.createElement("input");
            cb.type = "checkbox"; cb.checked = true;
            cb.onchange = () => chip.classList.toggle("on", cb.checked);
            chip.append(cb, document.createTextNode(lbl));
            picker.appendChild(chip);
            dayInputs.push({ cb, bit });
        });
        const saveBtn = document.createElement("button");
        saveBtn.className = "primary tiny"; saveBtn.type = "button"; saveBtn.textContent = "Guardar";
        saveBtn.onclick = async () => {
            const [hh, mm] = (timeIn.value || "08:00").split(":").map(Number);
            let mask = 0;
            for (const d of dayInputs) if (d.cb.checked) mask |= (1 << d.bit);
            try {
                await postJson("/api/schedules", {
                    i: Number(sel.value),
                    enabled: true,
                    hour: hh,
                    minute: mm,
                    days_mask: mask,
                    target_pct: Number(pctIn.value),
                });
                loadSchedules();
            } catch (e) { alert(e.message); }
        };
        row.append(sel, timeIn, pctIn, saveBtn);
        editor.append(row, picker);
        host.prepend(editor);
    });

    // ---- carga inicial
    const bootstrapProtected = () => {
        getJson("/api/config").then(renderConfig).catch(() => {});
        loadFavorites();
        loadSchedules();
    };

    (async () => {
        try {
            const st = await getJson("/api/status");
            renderState(st);
            if (st && st.auth_required && !getToken()) {
                if (!promptForToken("Este nodo requiere un token de API. Introdúcelo:")) {
                    return;
                }
            }
        } catch {
            // Si /api/status falla temporalmente, continuar con el arranque habitual.
        }
        bootstrapProtected();
        connectWs();
    })();

    const refreshTokenFlow = () => {
        if (promptForToken("Introduce el token de API del nodo (vacío para cancelar):")) {
            bootstrapProtected();
            connectWs();
        }
    };
    $("btn-token").addEventListener("click", refreshTokenFlow);
    $("btn-auth-retry").addEventListener("click", refreshTokenFlow);

    // ---- controles
    $("btn-up").addEventListener("click",   () => postJson("/api/open").catch((e) => alert(e.message)));
    $("btn-down").addEventListener("click", () => postJson("/api/close").catch((e) => alert(e.message)));
    $("btn-stop").addEventListener("click", () => postJson("/api/stop").catch((e) => alert(e.message)));

    const slider = $("slider");
    const beginDrag = () => {
        isDragging = true;
        $("curtain").classList.add("dragging");
    };
    const endDrag = () => {
        if (!isDragging) return;
        isDragging = false;
        $("curtain").classList.remove("dragging");
        clearTimeout(sliderTimer);
        postJson(`/api/set?value=${slider.value}`).catch((e) => alert(e.message));
    };
    slider.addEventListener("pointerdown", beginDrag);
    slider.addEventListener("pointerup", endDrag);
    slider.addEventListener("pointercancel", endDrag);
    slider.addEventListener("input", () => {
        const v = slider.value;
        $("position-label").textContent = `${v} %`;
        $("curtain").style.height = `${v}%`;
        clearTimeout(sliderTimer);
        sliderTimer = setTimeout(() => {
            postJson(`/api/set?value=${v}`).catch(() => {});
        }, 180);
    });

    // ---- calibración manual y automática
    $("btn-set-here-0").addEventListener("click", () =>
        postJson("/api/set-here?value=0")
            .then(() => getJson("/api/status").then(renderState))
            .catch((e) => alert(e.message)));

    $("btn-set-here-max").addEventListener("click", () =>
        postJson("/api/set-max-here")
            .then(() => getJson("/api/status").then(renderState))
            .catch((e) => alert(e.message)));

    $("btn-calibrate").addEventListener("click", () => {
        if (confirm("¿Iniciar calibración automática? El motor buscará los topes.")) {
            postJson("/api/calibrate").catch((e) => alert(e.message));
        }
    });

    // ---- guardar configuración (nunca sobrescribe secretos vacíos ni manda números vacíos)
    const collectConfig = () => {
        const out = {};
        const textIds = ["hostname", "wifi_ssid", "mqtt_host", "mqtt_user", "mqtt_base_topic", "ntp_server", "timezone"];
        for (const id of textIds) {
            const el = $(id);
            if (el) out[id] = el.value;
        }
        const boolIds = ["mqtt_enabled", "mqtt_tls", "invert_direction", "use_endstops", "hold_torque", "ble_enabled", "ntp_enabled"];
        for (const id of boolIds) {
            const el = $(id);
            if (el) out[id] = el.checked;
        }
        const numIds = ["mqtt_port", "mechanism_type", "limit_open", "limit_close", "max_speed_hz", "accel_hz_per_s", "led_brightness", "ble_policy"];
        for (const id of numIds) {
            const el = $(id);
            if (!el || el.value === "") continue;
            const n = Number(el.value);
            if (!Number.isNaN(n)) out[id] = n;
        }

        // Secretos: solo enviar si el usuario escribió un valor nuevo o marcó borrar.
        const secrets = [
            ["wifi_password", "clear_wifi_password"],
            ["mqtt_password", "clear_mqtt_password"],
            ["api_token", "clear_api_token"],
        ];
        for (const [id, clearId] of secrets) {
            if ($(clearId) && $(clearId).checked) {
                out[clearId] = true;
            } else if ($(id) && $(id).value.length > 0) {
                out[id] = $(id).value;
            }
        }
        if ($("clear_ble_passkey") && $("clear_ble_passkey").checked) {
            out.clear_ble_passkey = true;
        } else if ($("ble_passkey") && $("ble_passkey").value !== "") {
            out.ble_passkey = Number($("ble_passkey").value);
        }
        return out;
    };

    $("btn-save").addEventListener("click", async () => {
        if (!configLoaded) return;
        const cfg = collectConfig();
        try {
            const r = await postJson("/api/config", cfg);
            if (cfg.api_token) setToken(cfg.api_token);
            if (cfg.clear_api_token) setToken("");
            alert(r.reboot_required
                ? "Guardado. Reinicia el nodo para aplicar todos los cambios."
                : "Configuración guardada.");
            getJson("/api/config").then(renderConfig).catch(() => {});
        } catch (e) {
            alert(`Error al guardar: ${e.message}`);
        }
    });

    // ---- BLE, NTP manual, sistema
    $("btn-ble-on").addEventListener("click",  () => postJson("/api/ble", { action: "on" }).catch((e) => alert(e.message)));
    $("btn-ble-off").addEventListener("click", () => postJson("/api/ble", { action: "off" }).catch((e) => alert(e.message)));

    $("btn-sync-browser-time").addEventListener("click", async () => {
        try {
            const epoch = Math.floor(Date.now() / 1000);
            const r = await postJson("/api/time", { epoch });
            alert(`Hora sincronizada: ${r.time}`);
            getJson("/api/status").then(renderState).catch(() => {});
        } catch (e) { alert(e.message); }
    });

    $("btn-forget-wifi").addEventListener("click", async () => {
        if (!confirm("¿Borrar credenciales WiFi y abrir el portal cautivo?")) return;
        try { await postJson("/api/forget-wifi"); } catch (e) { alert(e.message); }
    });
    $("btn-factory-reset").addEventListener("click", async () => {
        if (!confirm("Reset de fábrica: borra TODA la configuración. ¿Seguro?")) return;
        try { await postJson("/api/factory-reset"); } catch (e) { alert(e.message); }
    });
    $("btn-reboot").addEventListener("click", () =>
        postJson("/api/reboot").catch((e) => alert(e.message)));

    // ---- escaneo WiFi (con auth via call())
    const renderWifiList = (nets) => {
        const c = $("wifi-list");
        c.textContent = "";
        if (!nets || !nets.length) {
            c.textContent = "(sin redes)";
            return;
        }
        for (const n of nets) {
            const row = document.createElement("button");
            row.type = "button";
            row.className = "ghost";
            row.style.display = "block";
            row.style.width = "100%";
            row.style.textAlign = "left";
            row.style.margin = "4px 0";
            const lock = n.open ? "" : "🔒 ";
            row.textContent = `${lock}${n.ssid || "(oculta)"}  ${n.rssi} dBm`;
            row.onclick = () => { $("wifi_ssid").value = n.ssid || ""; };
            c.appendChild(row);
        }
    };

    $("btn-scan-wifi").addEventListener("click", async () => {
        $("wifi-list").textContent = "Buscando…";
        try {
            for (let i = 0; i < 6; i++) {
                const r = await call("/api/scan");
                if (r.status === 200) {
                    const data = await r.json();
                    renderWifiList(data.networks);
                    return;
                }
                await new Promise((res) => setTimeout(res, 1200));
            }
            $("wifi-list").textContent = "Tiempo agotado.";
        } catch (e) {
            $("wifi-list").textContent = `Error: ${e.message}`;
        }
    });

    // ---- subida OTA con progreso y auth header
    $("btn-ota-upload").addEventListener("click", () => {
        const fileIn = $("ota-file");
        const status = $("ota-status");
        const prog = $("ota-progress");
        const file = fileIn.files && fileIn.files[0];
        if (!file) {
            status.textContent = "Selecciona un archivo .bin primero.";
            return;
        }
        if (!confirm(`¿Subir "${file.name}" (${file.size} bytes) y reiniciar?`)) return;

        const form = new FormData();
        form.append("firmware", file, file.name);

        const xhr = new XMLHttpRequest();
        xhr.open("POST", "/api/ota", true);
        const tok = getToken();
        if (tok) xhr.setRequestHeader("X-AutoRoller-Token", tok);

        prog.hidden = false;
        prog.value = 0;
        status.textContent = "Subiendo…";
        $("btn-ota-upload").disabled = true;

        xhr.upload.onprogress = (ev) => {
            if (ev.lengthComputable) {
                const pct = Math.round((ev.loaded / ev.total) * 100);
                prog.value = pct;
                status.textContent = `Subiendo… ${pct}%`;
            }
        };
        xhr.onload = () => {
            $("btn-ota-upload").disabled = false;
            if (xhr.status === 200) {
                status.textContent = "Firmware actualizado. Reiniciando nodo…";
            } else if (xhr.status === 401) {
                status.textContent = "No autorizado (401). Configura el token.";
                promptForToken();
            } else {
                status.textContent = `Error OTA (HTTP ${xhr.status}): ${xhr.responseText}`;
            }
        };
        xhr.onerror = () => {
            $("btn-ota-upload").disabled = false;
            status.textContent = "Error de red durante OTA.";
        };
        xhr.send(form);
    });
})();
