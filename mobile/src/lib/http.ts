// Cliente HTTP minimalista para hablar con un nodo AutoRoller (contrato v1.2.0).
//
// Auth opcional: si pasas `token`, se inyecta como X-AutoRoller-Token. Una
// petición que devuelve 401 lanza `UnauthorizedError` que la UI captura para
// pedir el token al usuario.

import type {
    DeviceConfig,
    DeviceStatus,
    Favorite,
    Schedule,
    SetConfigResponse,
    WifiNetwork,
} from './types';

const TIMEOUT_MS = 4000;
const SCAN_TIMEOUT_MS = 15000;
const SCAN_POLL_MS = 700;
const OTA_TIMEOUT_MS = 60000;

export class UnauthorizedError extends Error {
    constructor() { super('unauthorized'); this.name = 'UnauthorizedError'; }
}

export function baseUrl(host: string): string {
    const cleaned = host.trim().replace(/\/+$/, '');
    if (cleaned.startsWith('http://') || cleaned.startsWith('https://')) return cleaned;
    return `http://${cleaned}`;
}

function authHeaders(token?: string): Record<string, string> {
    return token ? { 'X-AutoRoller-Token': token } : {};
}

function validatePercent(value: number, label = 'value'): number {
    if (!Number.isFinite(value)) {
        throw new Error(`${label} inválido`);
    }
    return Math.max(0, Math.min(100, Math.round(value)));
}

async function fetchRaw(
    url: string,
    token?: string,
    init?: RequestInit,
    timeoutMs = TIMEOUT_MS,
): Promise<Response> {
    const ctl = new AbortController();
    const timer = init?.signal ? null : setTimeout(() => ctl.abort(), timeoutMs);
    try {
        const headers = { ...authHeaders(token), ...((init?.headers as Record<string, string>) || {}) };
        const r = await fetch(url, { ...init, headers, signal: init?.signal ?? ctl.signal });
        if (r.status === 401) throw new UnauthorizedError();
        return r;
    } finally {
        if (timer !== null) clearTimeout(timer);
    }
}

async function fetchJson<T>(
    url: string,
    token?: string,
    init?: RequestInit,
    timeoutMs = TIMEOUT_MS,
): Promise<T> {
    const r = await fetchRaw(url, token, init, timeoutMs);
    if (!r.ok) throw new Error(`${r.status} ${r.statusText}`);
    const ct = r.headers.get('content-type') || '';
    if (ct.includes('application/json')) return (await r.json()) as T;
    return (await r.text()) as unknown as T;
}

const sleep = (ms: number) => new Promise((resolve) => setTimeout(resolve, ms));

export const api = {
    status: (host: string, token?: string) =>
        fetchJson<DeviceStatus>(`${baseUrl(host)}/api/status`, token),

    config: (host: string, token?: string) =>
        fetchJson<DeviceConfig>(`${baseUrl(host)}/api/config`, token),

    setConfig: (host: string, cfg: DeviceConfig, token?: string) =>
        fetchJson<SetConfigResponse>(`${baseUrl(host)}/api/config`, token, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify(cfg),
        }),

    scan: async (host: string, token?: string, maxWaitMs = SCAN_TIMEOUT_MS): Promise<{ networks: WifiNetwork[] }> => {
        const deadline = Date.now() + maxWaitMs;
        const url = `${baseUrl(host)}/api/scan`;
        while (true) {
            const r = await fetchRaw(url, token, undefined, TIMEOUT_MS);
            if (r.status === 202) {
                if (Date.now() + SCAN_POLL_MS > deadline) {
                    throw new Error('Timeout esperando escaneo WiFi');
                }
                await sleep(SCAN_POLL_MS);
                continue;
            }
            if (!r.ok) throw new Error(`${r.status} ${r.statusText}`);
            return (await r.json()) as { networks: WifiNetwork[] };
        }
    },

    schedules: (host: string, token?: string) =>
        fetchJson<{ schedules: Schedule[]; time: string }>(
            `${baseUrl(host)}/api/schedules`, token,
        ),

    setSchedule: (host: string, s: Schedule, token?: string) =>
        fetchJson<{ ok: boolean }>(`${baseUrl(host)}/api/schedules`, token, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify(s),
        }),

    deleteSchedule: (host: string, i: number, token?: string) =>
        fetchJson<{ ok: boolean }>(`${baseUrl(host)}/api/schedules?i=${encodeURIComponent(String(i))}`, token, {
            method: 'DELETE',
        }),

    favorites: (host: string, token?: string) =>
        fetchJson<{ favorites: Favorite[] }>(`${baseUrl(host)}/api/favorites`, token),

    setFavorite: (host: string, f: Favorite, token?: string) =>
        fetchJson<{ ok: boolean }>(`${baseUrl(host)}/api/favorites`, token, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify(f),
        }),

    deleteFavorite: (host: string, i: number, token?: string) =>
        fetchJson<{ ok: boolean }>(`${baseUrl(host)}/api/favorites?i=${encodeURIComponent(String(i))}`, token, {
            method: 'DELETE',
        }),

    goFavorite: (host: string, i: number, token?: string) => {
        if (!Number.isFinite(i)) throw new Error('Índice de favorita inválido');
        const idx = Math.trunc(i);
        return fetchJson<{ ok?: boolean }>(`${baseUrl(host)}/api/favorites/go?i=${idx}`, token, {
            method: 'POST',
        });
    },

    open:       (host: string, token?: string) => fetchJson<unknown>(`${baseUrl(host)}/api/open`,          token, { method: 'POST' }),
    close:      (host: string, token?: string) => fetchJson<unknown>(`${baseUrl(host)}/api/close`,         token, { method: 'POST' }),
    stop:       (host: string, token?: string) => fetchJson<unknown>(`${baseUrl(host)}/api/stop`,          token, { method: 'POST' }),
    set:        (host: string, value: number, token?: string) => {
        const v = validatePercent(value, 'Posición');
        return fetchJson<unknown>(`${baseUrl(host)}/api/set?value=${v}`, token, { method: 'POST' });
    },
    calibrate:  (host: string, token?: string) => fetchJson<unknown>(`${baseUrl(host)}/api/calibrate`,     token, { method: 'POST' }),
    reboot:     (host: string, token?: string) => fetchJson<unknown>(`${baseUrl(host)}/api/reboot`,        token, { method: 'POST' }),
    factory:    (host: string, token?: string) => fetchJson<unknown>(`${baseUrl(host)}/api/factory-reset`, token, { method: 'POST' }),
    forgetWifi: (host: string, token?: string) => fetchJson<unknown>(`${baseUrl(host)}/api/forget-wifi`,   token, { method: 'POST' }),
    setHere:    (host: string, value: number, token?: string) => {
        if (!Number.isFinite(value) || value < 0) throw new Error('Posición actual inválida (pasos ≥ 0)');
        const v = Math.round(value);
        return fetchJson<unknown>(`${baseUrl(host)}/api/set-here?value=${v}`, token, { method: 'POST' });
    },
    setMaxHere: (host: string, token?: string) =>
        fetchJson<unknown>(`${baseUrl(host)}/api/set-max-here`, token, { method: 'POST' }),
    setTime:    (host: string, epoch: number, token?: string) => {
        if (!Number.isFinite(epoch)) throw new Error('Epoch inválido');
        return fetchJson<{ ok?: boolean }>(`${baseUrl(host)}/api/time`, token, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ epoch: Math.floor(epoch) }),
        });
    },
    uploadOta:  (host: string, fileUri: string, token?: string, fileName = 'firmware.bin') => {
        const form = new FormData();
        form.append('firmware', {
            uri: fileUri,
            name: fileName,
            type: 'application/octet-stream',
        } as unknown as Blob);
        return fetchJson<{ ok?: boolean }>(`${baseUrl(host)}/api/ota`, token, {
            method: 'POST',
            body: form,
        }, OTA_TIMEOUT_MS);
    },
    bleControl: (host: string, action: 'on' | 'off', token?: string) =>
        fetchJson<unknown>(`${baseUrl(host)}/api/ble`, token, {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ action }),
        }),

    ping: async (host: string, token?: string): Promise<boolean> => {
        try { await api.status(host, token); return true; } catch { return false; }
    },
};
