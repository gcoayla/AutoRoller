// Zustand store para la lista de dispositivos (persistente con AsyncStorage).
// Los `apiToken` sensibles se almacenan exclusivamente en expo-secure-store
// (keyed por `autoroller_tok_<id>`), nunca en texto plano en AsyncStorage.

import AsyncStorage from '@react-native-async-storage/async-storage';
import * as SecureStore from 'expo-secure-store';
import { create } from 'zustand';
import { createJSONStorage, persist } from 'zustand/middleware';

import type { DeviceStatus, SavedDevice } from '@/lib/types';
import { usePresets } from './presets';

const TOKEN_PREFIX = 'autoroller_tok_';
const fallbackTokens = new Map<string, string>();

function tokenKey(deviceId: string): string {
    return `${TOKEN_PREFIX}${deviceId.replace(/[^a-zA-Z0-9._-]/g, '_')}`;
}

async function saveToken(deviceId: string, token?: string): Promise<void> {
    const key = tokenKey(deviceId);
    try {
        if (token) {
            await SecureStore.setItemAsync(key, token);
        } else {
            await SecureStore.deleteItemAsync(key);
        }
        fallbackTokens.delete(key);
    } catch {
        if (token) fallbackTokens.set(key, token);
        else fallbackTokens.delete(key);
    }
}

async function loadToken(deviceId: string): Promise<string | undefined> {
    const key = tokenKey(deviceId);
    try {
        const v = await SecureStore.getItemAsync(key);
        return v || undefined;
    } catch {
        return fallbackTokens.get(key);
    }
}

async function deleteToken(deviceId: string): Promise<void> {
    const key = tokenKey(deviceId);
    fallbackTokens.delete(key);
    try {
        await SecureStore.deleteItemAsync(key);
    } catch {}
}

type State = {
    devices: SavedDevice[];
    statuses: Record<string, DeviceStatus>;       // not persisted
    onlineMap: Record<string, boolean>;            // not persisted
    tokensHydrated: boolean;                       // not persisted

    add: (dev: SavedDevice) => void;
    update: (id: string, patch: Partial<SavedDevice>) => void;
    remove: (id: string) => void;
    /** Limpia el roomId de todos los devices que apuntan a `roomId`. */
    pruneRoom: (roomId: string) => void;
    setStatus: (id: string, st: DeviceStatus) => void;
    setOnline: (id: string, online: boolean) => void;
    toggleFavorite: (id: string) => void;
    findByHostname: (host: string) => SavedDevice | undefined;
    clear: () => void;
};

const PALETTE = [
    '#4EA1FF', '#B14EFF', '#4EFFB1', '#FFB04E',
    '#FF4E78', '#FFE74E', '#4EE6FF', '#FF7BD3',
];

export const useDevices = create<State>()(
    persist(
        (set, get) => ({
            devices: [],
            statuses: {},
            onlineMap: {},
            tokensHydrated: false,

            add: (dev) => {
                if (dev.apiToken) {
                    saveToken(dev.id, dev.apiToken).catch(() => {});
                }
                set((s) => {
                    if (s.devices.some((d) => d.id === dev.id)) return s;
                    const color = dev.color ?? PALETTE[s.devices.length % PALETTE.length];
                    return { devices: [...s.devices, { ...dev, color }] };
                });
            },

            update: (id, patch) => {
                if ('apiToken' in patch) {
                    saveToken(id, patch.apiToken).catch(() => {});
                }
                set((s) => ({
                    devices: s.devices.map((d) =>
                        d.id === id ? { ...d, ...patch } : d,
                    ),
                }));
            },

            remove: (id) => {
                deleteToken(id).catch(() => {});
                // Cascada: quita las referencias en presets antes de borrar.
                try { usePresets.getState().pruneDevice(id); } catch {}
                set((s) => ({
                    devices: s.devices.filter((d) => d.id !== id),
                    statuses: Object.fromEntries(
                        Object.entries(s.statuses).filter(([k]) => k !== id),
                    ),
                    onlineMap: Object.fromEntries(
                        Object.entries(s.onlineMap).filter(([k]) => k !== id),
                    ),
                }));
            },

            pruneRoom: (roomId) =>
                set((s) => ({
                    devices: s.devices.map((d) =>
                        d.roomId === roomId ? { ...d, roomId: undefined } : d,
                    ),
                })),

            setStatus: (id, st) =>
                set((s) => ({ statuses: { ...s.statuses, [id]: st } })),

            setOnline: (id, online) =>
                set((s) => ({ onlineMap: { ...s.onlineMap, [id]: online } })),

            toggleFavorite: (id) =>
                set((s) => ({
                    devices: s.devices.map((d) =>
                        d.id === id ? { ...d, favorite: !d.favorite } : d,
                    ),
                })),

            findByHostname: (host) =>
                get().devices.find(
                    (d) => d.hostname.toLowerCase() === host.toLowerCase(),
                ),

            clear: () => {
                const current = get().devices;
                for (const d of current) {
                    deleteToken(d.id).catch(() => {});
                }
                try { usePresets.getState().pruneAllDevices(); } catch {}
                set({ devices: [], statuses: {}, onlineMap: {} });
            },
        }),
        {
            name: 'autoroller.devices',
            storage: createJSONStorage(() => AsyncStorage),
            // Nunca persistimos status, onlineMap ni apiToken en AsyncStorage.
            partialize: (state) => ({
                devices: state.devices.map(({ apiToken: _tok, ...rest }) => rest),
            }) as any,
            version: 2,
            migrate: (persisted: any, _version) => {
                if (!persisted) return persisted;
                const rawList = Array.isArray(persisted.devices) ? persisted.devices : [];
                const list: SavedDevice[] = [];
                for (const d of rawList) {
                    if (!d || typeof d.id !== 'string' || typeof d.hostname !== 'string') continue;
                    // Migración v1 -> v2: mueve cualquier token en texto plano a SecureStore.
                    if (typeof d.apiToken === 'string' && d.apiToken.length > 0) {
                        saveToken(d.id, d.apiToken).catch(() => {});
                    }
                    const { apiToken: _dropped, ...safe } = d;
                    list.push(safe);
                }
                return { ...persisted, devices: list };
            },
            onRehydrateStorage: () => (state) => {
                if (!state) return;
                Promise.all(
                    state.devices.map(async (d) => ({
                        id: d.id,
                        token: await loadToken(d.id),
                    })),
                )
                    .then((entries) => {
                        const tokMap = new Map(entries.map((e) => [e.id, e.token]));
                        useDevices.setState((s) => ({
                            tokensHydrated: true,
                            devices: s.devices.map((d) => {
                                const hydrated = tokMap.get(d.id);
                                // Preserva un token recién escrito en memoria si difiere de undefined.
                                return d.apiToken ? d : (hydrated ? { ...d, apiToken: hydrated } : d);
                            }),
                        }));
                    })
                    .catch(() => {
                        useDevices.setState({ tokensHydrated: true });
                    });
            },
        },
    ),
);
