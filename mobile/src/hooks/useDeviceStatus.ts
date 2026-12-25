// Sondeo del estado del nodo, con dos transportes:
//   1) WebSocket en `/ws` (preferido): el nodo empuja cambios de estado
//      según ocurren, sin polling.
//   2) HTTP polling cada `intervalMs` (fallback): se activa si el WS no
//      conecta o se cae, y vuelve a intentar el WS pasados unos segundos.
//
// El primer disparo del polling se escalona con un offset determinístico
// por id para evitar avalanchas en la red doméstica si tienes muchos nodos.

import { useEffect, useRef } from 'react';

import { apiFor, hostOf } from '@/lib/device-client';
import type { DeviceStatus, SavedDevice } from '@/lib/types';
import { useDevices } from '@/store/devices';

function hashOffset(id: string, mod: number): number {
    let h = 0;
    for (let i = 0; i < id.length; i++) h = (h * 31 + id.charCodeAt(i)) | 0;
    return Math.abs(h) % mod;
}

export function useDeviceStatus(device: SavedDevice, intervalMs = 2500) {
    const setStatus = useDevices((s) => s.setStatus);
    const setOnline = useDevices((s) => s.setOnline);
    const update    = useDevices((s) => s.update);

    // Refs para no desmontar/reconectar el WebSocket en cada cambio de metadatos
    // (color, roomId, favorita, ip/hostname actualizados desde applyStatus, etc.).
    const deviceRef = useRef(device);
    deviceRef.current = device;

    const callbacksRef = useRef({ setStatus, setOnline, update });
    callbacksRef.current = { setStatus, setOnline, update };

    useEffect(() => {
        if (device.id === '__none__') return;

        let alive = true;
        let pollTimer: ReturnType<typeof setTimeout> | null = null;
        let ws: WebSocket | null = null;
        let wsRetryTimer: ReturnType<typeof setTimeout> | null = null;
        let pollMode = false;
        let authBlocked = false;

        const offset = hashOffset(device.id, intervalMs);

        const applyStatus = (st: DeviceStatus) => {
            const cur = deviceRef.current;
            const cbs = callbacksRef.current;
            cbs.setStatus(cur.id, st);
            cbs.setOnline(cur.id, true);
            if (st.wifi_ip && st.wifi_ip !== '0.0.0.0' && st.wifi_ip !== cur.ip) {
                cbs.update(cur.id, { ip: st.wifi_ip });
            }
            if (st.device && st.device !== cur.hostname) {
                cbs.update(cur.id, { hostname: st.device });
            }
        };

        // --- WebSocket -----------------------------------------------------
        const connectWS = () => {
            if (!alive || authBlocked) return;
            const cur = deviceRef.current;
            const host = hostOf(cur);
            try {
                // RN WebSocket no permite headers fiables en Android: pasamos
                // el token como query string (el firmware lo lee igual que de
                // los headers).
                const tokenQS = cur.apiToken
                    ? `?token=${encodeURIComponent(cur.apiToken)}`
                    : '';
                ws = new WebSocket(`ws://${host}/ws${tokenQS}`);
            } catch {
                startPolling();
                return;
            }
            ws.onopen = () => {
                pollMode = false;
                if (pollTimer) { clearTimeout(pollTimer); pollTimer = null; }
            };
            ws.onmessage = (ev) => {
                if (!alive) return;
                try {
                    const st = JSON.parse(String(ev.data)) as DeviceStatus;
                    applyStatus(st);
                } catch {}
            };
            ws.onerror = () => {
                // ignoramos; onclose se encargará
            };
            ws.onclose = (ev) => {
                if (!alive) return;
                // Código 1008 = Policy Violation (token inválido/ausente): no
                // reintentamos en bucle hasta que el usuario cambie `apiToken`.
                if (ev?.code === 1008) {
                    authBlocked = true;
                    callbacksRef.current.setOnline(deviceRef.current.id, false);
                    return;
                }
                if (!pollMode) {
                    callbacksRef.current.setOnline(deviceRef.current.id, false);
                    startPolling();
                }
                if (wsRetryTimer) clearTimeout(wsRetryTimer);
                wsRetryTimer = setTimeout(() => {
                    if (!alive || authBlocked) return;
                    connectWS();
                }, 8000);
            };
        };

        // --- HTTP polling fallback ----------------------------------------
        const tick = async () => {
            if (!alive) return;
            try {
                const st = await apiFor(deviceRef.current).status();
                if (!alive) return;
                applyStatus(st);
            } catch {
                // No pisar online=true si el WebSocket ya está abierto.
                if (alive && (!ws || ws.readyState !== WebSocket.OPEN)) {
                    callbacksRef.current.setOnline(deviceRef.current.id, false);
                }
            } finally {
                if (alive && pollMode) pollTimer = setTimeout(tick, intervalMs);
            }
        };

        const startPolling = () => {
            if (pollMode || authBlocked) return;
            pollMode = true;
            pollTimer = setTimeout(tick, offset);
        };

        connectWS();
        const safetyNet = setTimeout(() => {
            if (!alive || authBlocked) return;
            if (!ws || ws.readyState !== WebSocket.OPEN) startPolling();
        }, 4000);

        return () => {
            alive = false;
            clearTimeout(safetyNet);
            if (pollTimer) clearTimeout(pollTimer);
            if (wsRetryTimer) clearTimeout(wsRetryTimer);
            if (ws) {
                ws.onopen = ws.onclose = ws.onmessage = ws.onerror = null;
                try { ws.close(); } catch {}
            }
        };
    }, [device.id, device.apiToken, intervalMs]);
}
