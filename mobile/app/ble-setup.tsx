// Wizard de provisionamiento por BLE.
// Guía al usuario paso a paso: conectar → identidad → WiFi → extras → listo.

import React, { useEffect, useMemo, useRef, useState } from 'react';
import { ActivityIndicator, Pressable, ScrollView, Text, View } from 'react-native';
import Slider from '@react-native-community/slider';
import { Ionicons } from '@expo/vector-icons';
import { router, useLocalSearchParams } from 'expo-router';

import { Button } from '@/components/Button';
import { Card } from '@/components/Card';
import { Field } from '@/components/Field';
import { Screen } from '@/components/Screen';
import { Section } from '@/components/Section';
import { SignalIcon } from '@/components/SignalIcon';
import { Switch } from '@/components/Switch';
import { BleSession } from '@/lib/ble';
import { colors } from '@/lib/colors';
import type { SavedDevice, WifiNetwork } from '@/lib/types';
import { useDevices } from '@/store/devices';
import { useRooms } from '@/store/rooms';
import { useUi } from '@/store/ui';

type Step = 'connecting' | 'identity' | 'wifi' | 'extras' | 'done';

export default function BleSetupScreen() {
    const { id, name, existing } = useLocalSearchParams<{
        id: string; name: string; existing?: string;
    }>();
    const isReconfig = !!existing;
    const [step, setStep] = useState<Step>('connecting');
    const [session, setSession] = useState<BleSession | null>(null);
    const sessionRef = useRef<BleSession | null>(null);

    const [hostname, setHostname] = useState(String(name || 'autoroller'));
    const [networks, setNetworks] = useState<WifiNetwork[]>([]);
    const [scanning, setScanning] = useState(false);
    const [ssid, setSsid]         = useState('');
    const [pass, setPass]         = useState('');
    const [origWifiPassSet, setOrigWifiPassSet] = useState(false);

    const [mqttOn, setMqttOn]     = useState(false);
    const [mqttTls, setMqttTls]   = useState(false);
    const [mqttHost, setMqttHost] = useState('');
    const [mqttPort, setMqttPort] = useState('1883');
    const [mqttBase, setMqttBase] = useState('autoroller');
    const [mqttUser, setMqttUser] = useState('');
    const [mqttPass, setMqttPass] = useState('');

    const [ntpServer, setNtpServer] = useState('pool.ntp.org');
    const [tz, setTz]               = useState('CET-1CEST,M3.5.0/2,M10.5.0/3');
    const [resultIp, setResultIp]   = useState<string | undefined>();
    const [roomId, setRoomId]       = useState<string | undefined>(undefined);
    const [limOpen, setLimOpen]     = useState(0);
    const [limClose, setLimClose]   = useState(100);
    const [rebooted, setRebooted]   = useState(false);
    const [busy, setBusy]           = useState(false);

    // Captura valores iniciales en reconfiguración para no pisar campos que no se tocaron.
    const origCfgRef = useRef<{
        hostname?: string;
        mqtt_enabled?: boolean;
        mqtt_tls?: boolean;
        mqtt_host?: string;
        mqtt_port?: number;
        mqtt_user?: string;
        mqtt_base_topic?: string;
        ntp_server?: string;
        timezone?: string;
        limit_open?: number;
        limit_close?: number;
    } | null>(null);

    const add    = useDevices((s) => s.add);
    const update = useDevices((s) => s.update);
    const toast  = useUi((s) => s.push);

    // ---- conexión inicial -------------------------------------------------
    useEffect(() => {
        let cancelled = false;
        let localSession: BleSession | null = null;

        (async () => {
            try {
                const connected = await BleSession.connect(String(id));
                if (cancelled) {
                    await connected.disconnect().catch(() => {});
                    return;
                }
                localSession = connected;
                sessionRef.current = connected;
                setSession(connected);

                if (isReconfig) {
                    try {
                        const cfg: any = await connected.getConfig();
                        if (cancelled) return;
                        origCfgRef.current = cfg || {};
                        if (cfg?.hostname) setHostname(cfg.hostname);
                        if (cfg?.wifi_ssid) setSsid(cfg.wifi_ssid);
                        if (cfg?.wifi_password_set) setOrigWifiPassSet(true);
                        if (cfg?.mqtt_enabled !== undefined) setMqttOn(!!cfg.mqtt_enabled);
                        if (cfg?.mqtt_tls !== undefined) setMqttTls(!!cfg.mqtt_tls);
                        if (cfg?.mqtt_host)       setMqttHost(cfg.mqtt_host);
                        if (cfg?.mqtt_port)       setMqttPort(String(cfg.mqtt_port));
                        if (cfg?.mqtt_user)       setMqttUser(cfg.mqtt_user);
                        if (cfg?.mqtt_base_topic) setMqttBase(cfg.mqtt_base_topic);
                        if (cfg?.ntp_server)      setNtpServer(cfg.ntp_server);
                        if (cfg?.timezone)        setTz(cfg.timezone);
                        if (typeof cfg?.limit_open  === 'number') setLimOpen(cfg.limit_open);
                        if (typeof cfg?.limit_close === 'number') setLimClose(cfg.limit_close);

                        const cur = useDevices.getState().devices.find((d) => d.id === existing);
                        if (cur?.roomId) setRoomId(cur.roomId);
                    } catch {}
                    if (cancelled) return;
                    setStep('wifi');
                    setScanning(true);
                    connected.scanWifi()
                        .then((r: any) => {
                            if (cancelled) return;
                            const list = (r.networks || []).slice().sort(
                                (a: any, b: any) => b.rssi - a.rssi,
                            );
                            setNetworks(list);
                        })
                        .catch(() => {})
                        .finally(() => { if (!cancelled) setScanning(false); });
                } else {
                    setStep('identity');
                }
            } catch (e: any) {
                if (cancelled) return;
                toast(`No se pudo conectar: ${e.message}`, 'error');
                router.back();
            }
        })();

        return () => {
            cancelled = true;
            const s = localSession ?? sessionRef.current;
            sessionRef.current = null;
            s?.disconnect().catch(() => {});
        };
    }, [id, existing, isReconfig, toast]);

    // ---- escaneo WiFi -----------------------------------------------------
    const scanWifi = async () => {
        if (!session) return;
        setScanning(true);
        try {
            const r = await session.scanWifi();
            const list: WifiNetwork[] = (r.networks || []).slice().sort(
                (a: WifiNetwork, b: WifiNetwork) => b.rssi - a.rssi,
            );
            setNetworks(list);
        } catch (e: any) {
            toast(`Error escaneando: ${e.message}`, 'error');
        } finally {
            setScanning(false);
        }
    };

    // ---- guardar y avanzar ------------------------------------------------
    const saveIdentity = async () => {
        if (!session) return;
        const cleanHost = hostname.trim();
        if (!cleanHost) {
            toast('Introduce un hostname válido', 'error');
            return;
        }
        setBusy(true);
        try {
            await session.setHostname(cleanHost);
            setHostname(cleanHost);
            setStep('wifi');
            scanWifi();
        } catch (e: any) {
            toast(e.message, 'error');
        } finally {
            setBusy(false);
        }
    };

    const saveWifi = async () => {
        if (!session) return;
        const cleanSsid = ssid.trim();
        if (!cleanSsid) {
            toast('Selecciona o escribe un SSID', 'error');
            return;
        }
        setBusy(true);
        try {
            // En reconfiguración, no enviamos password vacío si ya había uno guardado.
            const shouldSendPass = pass.length > 0 || !isReconfig || !origWifiPassSet;
            await session.setWifi(cleanSsid, shouldSendPass ? pass : undefined);
            setStep('extras');
        } catch (e: any) {
            toast(e.message, 'error');
        } finally {
            setBusy(false);
        }
    };

    const saveExtras = async () => {
        if (!session) return;
        setBusy(true);
        try {
            const orig = origCfgRef.current;

            if (mqttOn) {
                const parsedPort = Number.parseInt(mqttPort, 10);
                const port = Number.isFinite(parsedPort) && parsedPort >= 1 && parsedPort <= 65535
                    ? parsedPort
                    : (orig?.mqtt_port ?? (mqttTls ? 8883 : 1883));
                const mqttPayload: Record<string, any> = {
                    enabled: true,
                    tls: mqttTls,
                    host: mqttHost.trim(),
                    port,
                    base_topic: mqttBase.trim() || 'autoroller',
                };
                if (mqttUser.trim().length > 0 || !isReconfig) {
                    mqttPayload.user = mqttUser.trim();
                }
                if (mqttPass.length > 0) {
                    mqttPayload.password = mqttPass;
                }
                await session.setMqtt(mqttPayload);
            } else if (!isReconfig || orig?.mqtt_enabled) {
                // Solo desactiva MQTT sin borrar usuario/contraseña/host previos.
                await session.setMqtt({ enabled: false });
            }

            const cleanNtp = ntpServer.trim() || orig?.ntp_server || 'pool.ntp.org';
            const cleanTz = tz.trim() || orig?.timezone || 'CET-1CEST,M3.5.0/2,M10.5.0/3';
            if (!isReconfig || cleanNtp !== orig?.ntp_server || cleanTz !== orig?.timezone) {
                await session.setTime({
                    enabled: true,
                    server: cleanNtp,
                    timezone: cleanTz,
                });
            }

            const safeOpen  = Math.max(0, Math.min(99, Math.round(limOpen)));
            const safeClose = Math.max(safeOpen + 1, Math.min(100, Math.round(limClose)));
            if (!isReconfig || safeOpen !== orig?.limit_open || safeClose !== orig?.limit_close) {
                await session.setLimits(safeOpen, safeClose);
            }

            // Pedimos info para conocer la IP final
            try {
                const info: any = await session.info();
                if (info?.wifi_ip && info.wifi_ip !== '0.0.0.0') {
                    setResultIp(info.wifi_ip);
                }
            } catch {}
            setStep('done');
        } catch (e: any) {
            toast(e.message, 'error');
        } finally {
            setBusy(false);
        }
    };

    const rebootNode = async () => {
        if (!session) return;
        setBusy(true);
        try {
            await session.reboot();
            setRebooted(true);
            toast('Reiniciando nodo para aplicar cambios...', 'ok');
        } catch (e: any) {
            toast(`No se pudo reiniciar: ${e.message}`, 'error');
        } finally {
            setBusy(false);
        }
    };

    const finish = () => {
        if (isReconfig && existing) {
            const patch: Partial<SavedDevice> = {
                hostname,
                bleId: String(id),
                roomId,
            };
            if (resultIp) patch.ip = resultIp;
            update(String(existing), patch);
            toast('Reconfigurado', 'ok');
            router.replace({ pathname: '/device/[id]', params: { id: String(existing) } });
            return;
        }
        const safeId = `ble-${String(id).replace(/[^a-zA-Z0-9._-]/g, '_')}`;
        add({
            id: safeId,
            hostname,
            ip: resultIp,
            bleId: String(id),
            roomId,
            addedAt: Date.now(),
        });
        toast('Dispositivo configurado', 'ok');
        router.replace({ pathname: '/device/[id]', params: { id: safeId } });
    };

    const stepIndex = useMemo(
        () => ({ connecting: 0, identity: 1, wifi: 2, extras: 3, done: 4 }[step]),
        [step],
    );

    return (
        <Screen>
            <ScrollView showsVerticalScrollIndicator={false} contentContainerStyle={{ paddingBottom: 40 }}>
                <Stepper current={stepIndex} />

                {step === 'connecting' && (
                    <Card className="items-center py-8">
                        <ActivityIndicator size="large" color={colors.primary} />
                        <Text className="text-fg font-semibold text-base mt-3">
                            Conectando vía Bluetooth...
                        </Text>
                        <Text className="text-muted text-sm mt-1 text-center">
                            Estableciendo sesión GATT y negociando MTU
                        </Text>
                    </Card>
                )}

                {step === 'identity' && (
                    <Card>
                        <Section title="Identifica el dispositivo" subtitle="Paso 2 de 5" />
                        <Field
                            label="Nombre"
                            placeholder="autoroller-salon"
                            value={hostname}
                            onChangeText={setHostname}
                            autoCapitalize="none"
                            hint="También será su nombre mDNS (.local)"
                        />
                        <Button label="Continuar" full disabled={busy} onPress={saveIdentity} />
                    </Card>
                )}

                {step === 'wifi' && (
                    <View>
                        <Card className="mb-3">
                            <Section
                                title="Conecta a tu WiFi"
                                subtitle="Paso 3 de 5"
                                right={
                                    <Pressable onPress={scanWifi} disabled={scanning} className="px-2 py-1.5 rounded-lg" style={{ backgroundColor: 'rgba(78,161,255,0.10)' }}>
                                        <Text className="text-primary text-xs font-semibold">
                                            {scanning ? 'Buscando...' : 'Re-escanear'}
                                        </Text>
                                    </Pressable>
                                }
                            />
                            {scanning && networks.length === 0 ? (
                                <View className="py-6 items-center">
                                    <ActivityIndicator color={colors.primary} />
                                </View>
                            ) : (
                                networks.map((n, idx) => (
                                    <Pressable
                                        key={`${n.ssid || 'hidden'}-${n.channel}-${idx}`}
                                        onPress={() => { if (n.ssid) setSsid(n.ssid); }}
                                        className="flex-row items-center justify-between py-2.5 border-b border-border"
                                        android_ripple={{ color: 'rgba(255,255,255,0.05)' }}
                                    >
                                        <View className="flex-1 pr-2">
                                            <Text className="text-fg font-semibold">{n.ssid || '(oculta)'}</Text>
                                            <Text className="text-muted text-xs">
                                                Canal {n.channel} · {n.open ? 'Abierta' : 'Protegida'}
                                            </Text>
                                        </View>
                                        <SignalIcon rssi={n.rssi} />
                                        {n.ssid && ssid === n.ssid ? (
                                            <Ionicons
                                                name="checkmark-circle"
                                                size={18}
                                                color={colors.primary}
                                                style={{ marginLeft: 8 }}
                                            />
                                        ) : null}
                                    </Pressable>
                                ))
                            )}
                        </Card>

                        <Card>
                            <Field
                                label="SSID"
                                value={ssid}
                                onChangeText={setSsid}
                                autoCapitalize="none"
                                placeholder="MiWiFi"
                            />
                            <Field
                                label="Contraseña"
                                value={pass}
                                onChangeText={setPass}
                                secureTextEntry
                                autoCapitalize="none"
                                placeholder={isReconfig && origWifiPassSet ? 'Vacía = conservar actual' : ''}
                            />
                            <Button label="Conectar" full disabled={busy} onPress={saveWifi} />
                        </Card>
                    </View>
                )}

                {step === 'extras' && (
                    <View>
                        <Card className="mb-3">
                            <Section title="Límites de recorrido" subtitle="Paso 4 de 5 · Seguridad" />
                            <Text className="text-muted text-sm mb-2">
                                Define hasta dónde puede subir y bajar para no
                                forzar la cortina. Puedes ajustarlos después.
                            </Text>
                            <BleLimits open={limOpen} close={limClose} onChange={(o, c) => { setLimOpen(o); setLimClose(c); }} />
                        </Card>

                        <Card className="mb-3">
                            <Section title="Habitación" subtitle="Opcional" />
                            <BleRoomPicker selected={roomId} onPick={setRoomId} />
                        </Card>

                        <Card className="mb-3">
                            <Section title="MQTT" subtitle="Opcional" />
                            <Switch
                                label="Activar MQTT"
                                value={mqttOn}
                                onValueChange={setMqttOn}
                                hint="Para integrar con Home Assistant, Node-RED, etc."
                            />
                            {mqttOn ? (
                                <>
                                    <Switch
                                        label="Usar TLS"
                                        value={mqttTls}
                                        onValueChange={(v) => {
                                            setMqttTls(v);
                                            if (v && mqttPort === '1883') setMqttPort('8883');
                                            if (!v && mqttPort === '8883') setMqttPort('1883');
                                        }}
                                        hint="Recomendado con puerto 8883"
                                    />
                                    <Field label="Host"       value={mqttHost} onChangeText={setMqttHost} placeholder="192.168.1.10" autoCapitalize="none" />
                                    <Field label="Puerto"     value={mqttPort} onChangeText={setMqttPort} keyboardType="number-pad" />
                                    <Field label="Topic base" value={mqttBase} onChangeText={setMqttBase} autoCapitalize="none" />
                                    <Field label="Usuario"    value={mqttUser} onChangeText={setMqttUser} autoCapitalize="none" />
                                    <Field
                                        label="Contraseña"
                                        value={mqttPass}
                                        onChangeText={setMqttPass}
                                        secureTextEntry
                                        placeholder={isReconfig ? 'Vacía = conservar actual' : ''}
                                    />
                                </>
                            ) : null}
                        </Card>

                        <Card>
                            <Section title="Hora / NTP" />
                            <Field
                                label="Servidor NTP"
                                value={ntpServer}
                                onChangeText={setNtpServer}
                                autoCapitalize="none"
                            />
                            <Field
                                label="Zona horaria (POSIX)"
                                value={tz}
                                onChangeText={setTz}
                                autoCapitalize="none"
                                hint="Por defecto: Europa/Madrid"
                            />
                            <Button label={busy ? 'Guardando...' : 'Finalizar'} full disabled={busy} onPress={saveExtras} />
                        </Card>
                    </View>
                )}

                {step === 'done' && (
                    <Card className="items-center py-8">
                        <View
                            className="w-16 h-16 rounded-full items-center justify-center mb-4"
                            style={{ backgroundColor: 'rgba(78,255,177,0.16)' }}
                        >
                            <Ionicons name="checkmark" size={32} color={colors.success} />
                        </View>
                        <Text className="text-fg font-semibold text-lg">¡Listo! · Paso 5 de 5</Text>
                        <Text className="text-muted text-sm text-center mt-2 mb-1">
                            {hostname} se ha configurado correctamente.
                        </Text>
                        {resultIp ? (
                            <Text className="text-muted font-mono text-xs mb-2">
                                IP: {resultIp}
                            </Text>
                        ) : (
                            <Text className="text-muted text-xs mb-2">
                                Conectándose a tu red...
                            </Text>
                        )}
                        <Text className="text-muted text-xs text-center mb-4">
                            Reinicia el nodo para que el nuevo hostname, WiFi, MQTT y NTP surtan efecto.
                        </Text>
                        <View className="w-full gap-2">
                            {!rebooted ? (
                                <Button
                                    label="Reiniciar nodo ahora"
                                    variant="ghost"
                                    full
                                    disabled={busy}
                                    onPress={rebootNode}
                                    icon={<Ionicons name="refresh" size={14} color={colors.fg} />}
                                />
                            ) : (
                                <Text className="text-success text-xs text-center mb-1">
                                    Reinicio enviado
                                </Text>
                            )}
                            <Button label="Abrir dispositivo" full onPress={finish} />
                        </View>
                    </Card>
                )}
            </ScrollView>
        </Screen>
    );
}

function BleLimits({
    open, close, onChange,
}: { open: number; close: number; onChange: (o: number, c: number) => void }) {
    return (
        <View>
            <View className="mb-2">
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
            </View>
        </View>
    );
}

function BleRoomPicker({
    selected, onPick,
}: { selected?: string; onPick: (id: string | undefined) => void }) {
    // Zustand v5: nunca devolver array nuevo dentro del selector (evita bucle infinito).
    const rawRooms = useRooms((s) => s.rooms);
    const rooms = useMemo(
        () => rawRooms.slice().sort((a, b) => a.order - b.order),
        [rawRooms],
    );

    if (rooms.length === 0) {
        return (
            <Text className="text-muted text-sm">
                No has creado habitaciones. Puedes saltarte este paso y asignar
                una más tarde desde Ajustes → Habitaciones.
            </Text>
        );
    }
    return (
        <View className="flex-row flex-wrap gap-2">
            <Pressable onPress={() => onPick(undefined)} android_ripple={{ color: 'rgba(255,255,255,0.05)' }}>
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
                    <Pressable key={r.id} onPress={() => onPick(r.id)} android_ripple={{ color: 'rgba(255,255,255,0.05)' }}>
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
    );
}

function Stepper({ current }: { current: number }) {
    const steps = ['Conectar', 'Identidad', 'WiFi', 'Extras', 'Listo'];
    return (
        <View className="flex-row items-center mt-3 mb-5">
            {steps.map((label, i) => {
                const done = i < current;
                const active = i === current;
                return (
                    <React.Fragment key={label}>
                        <View className="items-center" style={{ width: 42 }}>
                            <View
                                className="w-7 h-7 rounded-full items-center justify-center"
                                style={{
                                    backgroundColor: done
                                        ? colors.success + '33'
                                        : active
                                          ? colors.primary + '33'
                                          : 'rgba(255,255,255,0.05)',
                                    borderWidth: 1,
                                    borderColor: done
                                        ? colors.success
                                        : active
                                          ? colors.primary
                                          : colors.border,
                                }}
                            >
                                {done ? (
                                    <Ionicons name="checkmark" size={14} color={colors.success} />
                                ) : (
                                    <Text
                                        className="text-xs font-semibold"
                                        style={{ color: active ? colors.primary : colors.muted }}
                                    >
                                        {i + 1}
                                    </Text>
                                )}
                            </View>
                            <Text
                                className="text-[10px] mt-1"
                                style={{ color: active ? colors.fg : colors.muted }}
                            >
                                {label}
                            </Text>
                        </View>
                        {i < steps.length - 1 ? (
                            <View
                                className="flex-1 h-px mx-0.5"
                                style={{
                                    backgroundColor: i < current ? colors.success : colors.border,
                                }}
                            />
                        ) : null}
                    </React.Fragment>
                );
            })}
        </View>
    );
}
