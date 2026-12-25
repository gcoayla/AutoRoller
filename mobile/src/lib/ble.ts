// Wrapper sobre react-native-ble-plx para hablar con un nodo AutoRoller (v1.2.0).

import { BleManager, Device, Characteristic, BleError, State } from 'react-native-ble-plx';
import { Buffer } from 'buffer';
import { PermissionsAndroid, Platform } from 'react-native';

export const SVC          = '5a6f7e10-1a0e-4b0f-bd54-aaaa00000001';
export const CHR_REQUEST  = '5a6f7e10-1a0e-4b0f-bd54-aaaa00000002';
export const CHR_RESPONSE = '5a6f7e10-1a0e-4b0f-bd54-aaaa00000003';
export const CHR_STATUS   = '5a6f7e10-1a0e-4b0f-bd54-aaaa00000004';

let _manager: BleManager | null = null;
let _activeScanStop: (() => void) | null = null;

function manager(): BleManager {
    if (!_manager) _manager = new BleManager();
    return _manager;
}

// -----------------------------------------------------------------------------
//  Permisos Android y estado del adaptador
// -----------------------------------------------------------------------------
export async function requestPermissions(): Promise<boolean> {
    if (Platform.OS !== 'android') return true;
    const sdk = Number(Platform.Version);
    const perms: string[] =
        sdk >= 31
            ? [
                  PermissionsAndroid.PERMISSIONS.BLUETOOTH_SCAN,
                  PermissionsAndroid.PERMISSIONS.BLUETOOTH_CONNECT,
              ]
            : [PermissionsAndroid.PERMISSIONS.ACCESS_FINE_LOCATION];

    const res = await PermissionsAndroid.requestMultiple(perms as any);
    return Object.values(res).every((v) => v === PermissionsAndroid.RESULTS.GRANTED);
}

export async function ensurePoweredOn(): Promise<boolean> {
    const st = await manager().state();
    return st === State.PoweredOn;
}

// -----------------------------------------------------------------------------
//  Escaneo filtrado por SVC_UUID (evita spoofing por nombre)
// -----------------------------------------------------------------------------
export type ScanResult = {
    id: string;
    name: string;
    rssi: number;
};

export function scan(
    onFound: (d: ScanResult) => void,
    timeoutMs = 8000,
    onError?: (err: Error) => void,
): () => void {
    // Evita carreras si el usuario lanza un nuevo escaneo antes de terminar el previo.
    _activeScanStop?.();

    const seen = new Set<string>();
    let stopped = false;

    const stop = () => {
        if (stopped) return;
        stopped = true;
        clearTimeout(stopper);
        if (_activeScanStop === stop) _activeScanStop = null;
        try { manager().stopDeviceScan(); } catch {}
    };
    _activeScanStop = stop;

    const stopper = setTimeout(stop, timeoutMs);

    manager().state()
        .then((st) => {
            if (stopped) return;
            if (st !== State.PoweredOn) {
                onError?.(new Error(`Bluetooth no disponible (${st})`));
                stop();
                return;
            }
            manager().startDeviceScan([SVC], { allowDuplicates: false }, (err, dev) => {
                if (stopped) return;
                if (err) {
                    console.warn('[BLE] scan error', err);
                    onError?.(err);
                    stop();
                    return;
                }
                if (!dev) return;
                const advSvcs = (dev.serviceUUIDs || []).map((u) => u.toLowerCase());
                if (advSvcs.length > 0 && !advSvcs.includes(SVC.toLowerCase())) return;
                if (seen.has(dev.id)) return;
                seen.add(dev.id);
                onFound({
                    id: dev.id,
                    name: dev.name || dev.localName || 'AutoRoller',
                    rssi: dev.rssi ?? 0,
                });
            });
        })
        .catch((err) => {
            if (!stopped) {
                onError?.(err instanceof Error ? err : new Error(String(err)));
                stop();
            }
        });

    return stop;
}

// -----------------------------------------------------------------------------
//  Sesión con un nodo
// -----------------------------------------------------------------------------
type Waiter = {
    resolve: (v: any) => void;
    reject: (e: Error) => void;
    timer: ReturnType<typeof setTimeout>;
};

export class BleSession {
    private device: Device | null = null;
    private respSub: { remove: () => void } | null = null;
    private discSub: { remove: () => void } | null = null;
    private rawBuf: Buffer = Buffer.alloc(0);
    private waiters: Waiter[] = [];

    static async connect(id: string): Promise<BleSession> {
        const s = new BleSession();
        const dev = await manager().connectToDevice(id, { requestMTU: 247 });
        await dev.discoverAllServicesAndCharacteristics();
        s.device = dev;
        s.discSub = dev.onDisconnected(() => {
            s.handleDisconnect('BLE desconectado por el dispositivo');
        });
        s.respSub = dev.monitorCharacteristicForService(
            SVC,
            CHR_RESPONSE,
            (err, c) => s.onResponse(err, c),
        ) as any;
        return s;
    }

    private handleDisconnect(reason: string) {
        this.rawBuf = Buffer.alloc(0);
        const pending = this.waiters;
        this.waiters = [];
        for (const w of pending) {
            clearTimeout(w.timer);
            w.reject(new Error(reason));
        }
        try { this.respSub?.remove(); } catch {}
        try { this.discSub?.remove(); } catch {}
        this.respSub = null;
        this.discSub = null;
        this.device = null;
    }

    async disconnect() {
        const dev = this.device;
        this.handleDisconnect('BLE desconectado');
        try {
            if (dev) await dev.cancelConnection();
        } catch {}
    }

    private removeWaiter(target: Waiter) {
        const idx = this.waiters.indexOf(target);
        if (idx >= 0) this.waiters.splice(idx, 1);
    }

    private onResponse(err: BleError | null, c: Characteristic | null) {
        if (err) {
            // A menudo ocurre al cerrar el monitor; ignoramos si no hay waiters.
            return;
        }
        if (!c?.value) return;
        this.rawBuf = Buffer.concat([this.rawBuf, Buffer.from(c.value, 'base64')]);
        let idx: number;
        while ((idx = this.rawBuf.indexOf(0x0a)) !== -1) {
            const line = this.rawBuf.subarray(0, idx).toString('utf-8').trim();
            this.rawBuf = this.rawBuf.subarray(idx + 1);
            if (!line) continue;
            try {
                const obj = JSON.parse(line);
                const w = this.waiters.shift();
                if (w) {
                    clearTimeout(w.timer);
                    w.resolve(obj);
                }
            } catch {
                console.warn('[BLE] respuesta no parseable:', line);
            }
        }
    }

    request<T = any>(payload: Record<string, any>, timeoutMs = 8000): Promise<T> {
        const dev = this.device;
        if (!dev) return Promise.reject(new Error('no conectado'));
        const data = Buffer.from(JSON.stringify(payload) + '\n', 'utf-8');
        const chunkSize = Math.max(20, (dev.mtu ?? 23) - 3);

        return new Promise<T>((resolve, reject) => {
            const waiter: Waiter = {
                resolve,
                reject,
                timer: setTimeout(() => {
                    this.removeWaiter(waiter);
                    reject(new Error('timeout BLE'));
                }, timeoutMs),
            };
            this.waiters.push(waiter);

            (async () => {
                try {
                    for (let offset = 0; offset < data.length; offset += chunkSize) {
                        if (!this.device) throw new Error('BLE desconectado');
                        const chunk = data.subarray(offset, offset + chunkSize).toString('base64');
                        await this.device.writeCharacteristicWithoutResponseForService(
                            SVC,
                            CHR_REQUEST,
                            chunk,
                        );
                    }
                } catch (e: any) {
                    this.removeWaiter(waiter);
                    clearTimeout(waiter.timer);
                    reject(e instanceof Error ? e : new Error(String(e)));
                }
            })();
        });
    }

    // ----------------- helpers (op siempre al final para evitar override) -----------------
    info()                 { return this.request({ op: 'info' }); }
    status()               { return this.request({ op: 'status' }); }
    scanWifi()             { return this.request({ op: 'scan_wifi' }, 14000); }
    setWifi(ssid: string, password?: string) {
        const body: Record<string, any> = { op: 'set_wifi', ssid };
        if (password !== undefined) body.password = password;
        return this.request(body);
    }
    setMqtt(cfg: Record<string, any>)     { return this.request({ ...cfg, op: 'set_mqtt' }); }
    setHostname(hostname: string)         { return this.request({ op: 'set_hostname', hostname }); }
    setMotor(cfg: Record<string, any>)    { return this.request({ ...cfg, op: 'set_motor' }); }
    setLimits(limit_open: number, limit_close: number) {
        return this.request({ op: 'set_limits', limit_open, limit_close });
    }
    setTime(cfg: Record<string, any>)     { return this.request({ ...cfg, op: 'set_time' }); }
    setBle(cfg: Record<string, any>)      { return this.request({ ...cfg, op: 'set_ble' }); }
    setApiToken(api_token: string)        { return this.request({ op: 'set_api_token', api_token }); }
    getConfig()                           { return this.request({ op: 'get_config' }); }
    getSchedules()                        { return this.request({ op: 'get_schedules' }); }
    setSchedule(s: Record<string, any>)   { return this.request({ ...s, op: 'set_schedule' }); }
    delSchedule(i: number)                { return this.request({ op: 'del_schedule', i }); }
    getFavorites()                        { return this.request({ op: 'get_favorites' }); }
    setFavorite(f: Record<string, any>)   { return this.request({ ...f, op: 'set_favorite' }); }
    delFavorite(i: number)                { return this.request({ op: 'del_favorite', i }); }
    control(action: string, extra?: Record<string, any>) {
        return this.request({ ...extra, op: 'control', action });
    }
    calibrate()    { return this.request({ op: 'calibrate' }); }
    setHere(v: number) { return this.control('set_here', { value: v }); }
    setMaxHere()   { return this.control('set_max_here'); }
    goFavorite(i: number) { return this.control('go_favorite', { i }); }
    reboot()       { return this.request({ op: 'reboot' }); }
    factory()      { return this.request({ op: 'factory_reset' }); }
    bleOff()       { return this.request({ op: 'ble_off' }); }
}
