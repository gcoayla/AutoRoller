// Cliente por dispositivo: combina host + token en una API ligera para no
// repetir argumentos por todas partes.

import { api, UnauthorizedError } from './http';
import type { DeviceConfig, Favorite, SavedDevice, Schedule } from './types';

export function hostOf(d: SavedDevice): string {
    return d.ip || `${d.hostname}.local`;
}

export function apiFor(d: SavedDevice) {
    const host  = hostOf(d);
    const token = d.apiToken;
    return {
        host,
        token,
        status:        ()                  => api.status(host, token),
        config:        ()                  => api.config(host, token),
        setConfig:     (c: DeviceConfig)   => api.setConfig(host, c, token),
        scan:          ()                  => api.scan(host, token),
        schedules:     ()                  => api.schedules(host, token),
        setSchedule:   (s: Schedule)       => api.setSchedule(host, s, token),
        deleteSchedule:(i: number)         => api.deleteSchedule(host, i, token),
        favorites:     ()                  => api.favorites(host, token),
        setFavorite:   (f: Favorite)       => api.setFavorite(host, f, token),
        deleteFavorite:(i: number)         => api.deleteFavorite(host, i, token),
        goFavorite:    (i: number)         => api.goFavorite(host, i, token),
        open:          ()                  => api.open(host, token),
        close:         ()                  => api.close(host, token),
        stop:          ()                  => api.stop(host, token),
        set:           (v: number)         => api.set(host, v, token),
        calibrate:     ()                  => api.calibrate(host, token),
        reboot:        ()                  => api.reboot(host, token),
        factory:       ()                  => api.factory(host, token),
        forgetWifi:    ()                  => api.forgetWifi(host, token),
        setHere:       (v: number)         => api.setHere(host, v, token),
        setMaxHere:    ()                  => api.setMaxHere(host, token),
        setTime:       (epoch: number)     => api.setTime(host, epoch, token),
        uploadOta:     (uri: string, name?: string) => api.uploadOta(host, uri, token, name),
        bleControl:    (a: 'on' | 'off')   => api.bleControl(host, a, token),
    };
}

export { UnauthorizedError };
