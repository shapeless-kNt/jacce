## jacceOS 0.5b-9 · LILYGO T-Deck MAX

[Italiano](https://github.com/shapeless-kNt/jacce/blob/main/README.md) · [English](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md) · [Español](https://github.com/shapeless-kNt/jacce/blob/main/README.es.md)

### Italiano

**Wi-Fi nella barra di stato.** Sulla Home, nella schermata di blocco, nei menu e nelle app, l’icona è barrata se il Wi-Fi è spento, grigia se è acceso senza rete e lampeggia come LTE durante la connessione. Le tacche usano le stesse soglie di **Impostazioni → Connessioni → Wi-Fi**, senza nuove scansioni.

| Tacche | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Segnale (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 o sconosciuto |

Su un MAX compatibile da 16 MiB con A7682E puoi passare direttamente dalla **0.5b-7** o dalla **0.5b-8** alla **0.5b-9**. Salva i dati della microSD, poi usa `scripts/update-app.py` della nuova versione. L’immagine completa sovrascrive le impostazioni NVS. [Istruzioni](https://github.com/shapeless-kNt/jacce/blob/main/README.md#scarica-jacceos)

### English

**Wi-Fi in the status bar.** On the Home and lock screens, in menus and in apps, the Wi-Fi icon is crossed out when off, gray when on but disconnected, and blinks like LTE while connecting. Signal bars use the same thresholds as **Settings → Connections → Wi-Fi** without extra scans.

| Bars | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Signal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 or unknown |

On a compatible 16 MiB MAX with A7682E, you can update directly from **0.5b-7** or **0.5b-8** to **0.5b-9**. Back up your microSD data, then run `scripts/update-app.py` from the new release. The full image overwrites NVS settings. [Instructions](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md#download-jacceos)

### Español

**Wi-Fi en la barra de estado.** En Inicio, en la pantalla de bloqueo, en los menús y en las aplicaciones, el icono aparece tachado si el Wi-Fi está apagado y en gris si está encendido sin conexión. Parpadea como el de LTE mientras se conecta. Las barras usan los mismos umbrales que **Ajustes → Conexiones → Wi-Fi**, sin buscar redes de nuevo.

| Barras | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Señal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 o desconocida |

En un MAX compatible de 16 MiB con A7682E, puedes pasar directamente de **0.5b-7** o **0.5b-8** a **0.5b-9**. Haz una copia de los datos de la microSD y ejecuta `scripts/update-app.py` de la nueva versión. La imagen completa sobrescribe la configuración NVS. [Instrucciones](https://github.com/shapeless-kNt/jacce/blob/main/README.es.md#descargar-jacceos)
