// Pantalla de control + configuración de un dispositivo concreto.
// Pestañas: Control · Programador · Ajustes · Avanzado.

import React, { useEffect, useMemo, useRef, useState } from 'react';
import { ActivityIndicator, Alert, Pressable, ScrollView, Text, View } from 'react-native';
import Slider from '@react-native-community/slider';
import { Buffer } from 'buffer';
import { Ionicons } from '@expo/vector-icons';
import { router, useLocalSearchParams } from 'expo-router';

import { Button } from '@/components/Button';
import { Card } from '@/components/Card';
import { CurtainViz } from '@/components/CurtainViz';
import { Field } from '@/components/Field';
import { PositionSlider } from '@/components/PositionSlider';
import { Screen } from '@/components/Screen';
import { Section } from '@/components/Section';
import { StatusPill } from '@/components/StatusPill';
import { Switch } from '@/components/Switch';
import { useDeviceStatus } from '@/hooks/useDeviceStatus';
import { apiFor, hostOf, UnauthorizedError } from '@/lib/device-client';
import { colors } from '@/lib/colors';
import type { DeviceConfig, DeviceStatus, Favorite, SavedDevice, Schedule } from '@/lib/types';
import { useDevices } from '@/store/devices';
import { useRooms } from '@/store/rooms';
import { useUi } from '@/store/ui';

type Tab = 'control' | 'sched' | 'config' | 'adv';

const FAV_NAME_MAX_BYTES = 15;

function truncateUtf8(input: string, maxBytes: number): string {
    let out = '';
    let bytes = 0;
    for (const ch of input) {
        const len = Buffer.byteLength(ch, 'utf-8');
        if (bytes + len > maxBytes) break;
        out += ch;
        bytes += len;
    }
    return out;
}

function safeClampInt(raw: string, min: number, max: number, fallback: number): number {
    if (!raw.trim()) return min;
    const parsed = Number.parseInt(raw, 10);
    if (!Number.isFinite(parsed)) return fallback;
    return Math.max(min, Math.min(max, parsed));
}

function formatUptime(sec?: number): string {
    if (sec === undefined || !Number.isFinite(sec)) return '—';
    const s = Math.max(0, Math.floor(sec));
    const d = Math.floor(s / 86400);
    const h = Math.floor((s % 86400) / 3600);
    const m = Math.floor((s % 3600) / 60);
    if (d > 0) return `${d}d ${h}h ${m}m`;
    if (h > 0) return `${h}h ${m}m`;
    return `${m}m ${s % 60}s`;
}

export default function DeviceDetail() {
    const { id } = useLocalSearchParams<{ id: string }>();
    const devId = String(id);
    const device  = useDevices((s) => s.devices.find((d) => d.id === devId));
    // Selectores granulares (Zustand v5 no admite equalityFn).
    const percent     = useDevices((s) => s.statuses[devId]?.percent ?? 0);
    const stState     = useDevices((s) => s.statuses[devId]?.state);
    const calibrated  = useDevices((s) => s.statuses[devId]?.calibrated);
    const wifi_rssi   = useDevices((s) => s.statuses[devId]?.wifi_rssi);
    const wifi_ip     = useDevices((s) => s.statuses[devId]?.wifi_ip);
    const fw          = useDevices((s) => s.statuses[devId]?.fw);
    const uptime_s    = useDevices((s) => s.statuses[devId]?.uptime_s);
    const position    = useDevices((s) => s.statuses[devId]?.position);
    const max         = useDevices((s) => s.statuses[devId]?.max);
    const hw_board    = useDevices((s) => s.statuses[devId]?.hw_board);
    const hw_driver   = useDevices((s) => s.statuses[devId]?.hw_driver);
    const hw_led      = useDevices((s) => s.statuses[devId]?.hw_led);
    const hw_buttons  = useDevices((s) => s.statuses[devId]?.hw_buttons);
    const hw_endstops = useDevices((s) => s.statuses[devId]?.hw_endstops);
    const status: DeviceStatus = {
        percent, state: stState, calibrated, wifi_rssi, wifi_ip,
        fw, uptime_s, position, max, hw_board, hw_driver, hw_led, hw_buttons, hw_endstops,
    };
    const online     = useDevices((s) => s.onlineMap[devId]);
    const remove     = useDevices((s) => s.remove);
    const fav        = useDevices((s) => s.toggleFavorite);
    const toast      = useUi((s) => s.push);

    const [tab, setTab] = useState<Tab>('control');

    useEffect(() => {
        if (!device) router.back();
    }, [device]);

    // hook siempre llamado: si no hay device, pasa un placeholder seguro
    useDeviceStatus(device ?? { id: '__none__', hostname: '__none__', addedAt: 0 });

    if (!device) return null;

    const tint = device.color || colors.primary;

    const confirmRemove = () => {
        Alert.alert(
            `Eliminar "${device.hostname}"`,
            'Se quitará de tu lista local y de tus presets. El nodo físico seguirá funcionando.',
            [
                { text: 'Cancelar', style: 'cancel' },
                {
                    text: 'Eliminar',
                    style: 'destructive',
                    onPress: () => {
                        remove(device.id);
                        router.back();
                        toast('Dispositivo eliminado', 'info');
                    },
                },
            ],
        );
    };

    return (
        <Screen>
            <Header
                hostname={device.hostname}
                host={hostOf(device)}
                status={status}
                online={online}
                fav={device.favorite}
                onFav={() => fav(device.id)}
                onRemove={confirmRemove}
            />

            {/* Tabs */}
            <View className="flex-row mt-2 mb-4 p-1 rounded-2xl border border-border" style={{ backgroundColor: 'rgba(255,255,255,0.03)' }}>
                <TabBtn label="Control"     active={tab === 'control'} onPress={() => setTab('control')} />
                <TabBtn label="Programador" active={tab === 'sched'}   onPress={() => setTab('sched')}   />
                <TabBtn label="Ajustes"     active={tab === 'config'}  onPress={() => setTab('config')}  />
                <TabBtn label="Avanzado"    active={tab === 'adv'}     onPress={() => setTab('adv')}     />
            </View>

            <ScrollView showsVerticalScrollIndicator={false} contentContainerStyle={{ paddingBottom: 60 }}>
                {tab === 'control' && <ControlTab device={device} percent={percent} tint={tint} />}
                {tab === 'sched'   && <SchedTab   device={device} />}
                {tab === 'config'  && <ConfigTab  device={device} status={status} />}
                {tab === 'adv'     && <AdvancedTab device={device} status={status} onRemove={confirmRemove} />}
            </ScrollView>
        </Screen>
    );
}

// ---------------------------------------------------------------------------
//  Bloque de error + desbloqueo de token (reutilizado en pestañas)
// ---------------------------------------------------------------------------
function LoadErrorCard({
    device,
    error,
    unauthorized,
    onRetry,
}: {
    device: SavedDevice;
    error: string;
    unauthorized: boolean;
    onRetry: () => void;
}) {
    const updateDevice = useDevices((s) => s.update);
    const toast = useUi((s) => s.push);
    const [tokenInput, setTokenInput] = useState(device.apiToken ?? '');

    const unlock = () => {
        const clean = tokenInput.trim();
        updateDevice(device.id, { apiToken: clean || undefined });
        toast('Token local actualizado', 'info');
        setTimeout(onRetry, 50);
    };

    return (
        <Card className="mb-3">
            <View className="flex-row items-center mb-2">
                <Ionicons
                    name={unauthorized ? 'lock-closed-outline' : 'alert-circle-outline'}
                    size={18}
                    color={unauthorized ? colors.warn : colors.danger}
                />
                <Text className="text-fg font-semibold text-base ml-2">
                    {unauthorized ? 'Nodo protegido con token' : 'Error al cargar'}
                </Text>
            </View>
            <Text className="text-muted text-sm mb-3">
                {unauthorized
                    ? 'Este nodo exige el header X-AutoRoller-Token. Introduce el token guardado en el dispositivo para desbloquearlo.'
                    : error}
            </Text>
            {unauthorized ? (
                <>
                    <Field
                        label="Token API local"
                        value={tokenInput}
                        onChangeText={setTokenInput}
                        autoCapitalize="none"
                        autoCorrect={false}
                        secureTextEntry
                        placeholder="Introduce el token del nodo"
                    />
                    <View className="flex-row gap-2">
                        <View className="flex-1">
                            <Button label="Desbloquear" full onPress={unlock} />
                        </View>
                        <View className="flex-1">
                            <Button label="Reintentar" variant="ghost" full onPress={onRetry} />
                        </View>
                    </View>
                </>
            ) : (
                <Button label="Reintentar" variant="ghost" full onPress={onRetry} />
            )}
        </Card>
    );
}

// ---------------------------------------------------------------------------
//  Header
// ---------------------------------------------------------------------------
function Header({
    hostname, host, status, online, fav, onFav, onRemove,
}: {
    hostname: string;
    host: string;
    status?: DeviceStatus;
    online?: boolean;
    fav?: boolean;
    onFav: () => void;
    onRemove: () => void;
}) {
    return (
        <View className="mt-3 mb-3 flex-row items-center justify-between">
            <Pressable onPress={() => router.back()} className="p-2 -ml-2" android_ripple={{ color: 'rgba(255,255,255,0.05)', borderless: true }}>
                <Ionicons name="chevron-back" size={22} color={colors.fg} />
            </Pressable>
            <View className="flex-1 mx-2">
                <Text className="text-fg text-lg font-semibold" numberOfLines={1}>{hostname}</Text>
                <View className="flex-row items-center mt-0.5">
                    <Text className="text-muted text-xs flex-1" numberOfLines={1}>{host}</Text>
                    <StatusPill state={status?.state} online={online} />
                </View>
            </View>
            <Pressable onPress={onFav} className="p-2" android_ripple={{ color: 'rgba(255,255,255,0.05)', borderless: true }}>
                <Ionicons name={fav ? 'star' : 'star-outline'} size={20} color={fav ? colors.warn : colors.muted} />
            </Pressable>
            <Pressable onPress={onRemove} className="p-2 -mr-2" android_ripple={{ color: 'rgba(255,255,255,0.05)', borderless: true }}>
                <Ionicons name="trash-outline" size={20} color={colors.muted} />
            </Pressable>
        </View>
    );
}

function TabBtn({
    label, active, onPress,
}: { label: string; active: boolean; onPress: () => void }) {
    return (
        <Pressable
            onPress={onPress}
            className="flex-1 items-center py-2 rounded-xl"
            style={{
                backgroundColor: active ? 'rgba(78,161,255,0.18)' : 'transparent',
            }}
            android_ripple={{ color: 'rgba(255,255,255,0.05)' }}
        >
            <Text
                className="text-xs font-semibold"
                style={{ color: active ? colors.primary : colors.muted }}
            >
                {label}
            </Text>
        </Pressable>
    );
}

// ---------------------------------------------------------------------------
//  Control
// ---------------------------------------------------------------------------
function ControlTab({ device, percent, tint }: { device: SavedDevice; percent: number; tint: string }) {
    const [local, setLocal] = useState<number | null>(null);
    const draggingRef = useRef(false);
    const toast = useUi((s) => s.push);
    const client = apiFor(device);

    // No pisar el valor del slider mientras el usuario está arrastrando.
    useEffect(() => {
        if (!draggingRef.current && local !== null) setLocal(null);
        // eslint-disable-next-line react-hooks/exhaustive-deps
    }, [percent]);

    const v = local ?? percent;

    const send = async (a: 'open' | 'close' | 'stop' | 'set', value?: number) => {
        try {
            if (a === 'set' && value !== undefined) await client.set(value);
            else if (a !== 'set') await client[a]();
            toast('OK', 'ok');
        } catch (e: any) {
            toast(e.message, 'error');
        }
    };

    return (
        <View>
            <Card className="mb-3">
                <CurtainViz percent={v} tint={tint} height={220} />
            </Card>

            <Card className="mb-3">
                <PositionSlider
                    value={v}
                    onChange={(x) => {
                        draggingRef.current = true;
                        setLocal(x);
                    }}
                    onCommit={async (x) => {
                        draggingRef.current = false;
                        await send('set', x);
                        setLocal(null);
                    }}
                    tint={tint}
                />
            </Card>

            <Card className="mb-3">
                <View className="flex-row gap-2">
                    <View className="flex-1">
                        <Button label="Subir" full onPress={() => send('open')} icon={<Ionicons name="arrow-up" size={14} color="#061226" />} />
                    </View>
                    <View className="flex-1">
                        <Button label="Parar" variant="warn" full onPress={() => send('stop')} icon={<Ionicons name="square" size={14} color={colors.warn} />} />
                    </View>
                    <View className="flex-1">
                        <Button label="Bajar" full onPress={() => send('close')} icon={<Ionicons name="arrow-down" size={14} color="#061226" />} />
                    </View>
                </View>
            </Card>

            <FavoritesPanel device={device} currentPct={Math.round(v)} tint={tint} />
        </View>
    );
}

// ---------------------------------------------------------------------------
//  Panel de favoritas dentro de Control
// ---------------------------------------------------------------------------
function FavoritesPanel({
    device, currentPct, tint,
}: { device: SavedDevice; currentPct: number; tint: string }) {
    const client = apiFor(device);
    const toast = useUi((s) => s.push);

    const [list, setList]     = useState<Favorite[] | null>(null);
    const [editing, setEditing] = useState<Favorite | null>(null);
    const [limOpen,  setLimOpen]  = useState(0);
    const [limClose, setLimClose] = useState(100);
    const [err, setErr]       = useState<string | null>(null);

    const reload = async () => {
        setErr(null);
        try {
            const [favs, cfg] = await Promise.all([
                client.favorites(),
                client.config().catch(() => null),
            ]);
            setList(favs.favorites);
            if (cfg) {
                setLimOpen(typeof cfg.limit_open === 'number' ? cfg.limit_open : 0);
                setLimClose(typeof cfg.limit_close === 'number' ? cfg.limit_close : 100);
            }
        } catch (e: any) {
            setErr(e?.message || 'No se pudieron cargar las favoritas');
        }
    };
    useEffect(() => { reload(); }, [device.id, device.ip, device.apiToken]);

    const clampToLimits = (v: number) =>
        Math.min(limClose, Math.max(limOpen, Math.round(v)));

    const apply = async (f: Favorite) => {
        try {
            if (f.i >= 0 && f.i <= 3) {
                await client.goFavorite(f.i);
            } else {
                await client.set(clampToLimits(f.target_pct));
            }
            toast(`→ ${f.name || `${f.target_pct} %`}`, 'ok');
        } catch (e: any) {
            toast(e.message, 'error');
        }
    };

    const startNew = () => {
        const empty = list?.find((x) => !x.enabled);
        if (!empty) {
            toast(`Ya tienes el máximo de favoritas (${list?.length ?? 4})`, 'info');
            return;
        }
        setEditing({ ...empty, enabled: true, name: '', target_pct: clampToLimits(currentPct) });
    };

    const saveEditing = async () => {
        if (!editing) return;
        const cleanName = truncateUtf8(editing.name.trim(), FAV_NAME_MAX_BYTES);
        if (!cleanName) {
            toast('Pon un nombre a la favorita', 'error');
            return;
        }
        try {
            await client.setFavorite({ ...editing, name: cleanName });
            toast('Favorita guardada', 'ok');
            setEditing(null);
            reload();
        } catch (e: any) {
            toast(e.message, 'error');
        }
    };

    const removeFav = async (i: number) => {
        try {
            await client.deleteFavorite(i);
            reload();
        } catch (e: any) {
            toast(e.message, 'error');
        }
    };

    if (editing) {
        const byteCount = Buffer.byteLength(editing.name, 'utf-8');
        return (
            <Card>
                <Section
                    title={list?.[editing.i]?.enabled ? 'Editar favorita' : 'Nueva favorita'}
                    subtitle={`Slot #${editing.i + 1} de ${list?.length ?? 4}`}
                />
                <Field
                    label="Nombre"
                    value={editing.name}
                    onChangeText={(t) => setEditing({ ...editing, name: truncateUtf8(t, FAV_NAME_MAX_BYTES) })}
                    placeholder="Día, Lectura, Cine…"
                    hint={`${byteCount}/${FAV_NAME_MAX_BYTES} bytes UTF-8`}
                    autoFocus
                />
                <View className="flex-row justify-between mb-1">
                    <Text className="text-muted text-xs uppercase tracking-widest">Posición</Text>
                    <Text className="text-fg font-mono text-sm">{editing.target_pct} %</Text>
                </View>
                <Slider
                    style={{ width: '100%', height: 32 }}
                    minimumValue={limOpen}
                    maximumValue={limClose}
                    step={1}
                    value={Math.min(limClose, Math.max(limOpen, editing.target_pct))}
                    minimumTrackTintColor={tint}
                    maximumTrackTintColor="rgba(255,255,255,0.10)"
                    thumbTintColor={tint}
                    onValueChange={(v) => setEditing({ ...editing, target_pct: Math.round(v) })}
                />
                {limOpen > 0 || limClose < 100 ? (
                    <Text className="text-muted text-xs mt-0.5">
                        Limitado a {limOpen}–{limClose} % por los topes del nodo.
                    </Text>
                ) : null}
                <Pressable
                    onPress={() => setEditing({ ...editing, target_pct: clampToLimits(currentPct) })}
                    className="mt-2 self-start"
                    android_ripple={{ color: 'rgba(255,255,255,0.05)' }}
                >
                    <View className="flex-row items-center px-3 py-1.5 rounded-md" style={{ backgroundColor: 'rgba(78,161,255,0.10)' }}>
                        <Ionicons name="locate-outline" size={12} color={colors.primary} style={{ marginRight: 4 }} />
                        <Text className="text-primary text-xs font-semibold">Usar posición actual ({clampToLimits(currentPct)} %)</Text>
                    </View>
                </Pressable>

                <View className="flex-row gap-2 mt-3">
                    <View className="flex-1">
                        <Button label="Cancelar" variant="ghost" full onPress={() => setEditing(null)} />
                    </View>
                    <View className="flex-1">
                        <Button label="Guardar" full onPress={saveEditing} />
                    </View>
                </View>
            </Card>
        );
    }

    const enabled = list?.filter((f) => f.enabled) ?? [];
    return (
        <Card>
            <View className="flex-row items-center justify-between mb-2">
                <Text className="text-muted text-xs uppercase tracking-widest">Favoritas</Text>
                <Pressable onPress={startNew} android_ripple={{ color: 'rgba(255,255,255,0.05)' }}>
                    <View className="flex-row items-center px-3 py-1.5 rounded-md" style={{ backgroundColor: 'rgba(78,161,255,0.12)' }}>
                        <Ionicons name="add" size={12} color={colors.primary} style={{ marginRight: 4 }} />
                        <Text className="text-primary text-xs font-semibold">Capturar actual</Text>
                    </View>
                </Pressable>
            </View>

            {err ? (
                <View className="flex-row items-center justify-between">
                    <Text className="text-danger text-xs flex-1 mr-2">{err}</Text>
                    <Pressable onPress={reload}>
                        <Text className="text-primary text-xs font-semibold">Reintentar</Text>
                    </Pressable>
                </View>
            ) : enabled.length === 0 ? (
                <Text className="text-muted text-sm">
                    Aún no tienes favoritas. Posiciona la cortina como quieras y pulsa "Capturar actual"
                    para guardarla con un nombre.
                </Text>
            ) : (
                <View className="flex-row flex-wrap gap-2">
                    {enabled.map((f) => {
                        const outOfLimits = f.target_pct < limOpen || f.target_pct > limClose;
                        return (
                        <View
                            key={f.i}
                            className="rounded-2xl overflow-hidden border border-border"
                            style={{ backgroundColor: 'rgba(255,255,255,0.03)' }}
                        >
                            <Pressable onPress={() => apply(f)} android_ripple={{ color: 'rgba(255,255,255,0.05)' }}>
                                <View className="flex-row items-center px-3 py-2.5">
                                    <Ionicons name="star" size={12} color={tint} style={{ marginRight: 6 }} />
                                    <Text className="text-fg text-sm font-semibold mr-2">{f.name || `#${f.i + 1}`}</Text>
                                    <Text className="text-muted text-xs font-mono">{f.target_pct}%</Text>
                                    {outOfLimits ? (
                                        <Ionicons
                                            name="warning"
                                            size={12}
                                            color={colors.warn}
                                            style={{ marginLeft: 6 }}
                                        />
                                    ) : null}
                                </View>
                            </Pressable>
                            <View className="flex-row border-t border-border">
                                <Pressable
                                    onPress={() => setEditing(f)}
                                    className="flex-1 items-center py-1.5"
                                    android_ripple={{ color: 'rgba(255,255,255,0.05)' }}
                                >
                                    <Ionicons name="create-outline" size={14} color={colors.muted} />
                                </Pressable>
                                <View className="w-px" style={{ backgroundColor: colors.border }} />
                                <Pressable
                                    onPress={() => removeFav(f.i)}
                                    className="flex-1 items-center py-1.5"
                                    android_ripple={{ color: 'rgba(255,255,255,0.05)' }}
                                >
                                    <Ionicons name="trash-outline" size={14} color={colors.muted} />
                                </Pressable>
                            </View>
                        </View>
                        );
                    })}
                </View>
            )}
        </Card>
    );
}

// ---------------------------------------------------------------------------
//  Programador
// ---------------------------------------------------------------------------
const DAY_LABELS = ['L', 'M', 'X', 'J', 'V', 'S', 'D'];

function SchedTab({ device }: { device: SavedDevice }) {
    const [list, setList] = useState<Schedule[] | null>(null);
    const [time, setTime] = useState<string>('');
    const [busy, setBusy] = useState(false);
    const [loadErr, setLoadErr] = useState<string | null>(null);
    const [unauth, setUnauth] = useState(false);
    const [editing, setEditing] = useState<Schedule | null>(null);
    const toast = useUi((s) => s.push);
    const client = apiFor(device);

    const reload = async () => {
        setBusy(true);
        setLoadErr(null);
        setUnauth(false);
        try {
            const r = await client.schedules();
            setList(r.schedules);
            setTime(r.time);
        } catch (e: any) {
            setUnauth(e instanceof UnauthorizedError);
            setLoadErr(e?.message || 'Error cargando programaciones');
        } finally {
            setBusy(false);
        }
    };

    useEffect(() => { reload(); }, [device.id, device.ip, device.apiToken]);

    const syncClockFromPhone = async () => {
        try {
            await client.setTime(Math.floor(Date.now() / 1000));
            toast('Hora sincronizada desde el móvil', 'ok');
            reload();
        } catch (e: any) {
            toast(e.message, 'error');
        }
    };

    const saveOne = async (s: Schedule) => {
        try {
            await client.setSchedule(s);
            toast('Programación guardada', 'ok');
            setEditing(null);
            reload();
        } catch (e: any) {
            toast(e.message, 'error');
        }
    };

    const deleteOne = async (i: number) => {
        try {
            await client.deleteSchedule(i);
            reload();
        } catch (e: any) {
            toast(e.message, 'error');
        }
    };

    if (busy && !list) {
        return <Card className="items-center py-6"><ActivityIndicator color={colors.primary} /></Card>;
    }

    if (loadErr && !list) {
        return <LoadErrorCard device={device} error={loadErr} unauthorized={unauth} onRetry={reload} />;
    }

    if (editing) {
        return (
            <ScheduleEditor
                value={editing}
                onCancel={() => setEditing(null)}
                onSave={saveOne}
            />
        );
    }

    return (
        <View>
            <Card className="mb-3 flex-row items-center justify-between">
                <View className="flex-1 pr-2">
                    <Text className="text-muted text-xs uppercase tracking-widest">Hora del nodo</Text>
                    <Text className="text-fg font-mono">{time || '— sin sincronizar —'}</Text>
                </View>
                <Pressable onPress={syncClockFromPhone} className="px-2.5 py-1.5 rounded-lg mr-1" style={{ backgroundColor: 'rgba(78,161,255,0.12)' }}>
                    <Text className="text-primary text-xs font-semibold">Sincronizar</Text>
                </Pressable>
                <Pressable onPress={reload} className="p-2" android_ripple={{ color: 'rgba(255,255,255,0.08)', borderless: true }}>
                    <Ionicons name="refresh" size={18} color={colors.muted} />
                </Pressable>
            </Card>

            {(list || []).map((s) => (
                <ScheduleRow key={s.i} s={s} onEdit={() => setEditing({ ...s })} onDelete={() => deleteOne(s.i)} />
            ))}
        </View>
    );
}

function ScheduleRow({
    s, onEdit, onDelete,
}: { s: Schedule; onEdit: () => void; onDelete: () => void }) {
    const used = s.enabled || s.hour !== 0 || s.minute !== 0 || s.target_pct !== 0;
    return (
        <Card className="mb-2">
            <Pressable onPress={onEdit} android_ripple={{ color: 'rgba(255,255,255,0.04)' }}>
                <View className="flex-row items-center justify-between">
                    <View className="flex-1">
                        <View className="flex-row items-baseline">
                            <Text className="text-fg font-mono text-2xl">
                                {String(s.hour).padStart(2, '0')}:{String(s.minute).padStart(2, '0')}
                            </Text>
                            <Text className="text-muted text-sm ml-3">
                                → {s.target_pct} %
                            </Text>
                            {!s.enabled && used ? (
                                <Text className="text-muted text-xs ml-3">(desactivada)</Text>
                            ) : null}
                        </View>
                        <View className="flex-row mt-2">
                            {DAY_LABELS.map((d, i) => {
                                const on = (s.days_mask & (1 << i)) !== 0;
                                return (
                                    <View
                                        key={i}
                                        className="w-7 h-7 rounded-full items-center justify-center mr-1.5"
                                        style={{
                                            backgroundColor: on ? 'rgba(78,161,255,0.18)' : 'transparent',
                                            borderWidth: 1,
                                            borderColor: on ? colors.primary : colors.border,
                                        }}
                                    >
                                        <Text
                                            className="text-xs font-semibold"
                                            style={{ color: on ? colors.primary : colors.muted }}
                                        >
                                            {d}
                                        </Text>
                                    </View>
                                );
                            })}
                        </View>
                    </View>
                    <View className="ml-2 items-end">
                        <Pressable onPress={onDelete} className="p-1.5" android_ripple={{ color: 'rgba(255,255,255,0.05)', borderless: true }}>
                            <Ionicons name="trash-outline" size={16} color={colors.muted} />
                        </Pressable>
                        <Ionicons name="chevron-forward" size={16} color={colors.muted} style={{ marginTop: 8 }} />
                    </View>
                </View>
            </Pressable>
        </Card>
    );
}

function ScheduleEditor({
    value, onCancel, onSave,
}: { value: Schedule; onCancel: () => void; onSave: (v: Schedule) => void }) {
    const [s, set] = useState<Schedule>(value);
    const update = (patch: Partial<Schedule>) => set((prev) => ({ ...prev, ...patch }));
    const toggleDay = (i: number) =>
        update({ days_mask: s.days_mask ^ (1 << i) });

    return (
        <Card>
            <Section title={`Programación #${s.i + 1}`} subtitle="Editar" />
            <Switch label="Activada" value={s.enabled} onValueChange={(v) => update({ enabled: v })} />

            <View className="flex-row mt-2">
                <View className="flex-1 mr-2">
                    <Field
                        label="Hora (0-23)"
                        keyboardType="number-pad"
                        value={String(s.hour)}
                        onChangeText={(t) => update({ hour: safeClampInt(t, 0, 23, s.hour) })}
                    />
                </View>
                <View className="flex-1">
                    <Field
                        label="Minuto (0-59)"
                        keyboardType="number-pad"
                        value={String(s.minute)}
                        onChangeText={(t) => update({ minute: safeClampInt(t, 0, 59, s.minute) })}
                    />
                </View>
            </View>

            <Field
                label="Posición objetivo (0-100 %)"
                keyboardType="number-pad"
                value={String(s.target_pct)}
                onChangeText={(t) => update({ target_pct: safeClampInt(t, 0, 100, s.target_pct) })}
                hint="0 = totalmente arriba, 100 = totalmente abajo"
            />

            <Text className="text-muted text-xs uppercase tracking-widest mb-2">Días</Text>
            <View className="flex-row mb-3">
                {DAY_LABELS.map((d, i) => {
                    const on = (s.days_mask & (1 << i)) !== 0;
                    return (
                        <Pressable key={i} onPress={() => toggleDay(i)} className="mr-1.5">
                            <View
                                className="w-9 h-9 rounded-full items-center justify-center"
                                style={{
                                    backgroundColor: on ? 'rgba(78,161,255,0.20)' : 'transparent',
                                    borderWidth: 1,
                                    borderColor: on ? colors.primary : colors.border,
                                }}
                            >
                                <Text
                                    className="text-sm font-semibold"
                                    style={{ color: on ? colors.primary : colors.muted }}
                                >
                                    {d}
                                </Text>
                            </View>
                        </Pressable>
                    );
                })}
            </View>

            <View className="flex-row gap-2 mt-2">
                <View className="flex-1">
                    <Button label="Cancelar" variant="ghost" full onPress={onCancel} />
                </View>
                <View className="flex-1">
                    <Button label="Guardar" full onPress={() => onSave(s)} />
                </View>
            </View>
        </Card>
    );
}

// ---------------------------------------------------------------------------
//  Ajustes (Diagnóstico / WiFi / MQTT / Motor / Límites / NTP / Seguridad)
// ---------------------------------------------------------------------------
const MECHANISMS = [
    { v: 0, label: 'Chain puller (no invasivo)' },
    { v: 1, label: 'In-tube (tubular)' },
];

function ConfigTab({ device, status }: { device: SavedDevice; status: DeviceStatus }) {
    const [cfg, setCfg] = useState<DeviceConfig | null>(null);
    const [busy, setBusy] = useState(false);
    const [loadErr, setLoadErr] = useState<string | null>(null);
    const [unauth, setUnauth] = useState(false);

    // Drafts separados para no sobrescribir secretos con vacío.
    const [wifiSsidDraft, setWifiSsidDraft] = useState('');
    const [wifiPassDraft, setWifiPassDraft] = useState('');
    const [mqttPassDraft, setMqttPassDraft] = useState('');
    const [mqttPortDraft, setMqttPortDraft] = useState('1883');
    const [maxSpeedDraft, setMaxSpeedDraft] = useState('2400');
    const [accelDraft, setAccelDraft] = useState('3000');
    const [ledBrightDraft, setLedBrightDraft] = useState('64');
    const [nodeTokenDraft, setNodeTokenDraft] = useState('');
    const [localTokenDraft, setLocalTokenDraft] = useState(device.apiToken ?? '');
    const [rebootNeeded, setRebootNeeded] = useState(false);

    const toast = useUi((s) => s.push);
    const client = apiFor(device);
    const updateDevice = useDevices((s) => s.update);

    const syncNumericDrafts = (loaded: DeviceConfig) => {
        setMqttPortDraft(String(loaded.mqtt_port ?? 1883));
        setMaxSpeedDraft(String(loaded.max_speed_hz ?? 2400));
        setAccelDraft(String(loaded.accel_hz_per_s ?? 3000));
        setLedBrightDraft(String(loaded.led_brightness ?? 64));
    };

    const reload = async () => {
        setLoadErr(null);
        setUnauth(false);
        try {
            const loaded = await client.config();
            setCfg(loaded);
            syncNumericDrafts(loaded);
            setLocalTokenDraft(device.apiToken ?? '');
        } catch (e: any) {
            setUnauth(e instanceof UnauthorizedError);
            setLoadErr(e?.message || 'Error cargando configuración');
        }
    };
    useEffect(() => { reload(); }, [device.id, device.ip, device.apiToken]);

    const save = async (patch: DeviceConfig, opts?: { newLocalToken?: string | undefined; clearDrafts?: () => void }) => {
        if (!cfg) return;
        const prev = cfg;
        setCfg({ ...cfg, ...patch });
        setBusy(true);
        try {
            const resp = await client.setConfig(patch);
            const tokenChanged = !!(opts && 'newLocalToken' in opts);
            if (tokenChanged) {
                updateDevice(device.id, { apiToken: opts!.newLocalToken });
                setLocalTokenDraft(opts!.newLocalToken ?? '');
            }
            opts?.clearDrafts?.();
            if (resp && typeof resp === 'object' && resp.reboot_required) {
                setRebootNeeded(true);
                toast('Guardado — requiere reinicio', 'info');
            } else {
                toast('Guardado', 'ok');
            }
            // Refresca flags *_set desde el dispositivo (si el token cambió, useEffect recargará con el nuevo token)
            if (!tokenChanged) {
                client.config().then((fresh) => {
                    setCfg(fresh);
                    syncNumericDrafts(fresh);
                }).catch(() => {});
            }
        } catch (e: any) {
            setCfg(prev);
            toast(e.message, 'error');
        } finally {
            setBusy(false);
        }
    };

    const applyWifi = () => {
        if (!cfg) return;
        const patch: DeviceConfig = {};
        if (wifiSsidDraft.trim()) patch.wifi_ssid = wifiSsidDraft.trim();
        if (wifiPassDraft.length > 0) patch.wifi_password = wifiPassDraft;
        if (Object.keys(patch).length === 0) {
            toast('Escribe un nuevo SSID o contraseña', 'info');
            return;
        }
        save(patch, {
            clearDrafts: () => {
                setWifiSsidDraft('');
                setWifiPassDraft('');
            },
        });
    };

    const applyMqtt = () => {
        if (!cfg) return;
        const port = safeClampInt(mqttPortDraft, 1, 65535, cfg.mqtt_port ?? 1883);
        setMqttPortDraft(String(port));
        const patch: DeviceConfig = {
            mqtt_host: cfg.mqtt_host,
            mqtt_port: port,
            mqtt_user: cfg.mqtt_user,
            mqtt_base_topic: cfg.mqtt_base_topic,
            mqtt_tls: !!cfg.mqtt_tls,
        };
        if (mqttPassDraft.length > 0) patch.mqtt_password = mqttPassDraft;
        save(patch, { clearDrafts: () => setMqttPassDraft('') });
    };

    const confirmClearApiToken = () => {
        Alert.alert(
            'Quitar token API del nodo',
            'Cualquier dispositivo en tu red local podrá controlar el motor y cambiar ajustes sin autenticación. ¿Seguro?',
            [
                { text: 'Cancelar', style: 'cancel' },
                {
                    text: 'Quitar token',
                    style: 'destructive',
                    onPress: () => save(
                        { clear_api_token: true },
                        { newLocalToken: undefined, clearDrafts: () => setNodeTokenDraft('') },
                    ),
                },
            ],
        );
    };

    const confirmReboot = () => {
        Alert.alert(
            'Reiniciar nodo',
            'El nodo tardará unos segundos en volver a conectarse a tu red.',
            [
                { text: 'Cancelar', style: 'cancel' },
                {
                    text: 'Reiniciar',
                    onPress: async () => {
                        try {
                            await client.reboot();
                            setRebootNeeded(false);
                            toast('Reiniciando...', 'info');
                        } catch (e: any) {
                            toast(e.message, 'error');
                        }
                    },
                },
            ],
        );
    };

    if (loadErr && !cfg) {
        return <LoadErrorCard device={device} error={loadErr} unauthorized={unauth} onRetry={reload} />;
    }

    if (!cfg) {
        return <Card className="items-center py-6"><ActivityIndicator color={colors.primary} /></Card>;
    }

    return (
        <View>
            {rebootNeeded ? (
                <Card className="mb-3" style={{ borderColor: colors.warn }}>
                    <View className="flex-row items-center justify-between">
                        <Text className="text-warn text-xs font-semibold flex-1 mr-2">
                            Hay cambios pendientes de reinicio.
                        </Text>
                        <Button label="Reiniciar" compact variant="warn" onPress={confirmReboot} />
                    </View>
                </Card>
            ) : null}

            {/* Diagnóstico hardware */}
            <Card className="mb-3">
                <Section title="Diagnóstico de hardware" />
                <DiagRow label="Firmware" value={status.fw || '—'} />
                <DiagRow label="Placa" value={status.hw_board || cfg.hw_board || '—'} />
                <DiagRow label="Driver motor" value={status.hw_driver || cfg.hw_driver || '—'} />
                <DiagRow label="LED" value={String(status.hw_led ?? cfg.hw_led ?? '—')} />
                <DiagRow label="Botones" value={String(status.hw_buttons ?? cfg.hw_buttons ?? '—')} />
                <DiagRow label="Endstops" value={String(status.hw_endstops ?? cfg.hw_endstops ?? '—')} />
                <DiagRow label="Uptime" value={formatUptime(status.uptime_s)} />
                <DiagRow label="Posición / máx" value={status.position != null && status.max != null ? `${status.position} / ${status.max}` : '—'} />
                <DiagRow label="Calibrado" value={status.calibrated ? 'Sí' : 'No'} />
                <DiagRow label="Señal WiFi" value={status.wifi_rssi != null ? `${status.wifi_rssi} dBm` : '—'} />
            </Card>

            <Card className="mb-3">
                <Section title="WiFi" subtitle={cfg.wifi_password_set ? 'Clave configurada' : 'Sin clave'} />
                <Field label="SSID actual" editable={false} value={cfg.wifi_ssid || '—'} />
                <Field
                    label="Cambiar SSID"
                    placeholder="Dejar vacío para no cambiar"
                    value={wifiSsidDraft}
                    onChangeText={setWifiSsidDraft}
                    autoCapitalize="none"
                />
                <Field
                    label="Nueva contraseña WiFi"
                    placeholder={cfg.wifi_password_set ? 'Vacía = conservar actual' : '••••••••'}
                    value={wifiPassDraft}
                    onChangeText={setWifiPassDraft}
                    secureTextEntry
                />
                <Button label="Aplicar WiFi" full disabled={busy} onPress={applyWifi} />
            </Card>

            <Card className="mb-3">
                <Section title="MQTT" subtitle={cfg.mqtt_password_set ? 'Clave configurada' : undefined} />
                <Switch label="Habilitar" value={!!cfg.mqtt_enabled} onValueChange={(v) => save({ mqtt_enabled: v })} />
                <Switch label="Usar TLS" value={!!cfg.mqtt_tls} onValueChange={(v) => save({ mqtt_tls: v })} hint="Recomendado con puerto 8883" />
                <Field label="Host" value={cfg.mqtt_host || ''} onChangeText={(t) => setCfg({ ...cfg, mqtt_host: t })} autoCapitalize="none" placeholder="192.168.1.10" />
                <Field label="Puerto" value={mqttPortDraft} keyboardType="number-pad" onChangeText={(t) => setMqttPortDraft(t.replace(/[^0-9]/g, ''))} />
                <Field label="Topic base" value={cfg.mqtt_base_topic || ''} onChangeText={(t) => setCfg({ ...cfg, mqtt_base_topic: t })} autoCapitalize="none" />
                <Field label="Usuario" value={cfg.mqtt_user || ''} onChangeText={(t) => setCfg({ ...cfg, mqtt_user: t })} autoCapitalize="none" />
                <Field
                    label="Nueva contraseña MQTT"
                    placeholder={cfg.mqtt_password_set ? 'Vacía = conservar actual' : '—'}
                    value={mqttPassDraft}
                    onChangeText={setMqttPassDraft}
                    secureTextEntry
                />
                <Button label="Aplicar MQTT" full disabled={busy} onPress={applyMqtt} />
            </Card>

            <Card className="mb-3">
                <Section title="Motor y hardware" />
                <Switch label="Invertir dirección" value={!!cfg.invert_direction} onValueChange={(v) => save({ invert_direction: v })} />
                <Switch label="Usar finales de carrera" value={!!cfg.use_endstops} onValueChange={(v) => save({ use_endstops: v })} />
                <Switch
                    label="Hold torque (mantener par)"
                    value={!!cfg.hold_torque}
                    onValueChange={(v) => save({ hold_torque: v })}
                    hint="Mantiene bobinas energizadas en reposo (más consumo/calor)."
                />
                <Text className="text-muted text-xs uppercase tracking-widest mt-2 mb-1.5">Tipo de mecanismo</Text>
                <View className="flex-row gap-2 mb-3">
                    {MECHANISMS.map((m) => {
                        const sel = (cfg.mechanism_type ?? 0) === m.v;
                        return (
                            <Pressable
                                key={m.v}
                                onPress={() => save({ mechanism_type: m.v })}
                                className="flex-1 px-3 py-2 rounded-xl items-center"
                                style={{
                                    backgroundColor: sel ? 'rgba(78,161,255,0.18)' : 'rgba(255,255,255,0.04)',
                                    borderWidth: 1,
                                    borderColor: sel ? colors.primary : colors.border,
                                }}
                            >
                                <Text className="text-xs font-semibold text-center" style={{ color: sel ? colors.primary : colors.muted }}>
                                    {m.label}
                                </Text>
                            </Pressable>
                        );
                    })}
                </View>
                <Field
                    label="Velocidad máx (Hz)"
                    value={maxSpeedDraft}
                    keyboardType="number-pad"
                    onChangeText={(t) => setMaxSpeedDraft(t.replace(/[^0-9]/g, ''))}
                />
                <Field
                    label="Aceleración (Hz/s)"
                    value={accelDraft}
                    keyboardType="number-pad"
                    onChangeText={(t) => setAccelDraft(t.replace(/[^0-9]/g, ''))}
                />
                <Field
                    label="Brillo LED (0–255)"
                    value={ledBrightDraft}
                    keyboardType="number-pad"
                    onChangeText={(t) => setLedBrightDraft(t.replace(/[^0-9]/g, ''))}
                />
                <Button
                    label="Aplicar motor"
                    full
                    disabled={busy}
                    onPress={() => {
                        const spd = safeClampInt(maxSpeedDraft, 100, 50000, cfg.max_speed_hz ?? 2400);
                        const acc = safeClampInt(accelDraft, 100, 100000, cfg.accel_hz_per_s ?? 3000);
                        const br  = safeClampInt(ledBrightDraft, 0, 255, cfg.led_brightness ?? 64);
                        setMaxSpeedDraft(String(spd));
                        setAccelDraft(String(acc));
                        setLedBrightDraft(String(br));
                        save({
                            max_speed_hz: spd,
                            accel_hz_per_s: acc,
                            led_brightness: br,
                        });
                    }}
                />
            </Card>

            <Card className="mb-3">
                <Section title="Límites de recorrido" subtitle="Protege la cortina" />
                <Text className="text-muted text-sm mb-3">
                    Define hasta dónde puede subir y bajar la cortina sin riesgo
                    de forzar el riel o la tela.
                </Text>
                <LimitsEditor
                    open={cfg.limit_open ?? 0}
                    close={cfg.limit_close ?? 100}
                    onChange={(o, c) => setCfg({ ...cfg, limit_open: o, limit_close: c })}
                />
                <View className="mt-2">
                    <Button
                        label="Aplicar límites"
                        full
                        disabled={busy}
                        onPress={() => {
                            const lo = Math.max(0, Math.min(99, Math.round(cfg.limit_open ?? 0)));
                            const lc = Math.max(lo + 1, Math.min(100, Math.round(cfg.limit_close ?? 100)));
                            save({ limit_open: lo, limit_close: lc });
                        }}
                    />
                </View>
            </Card>

            <Card className="mb-3">
                <Section title="Habitación" subtitle="Organización en el Home" />
                <RoomPicker
                    selected={device.roomId}
                    onPick={(rid) => updateDevice(device.id, { roomId: rid })}
                />
            </Card>

            <Card className="mb-3">
                <Section title="Hora / NTP" />
                <Switch label="Sincronizar por NTP" value={!!cfg.ntp_enabled} onValueChange={(v) => save({ ntp_enabled: v })} />
                <Field label="Servidor NTP" value={cfg.ntp_server || ''} onChangeText={(t) => setCfg({ ...cfg, ntp_server: t })} autoCapitalize="none" />
                <Field label="Zona horaria (POSIX)" value={cfg.timezone || ''} onChangeText={(t) => setCfg({ ...cfg, timezone: t })} autoCapitalize="none" hint="Por defecto: Europa/Madrid" />
                <Button label="Aplicar hora" full disabled={busy} onPress={() => save({
                    ntp_server: cfg.ntp_server, timezone: cfg.timezone,
                })} />
            </Card>

            <Card className="mb-3">
                <Section title="Token local de la app" subtitle="Guardado en SecureStore" />
                <Field
                    label="Token usado por esta app"
                    value={localTokenDraft}
                    onChangeText={setLocalTokenDraft}
                    autoCapitalize="none"
                    autoCorrect={false}
                    secureTextEntry
                    placeholder="Vacío = sin auth"
                    hint="Sólo actualiza la credencial guardada en este teléfono (no modifica el nodo)."
                />
                <Button
                    label="Guardar token local"
                    variant="ghost"
                    full
                    onPress={() => {
                        updateDevice(device.id, { apiToken: localTokenDraft.trim() || undefined });
                        toast('Token local actualizado', 'ok');
                    }}
                />
            </Card>

            <Card>
                <Section
                    title="Seguridad del nodo"
                    subtitle={cfg.api_token_set ? 'Token activo' : 'Sin token'}
                />
                <Field
                    label="Cambiar Token API del nodo"
                    value={nodeTokenDraft}
                    onChangeText={setNodeTokenDraft}
                    autoCapitalize="none"
                    autoCorrect={false}
                    secureTextEntry
                    placeholder={cfg.api_token_set ? 'Nuevo token (nunca se lee en claro)' : 'Define un token'}
                    hint="Al activarlo, /api/config, /api/ota y los comandos de control exigen X-AutoRoller-Token."
                />
                <View className="flex-row gap-2">
                    <View className="flex-1">
                        <Button
                            label="Establecer token"
                            full
                            disabled={busy || !nodeTokenDraft.trim()}
                            onPress={() => {
                                const nextTok = nodeTokenDraft.trim();
                                save(
                                    { api_token: nextTok },
                                    { newLocalToken: nextTok, clearDrafts: () => setNodeTokenDraft('') },
                                );
                            }}
                        />
                    </View>
                    {cfg.api_token_set ? (
                        <View className="flex-1">
                            <Button
                                label="Quitar token"
                                variant="danger"
                                full
                                disabled={busy}
                                onPress={confirmClearApiToken}
                            />
                        </View>
                    ) : null}
                </View>
            </Card>
        </View>
    );
}

function DiagRow({ label, value }: { label: string; value: string }) {
    return (
        <View className="flex-row items-center justify-between py-1.5 border-b border-border/40">
            <Text className="text-muted text-xs">{label}</Text>
            <Text className="text-fg text-xs font-mono">{value}</Text>
        </View>
    );
}

// ---------------------------------------------------------------------------
//  Editor de límites de recorrido
// ---------------------------------------------------------------------------
function LimitsEditor({
    open, close, onChange,
}: { open: number; close: number; onChange: (o: number, c: number) => void }) {
    return (
        <View>
            <View className="mb-3">
                <View className="flex-row justify-between mb-1">
                    <Text className="text-muted text-xs uppercase tracking-widest">Tope abierto</Text>
                    <Text className="text-fg font-mono text-sm">{open} %</Text>
                </View>
                <Slider
                    style={{ width: '100%', height: 32 }}
                    minimumValue={0}
                    maximumValue={Math.max(0, close - 1)}
                    step={1}
                    value={open}
                    minimumTrackTintColor="rgba(255,255,255,0.10)"
                    maximumTrackTintColor={colors.primary}
                    thumbTintColor={colors.primary}
                    onValueChange={(v) => onChange(Math.round(v), close)}
                />
                <Text className="text-muted text-xs mt-0.5">
                    No abrirá más allá del {open} % (0 = totalmente arriba).
                </Text>
            </View>
            <View>
                <View className="flex-row justify-between mb-1">
                    <Text className="text-muted text-xs uppercase tracking-widest">Tope cerrado</Text>
                    <Text className="text-fg font-mono text-sm">{close} %</Text>
                </View>
                <Slider
                    style={{ width: '100%', height: 32 }}
                    minimumValue={Math.min(100, open + 1)}
                    maximumValue={100}
                    step={1}
                    value={close}
                    minimumTrackTintColor={colors.primary}
                    maximumTrackTintColor="rgba(255,255,255,0.10)"
                    thumbTintColor={colors.primary}
                    onValueChange={(v) => onChange(open, Math.round(v))}
                />
                <Text className="text-muted text-xs mt-0.5">
                    No cerrará más allá del {close} % (100 = totalmente abajo).
                </Text>
            </View>
        </View>
    );
}

// ---------------------------------------------------------------------------
//  Selector de habitación (Zustand v5 safe)
// ---------------------------------------------------------------------------
function RoomPicker({
    selected, onPick,
}: { selected?: string; onPick: (id: string | undefined) => void }) {
    const rawRooms = useRooms((s) => s.rooms);
    const rooms = useMemo(
        () => rawRooms.slice().sort((a, b) => a.order - b.order),
        [rawRooms],
    );
    return (
        <View>
            <View className="flex-row flex-wrap gap-2">
                <Pressable
                    onPress={() => onPick(undefined)}
                    android_ripple={{ color: 'rgba(255,255,255,0.05)' }}
                >
                    <View
                        className="px-3 py-2 rounded-xl"
                        style={{
                            backgroundColor: selected ? 'rgba(255,255,255,0.04)' : 'rgba(78,161,255,0.18)',
                            borderWidth: 1,
                            borderColor: selected ? colors.border : colors.primary,
                        }}
                    >
                        <Text
                            className="text-xs font-semibold"
                            style={{ color: selected ? colors.muted : colors.primary }}
                        >
                            Sin habitación
                        </Text>
                    </View>
                </Pressable>
                {rooms.map((r) => {
                    const sel = selected === r.id;
                    return (
                        <Pressable
                            key={r.id}
                            onPress={() => onPick(r.id)}
                            android_ripple={{ color: 'rgba(255,255,255,0.05)' }}
                        >
                            <View
                                className="flex-row items-center px-3 py-2 rounded-xl"
                                style={{
                                    backgroundColor: sel ? 'rgba(78,161,255,0.18)' : 'rgba(255,255,255,0.04)',
                                    borderWidth: 1,
                                    borderColor: sel ? colors.primary : colors.border,
                                }}
                            >
                                {r.icon ? (
                                    <Ionicons
                                        name={r.icon as any}
                                        size={12}
                                        color={sel ? colors.primary : colors.muted}
                                        style={{ marginRight: 5 }}
                                    />
                                ) : null}
                                <Text
                                    className="text-xs font-semibold"
                                    style={{ color: sel ? colors.primary : colors.fg }}
                                >
                                    {r.name}
                                </Text>
                            </View>
                        </Pressable>
                    );
                })}
            </View>
            {rooms.length === 0 ? (
                <Text className="text-muted text-xs mt-2">
                    No has creado habitaciones todavía. Ve a Ajustes → Habitaciones para crear una.
                </Text>
            ) : null}
        </View>
    );
}

// ---------------------------------------------------------------------------
//  Avanzado (calibración manual/auto, BLE policy/passkey, mantenimiento)
// ---------------------------------------------------------------------------
const BLE_POLICIES = [
    { v: 0, label: 'Siempre',        hint: 'BLE encendido siempre (recomendado)' },
    { v: 1, label: 'Hasta WiFi',     hint: 'Apagar al conectar a WiFi' },
    { v: 2, label: '5 minutos',      hint: 'Apagar 5 min tras arrancar' },
    { v: 3, label: 'Apagado',        hint: 'BLE deshabilitado' },
];

function AdvancedTab({
    device,
    status,
    onRemove,
}: {
    device: SavedDevice;
    status: DeviceStatus;
    onRemove: () => void;
}) {
    const [cfg, setCfg] = useState<DeviceConfig | null>(null);
    const [loadErr, setLoadErr] = useState<string | null>(null);
    const [unauth, setUnauth] = useState(false);
    const [passkeyDraft, setPasskeyDraft] = useState('');
    const [busy, setBusy] = useState(false);
    const toast = useUi((s) => s.push);
    const client = apiFor(device);

    const reload = async () => {
        setLoadErr(null);
        setUnauth(false);
        try {
            setCfg(await client.config());
        } catch (e: any) {
            setUnauth(e instanceof UnauthorizedError);
            setLoadErr(e?.message || 'Error cargando configuración avanzada');
        }
    };

    useEffect(() => { reload(); }, [device.id, device.ip, device.apiToken]);

    const save = async (patch: DeviceConfig) => {
        if (!cfg) return;
        const prev = cfg;
        setCfg({ ...cfg, ...patch });
        setBusy(true);
        try {
            const resp = await client.setConfig(patch);
            toast(resp?.reboot_required ? 'Guardado — reinicia para aplicar' : 'Guardado', resp?.reboot_required ? 'info' : 'ok');
            client.config().then(setCfg).catch(() => {});
        } catch (e: any) {
            setCfg(prev);
            toast(e.message, 'error');
        } finally {
            setBusy(false);
        }
    };

    const savePasskey = async () => {
        const raw = passkeyDraft.trim();
        if (!raw) {
            toast('Introduce 0 (sin PIN) o 6 dígitos (100000–999999)', 'error');
            return;
        }
        const pk = Number(raw);
        if (!Number.isInteger(pk) || !(pk === 0 || (pk >= 100000 && pk <= 999999))) {
            toast('Passkey inválido: usa 0 o 100000–999999', 'error');
            return;
        }
        await save({ ble_passkey: pk });
        setPasskeyDraft('');
    };

    const confirmAction = (title: string, message: string, confirmLabel: string, destructive: boolean, fn: () => Promise<void>) => {
        Alert.alert(title, message, [
            { text: 'Cancelar', style: 'cancel' },
            {
                text: confirmLabel,
                style: destructive ? 'destructive' : 'default',
                onPress: () => { fn().catch(() => {}); },
            },
        ]);
    };

    return (
        <View>
            {loadErr && !cfg ? (
                <LoadErrorCard device={device} error={loadErr} unauthorized={unauth} onRetry={reload} />
            ) : null}

            <Card className="mb-3">
                <Section title="Calibración automática" />
                <Text className="text-muted text-sm mb-3">
                    Lanza una rutina de calibración entre topes para que el nodo
                    aprenda el recorrido total ({status.calibrated ? 'actualmente calibrado' : 'sin calibrar'}).
                </Text>
                <Button
                    label="Calibrar ahora"
                    full
                    onPress={async () => {
                        try { await client.calibrate(); toast('Calibrando...', 'ok'); } catch (e: any) { toast(e.message, 'error'); }
                    }}
                    icon={<Ionicons name="resize" size={14} color="#061226" />}
                />
            </Card>

            <Card className="mb-3">
                <Section title="Calibración manual" subtitle="Sin finales de carrera" />
                <Text className="text-muted text-sm mb-3">
                    Mueve la cortina manualmente hasta el tope superior y pulsa "Marcar arriba 0%".
                    Luego bájala hasta el límite inferior y pulsa "Marcar abajo 100% / calibrar".
                </Text>
                <View className="gap-2">
                    <Button
                        label="Marcar arriba 0%"
                        variant="ghost"
                        full
                        onPress={async () => {
                            try { await client.setHere(0); toast('Posición 0% guardada', 'ok'); } catch (e: any) { toast(e.message, 'error'); }
                        }}
                        icon={<Ionicons name="arrow-up-circle-outline" size={16} color={colors.fg} />}
                    />
                    <Button
                        label="Marcar abajo 100% / calibrar"
                        variant="warn"
                        full
                        onPress={async () => {
                            try { await client.setMaxHere(); toast('Recorrido máximo calibrado', 'ok'); } catch (e: any) { toast(e.message, 'error'); }
                        }}
                        icon={<Ionicons name="arrow-down-circle-outline" size={16} color={colors.warn} />}
                    />
                </View>
            </Card>

            <Card className="mb-3">
                <Section title="Bluetooth" subtitle={cfg?.ble_passkey_set ? 'PIN configurado' : 'Sin PIN'} />
                <Text className="text-muted text-xs uppercase tracking-widest mb-2">Política</Text>
                {BLE_POLICIES.map((p) => (
                    <Pressable
                        key={p.v}
                        onPress={() => save({ ble_policy: p.v })}
                        className="flex-row items-center justify-between py-2"
                        android_ripple={{ color: 'rgba(255,255,255,0.04)' }}
                    >
                        <View className="flex-1 pr-2">
                            <Text className="text-fg text-sm font-semibold">{p.label}</Text>
                            <Text className="text-muted text-xs">{p.hint}</Text>
                        </View>
                        <View
                            className="w-5 h-5 rounded-full items-center justify-center"
                            style={{
                                borderWidth: 1.5,
                                borderColor: cfg?.ble_policy === p.v ? colors.primary : colors.border,
                            }}
                        >
                            {cfg?.ble_policy === p.v ? (
                                <View className="w-2.5 h-2.5 rounded-full" style={{ backgroundColor: colors.primary }} />
                            ) : null}
                        </View>
                    </Pressable>
                ))}
                <Field
                    label="Passkey BLE (0 = sin PIN)"
                    keyboardType="number-pad"
                    secureTextEntry
                    value={passkeyDraft}
                    onChangeText={setPasskeyDraft}
                    placeholder={cfg?.ble_passkey_set ? 'Configurado (oculto)' : '0 o 100000–999999'}
                    hint="6 dígitos para emparejar con autenticación; se guarda con el botón."
                />
                <Button
                    label="Guardar passkey BLE"
                    variant="ghost"
                    full
                    disabled={busy || !cfg}
                    onPress={savePasskey}
                />
                <View className="flex-row gap-2 mt-2">
                    <View className="flex-1"><Button label="BLE on"  variant="ghost" full onPress={async () => { try { await client.bleControl('on');  toast('BLE on', 'ok'); } catch (e: any) { toast(e.message, 'error'); } }} /></View>
                    <View className="flex-1"><Button label="BLE off" variant="ghost" full onPress={async () => { try { await client.bleControl('off'); toast('BLE off', 'ok'); } catch (e: any) { toast(e.message, 'error'); } }} /></View>
                </View>
                {device.bleId ? (
                    <View className="mt-2">
                        <Button
                            label="Reconfigurar por Bluetooth"
                            variant="ghost"
                            full
                            onPress={() => router.push({ pathname: '/ble-setup', params: { id: device.bleId!, name: device.hostname, existing: device.id } })}
                            icon={<Ionicons name="bluetooth" size={14} color={colors.fg} />}
                        />
                    </View>
                ) : null}
            </Card>

            <Card>
                <Section title="Mantenimiento" />
                <View className="flex-row gap-2 mb-2">
                    <View className="flex-1">
                        <Button
                            label="Reiniciar"
                            variant="ghost"
                            full
                            onPress={() => confirmAction(
                                'Reiniciar nodo',
                                'El nodo se reiniciará y volverá a conectarse en unos segundos.',
                                'Reiniciar',
                                false,
                                async () => {
                                    try { await client.reboot(); toast('Reiniciando...', 'info'); } catch (e: any) { toast(e.message, 'error'); }
                                },
                            )}
                        />
                    </View>
                    <View className="flex-1">
                        <Button
                            label="Olvidar WiFi"
                            variant="warn"
                            full
                            onPress={() => confirmAction(
                                'Olvidar credenciales WiFi',
                                'El nodo se desconectará de tu red y abrirá su portal de configuración.',
                                'Olvidar WiFi',
                                true,
                                async () => {
                                    try { await client.forgetWifi(); toast('Portal abierto', 'info'); } catch (e: any) { toast(e.message, 'error'); }
                                },
                            )}
                        />
                    </View>
                </View>
                <Button
                    label="Reset de fábrica"
                    variant="danger"
                    full
                    onPress={() => confirmAction(
                        'Reset de fábrica',
                        'Esto borra TODA la configuración del nodo (WiFi, MQTT, calibración, programador, BLE y token API). ¿Seguro?',
                        'Borrar todo',
                        true,
                        async () => {
                            try { await client.factory(); toast('Reset solicitado', 'info'); } catch (e: any) { toast(e.message, 'error'); }
                        },
                    )}
                    icon={<Ionicons name="warning-outline" size={14} color={colors.danger} />}
                />
                <Text className="text-muted text-xs mt-2">
                    El reset de fábrica borra TODA la configuración del nodo
                    (WiFi, MQTT, calibración, programador, BLE).
                </Text>
                <View className="h-px bg-border my-3" />
                <Button
                    label="Quitar de mi lista"
                    variant="ghost"
                    full
                    onPress={onRemove}
                    icon={<Ionicons name="trash-outline" size={14} color={colors.fg} />}
                />
            </Card>
        </View>
    );
}
