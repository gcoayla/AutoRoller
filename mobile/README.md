# AutoRoller — App móvil (v1.2.0)

App nativa para Android (también compatible con iOS) construida con
**React Native + Expo 52 + Expo Router + NativeWind v4 + Tailwind v3 + Zustand**.

Permite **descubrir, configurar y controlar** todos los nodos AutoRoller de tu
casa desde el móvil:

- Descubrimiento por **Bluetooth Low Energy** (`AutoRoller-xxxx`) + wizard de
  provisionamiento de 5 pasos (identidad, WiFi, extras con límites/habitación/MQTT
  TLS/NTP).
- **Reconfiguración BLE** de un nodo ya guardado desde "Avanzado" (conservando
  los campos que no modifiques).
- Alta manual por **mDNS / IP** (detecta si el nodo requiere `apiToken`).
- **Multi-dispositivo**: color e icono por nodo, favoritas de acceso rápido.
- **Habitaciones** (`app/rooms/`) con acciones por sala (subir/bajar/parar todo).
- **Presets / escenas** (`app/presets/`): combina posiciones de varias cortinas
  en un botón ("Modo Cine", "Buenas Noches", "Despertador").
- **Posiciones favoritas** por dispositivo (hasta 6, persistidas en el firmware).
- Visualización **animada** de la cortina (`CurtainViz`) con slider fluido.
- **Programador horario** (8 reglas semanales por nodo) editable in-app.
- **Calibración manual** (`set-here` / `set-max-here`) y auto-calibración,
  **límites de recorrido** (`limit_open` / `limit_close`), **`hold_torque`**,
  **brillo LED** (`0` = modo noche), **`mqtt_tls`**, política y **passkey BLE**,
  sincronización horaria y reset de fábrica.
- **Badges de hardware** (`hw_board`, `hw_driver`, `hw_led`, `hw_buttons`, `hw_endstops`).
- **WebSocket `/ws` en tiempo real** con token por query string (`?token=...`) y
  *fallback* automático a HTTP polling cada `2.5 s` (escalonado por hash de id;
  se detiene en errores de auth `1008` en lugar de reintentar en bucle).
- **Almacenamiento seguro de tokens**: los `apiToken` viven exclusivamente en
  **`expo-secure-store`** (clave `autoroller_tok_<id>`), nunca en texto plano
  en `AsyncStorage`. Además Android tiene `allowBackup: false`.

> Vista previa visual del diseño en [`docs/mockups/`](../docs/mockups/README.md).

## Stack

| Capa | Librería |
| --- | --- |
| Framework | `expo` `~52.0.11`, `react-native` `0.76.5`, `react` `18.3.1` |
| Navegación | `expo-router` `~4.0.7` (file-based, typed routes) |
| Estilos | **`nativewind` `^4.1.23` + `tailwindcss` `^3.4.17`** |
| Estado | `zustand` `^5.0.2` (`persist` + `@react-native-async-storage/async-storage`) |
| Secretos | **`expo-secure-store` `~14.0.0`** (tokens HTTP por dispositivo) |
| BLE | `react-native-ble-plx` `^3.2.0` (config plugin `neverForLocation: true`) |
| Animaciones | `react-native-reanimated`, `expo-blur`, `expo-linear-gradient` |
| Iconos / UI | `@expo/vector-icons` (Ionicons), `@react-native-community/slider`, `react-native-svg` |
| Háptica | `expo-haptics` |

## Estructura

```
mobile/
├── app/                       ← rutas (expo-router)
│   ├── _layout.tsx            ← layout raíz + ToastHost
│   ├── index.tsx              ← Home: habitaciones, escenas y dispositivos
│   ├── add.tsx                ← Añadir nodo (BLE / WiFi manual)
│   ├── ble-setup.tsx          ← Wizard BLE de 5 pasos (y reconfiguración)
│   ├── settings.tsx           ← Ajustes globales de la app
│   ├── device/[id].tsx        ← Control · Programador · Ajustes · Avanzado
│   ├── rooms/index.tsx        ← CRUD de habitaciones
│   └── presets/
│       ├── index.tsx          ← Lista de escenas/presets
│       └── [id].tsx           ← Editor de escena
├── src/
│   ├── components/            ← Button, Card, CurtainViz, DeviceCard, Field,
│   │                            IconPicker, PositionSlider, Screen, Section,
│   │                            SignalIcon, StatusPill, Switch, Toast
│   ├── hooks/
│   │   └── useDeviceStatus.ts ← WS + HTTP polling fallback + auth 1008
│   ├── lib/                   ← ble, colors, device-client, http, types
│   └── store/                 ← devices (SecureStore tokens), presets, rooms, ui
├── assets/                    ← iconos y splash
├── app.json                   ← Expo config, permisos Android/iOS, allowBackup: false
├── babel.config.js
├── metro.config.js
├── tailwind.config.js
├── nativewind-env.d.ts
├── global.css
├── eas.json
├── tsconfig.json
└── package.json
```

## Cómo arrancar y verificar

```bash
cd mobile
npm install

# Comprobación de tipos TypeScript (sin emitir archivos)
npm run typecheck

# Generar proyectos nativos android/ e ios/ (necesario para BLE y SecureStore)
npx expo prebuild
```

Luego usa un **dev client** (no Expo Go, ya que `react-native-ble-plx` requiere
código nativo):

```bash
# 1) Compilar e instalar dev-client en Android
npm run android     # equivale a: expo run:android

# 2) Arrancar Metro
npm start           # equivale a: expo start --dev-client
```

### Build de release (Android)

```bash
npm run build:android:preview   # APK firmado de pruebas (EAS)
npm run build:android:prod      # Build de producción (EAS)
```

O en local con Gradle:

```bash
cd android && ./gradlew assembleRelease
# APK en android/app/build/outputs/apk/release/
```

## Permisos y red

Declarados en [`app.json`](app.json):

- **Android** (`minSdkVersion: 26`, `allowBackup: false`, `usesCleartextTraffic: true` para HTTP en LAN):
  `BLUETOOTH_SCAN`, `BLUETOOTH_CONNECT`, `ACCESS_FINE_LOCATION`,
  `ACCESS_COARSE_LOCATION`, `INTERNET`, `ACCESS_WIFI_STATE`,
  `ACCESS_NETWORK_STATE`.
- **iOS**: `NSBluetoothAlwaysUsageDescription`, `NSLocalNetworkUsageDescription`,
  `NSAllowsLocalNetworking: true` y servicios Bonjour `_autoroller._tcp` /
  `_http._tcp`.

## Seguridad de tokens

- Al añadir o editar un dispositivo con `apiToken`, `useDevices` guarda el token
  exclusivamente en **`expo-secure-store`** (`autoroller_tok_<id>`).
- `AsyncStorage` solo persiste metadatos no sensibles (`hostname`, `ip`, `bleId`,
  `roomId`, `color`, `notes`, `favorite`).
- Al eliminar un dispositivo, su token se borra de `SecureStore` y sus
  referencias se limpian en cascada de los presets.
