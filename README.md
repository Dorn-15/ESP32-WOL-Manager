# ESP32 WOL Manager

Gestionnaire Wake-on-LAN sur ESP32 (Lolin S2 Mini) avec interface web de configuration.

## Fonctionnalites

- Gestion d'une liste d'appareils WOL (ajout/suppression)
- Surveillance de l'etat reseau avec historique de ping
- Reveil automatique des appareils quand le reseau revient
- Reveil manuel (un appareil ou tous)
- Configuration Wi-Fi (SSID/password) depuis l'interface web
- Mode AP de secours + tentative periodique de reconnexion Wi-Fi
- Parametres reseau configurables:
  - IP cible de ping
  - intervalle de ping
  - seuil d'echecs avant `networkState = false`
  - retries/delay WOL
  - IP statique ESP (optionnelle), passerelle, masque

## Arborescence

- `src/main.cpp` : orchestration globale (`setup` / `loop`)
- `src/ConfigStore.*` : persistence NVS (settings, wifi, devices)
- `src/WiFiController.*` : modes AP/STA, reconnexion periodique
- `src/WolNetworkService.*` : ping, etat reseau, envoi magic packet
- `src/WebApp.*` : routes HTTP/API
- `src/WebPages.h` : UI HTML/CSS/JS

## Build et upload

```powershell
# Build
& "C:\Users\adoir\.platformio\penv\Scripts\platformio.exe" run -d "C:\Users\adoir\Documents\Project\esp32_wol_manager"

# Upload (port auto)
& "C:\Users\adoir\.platformio\penv\Scripts\platformio.exe" run -d "C:\Users\adoir\Documents\Project\esp32_wol_manager" -t upload
```

Si le port serie est bloque, ferme les moniteurs serie (VSCode/Arduino/PuTTY) avant upload.

## API HTTP

Les routes sont definies dans `src/WebApp.cpp`, dans `registerRuntimeRoutes()`.

### Etat reseau / appareils

- `GET /api/status`
  - Retourne l'etat du reseau: `networkState`, `consecutiveFails`, `pingHistory`, `ssid`, `ip`, `targetIp`
- `GET /api/devices`
  - Retourne la liste des appareils avec leur etat (`up` / `down`)

### Configuration

- `GET /api/config`
  - Retourne la config globale (wifi, settings, devices)
- `POST /api/settings`
  - Met a jour les settings reseau/WOL
  - Champs attendus (form-urlencoded):
    - `ping_ip`, `ping_interval`, `fail_threshold`, `wol_retry`, `wol_delay`
    - `use_static` (`1` ou `0`)
    - `static_ip`, `gateway_ip`, `subnet_mask`
- `POST /api/wifi`
  - Met a jour `ssid`/`password` puis redemarre
- `POST /api/restart`
  - Redemarre l'ESP

### Appareils WOL

- `POST /api/device/add` : `name`, `ip`, `mac`
- `POST /api/device/remove` : `id`
- `POST /api/wake` : `all=1` ou `id`

## Notes importantes

- Les parametres sont stockes en NVS: un simple `clean/build/upload` ne les efface pas.
- Pour reset complet de la config:

```powershell
& "C:\Users\adoir\.platformio\penv\Scripts\platformio.exe" run -d "C:\Users\adoir\Documents\Project\esp32_wol_manager" -t erase
```

- L'IP AP est configuree en `192.168.1.1` dans le code actuel. Evite cette valeur si ton routeur LAN est aussi `192.168.1.1` pour limiter les conflits.
