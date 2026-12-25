// Tipos compartidos por toda la app.

export type DeviceState =
    | 'idle'
    | 'moving_up'
    | 'moving_down'
    | 'homing'
    | 'calibrating'
    | 'fault'
    | 'unknown';

// Lo que persistimos en Zustand para cada nodo (apiToken vive en SecureStore).
export type SavedDevice = {
    id: string;             // UUID local
    hostname: string;       // se actualiza si cambia
    ip?: string;            // última IP conocida (mDNS o BLE info)
    bleId?: string;         // address BLE para reconectar
    apiToken?: string;      // token para auth HTTP (en memoria; persistido en SecureStore)
    roomId?: string;        // habitación a la que pertenece (opcional)
    addedAt: number;
    favorite?: boolean;
    color?: string;         // tinte personalizado para distinguirlos
    notes?: string;
};

// Habitación (sólo en la app, no en el firmware).
export type Room = {
    id: string;
    name: string;
    icon?: string;          // nombre de un Ionicon (e.g. "bed-outline")
    color?: string;
    order: number;
};

// Preset / escena: combinación de posiciones para varios dispositivos.
export type PresetItem = {
    deviceId: string;
    target_pct: number;
};
export type Preset = {
    id: string;
    name: string;
    icon?: string;
    items: PresetItem[];
};

// Favorita por dispositivo (vive en el firmware, expuesta como Settings.favorites).
export type Favorite = {
    i: number;
    enabled: boolean;
    name: string;
    target_pct: number;
};

// Estado en vivo (no persistente) del nodo.
export type DeviceStatus = {
    device?: string;
    fw?: string;
    state?: DeviceState;
    position?: number;
    max?: number;
    percent?: number;
    calibrated?: boolean;
    wifi_ssid?: string;
    wifi_ip?: string;
    wifi_rssi?: number;
    mqtt_on?: boolean;
    ble_on?: boolean;
    ble_conn?: boolean;
    time?: string;
    uptime_s?: number;
    auth_required?: boolean;
    hw_board?: string;
    hw_driver?: string;
    hw_led?: string | boolean;
    hw_buttons?: string | boolean;
    hw_endstops?: string | boolean;
};

export type DeviceConfig = {
    hostname?: string;
    wifi_ssid?: string;
    wifi_password?: string;
    wifi_password_set?: boolean;
    clear_wifi_password?: boolean;
    mqtt_enabled?: boolean;
    mqtt_tls?: boolean;
    mqtt_host?: string;
    mqtt_port?: number;
    mqtt_user?: string;
    mqtt_password?: string;
    mqtt_password_set?: boolean;
    clear_mqtt_password?: boolean;
    mqtt_base_topic?: string;
    invert_direction?: boolean;
    max_speed_hz?: number;
    accel_hz_per_s?: number;
    hold_torque?: boolean;
    led_brightness?: number;
    use_endstops?: boolean;
    /** 0 = chain_puller (no invasivo), 1 = in_tube (invasivo) */
    mechanism_type?: number;
    ble_enabled?: boolean;
    ble_policy?: number;
    ble_passkey?: number;
    ble_passkey_set?: boolean;
    ntp_enabled?: boolean;
    ntp_server?: string;
    timezone?: string;
    api_token?: string;
    api_token_set?: boolean;
    clear_api_token?: boolean;
    limit_open?: number;
    limit_close?: number;
    hw_board?: string;
    hw_driver?: string;
    hw_led?: string | boolean;
    hw_buttons?: string | boolean;
    hw_endstops?: string | boolean;
};

export type SetConfigResponse = {
    ok: boolean;
    reboot_required?: boolean;
};

export type Schedule = {
    i: number;
    enabled: boolean;
    hour: number;
    minute: number;
    days_mask: number;  // bit0=Lun..bit6=Dom
    target_pct: number;
};

export type WifiNetwork = {
    ssid: string;
    rssi: number;
    channel: number;
    open: boolean;
};
