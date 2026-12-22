## jacceOS 0.5b-7 · LILYGO T-Deck MAX

[Italiano](https://github.com/shapeless-kNt/jacce/blob/main/README.md) · [English](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md) · [Español](https://github.com/shapeless-kNt/jacce/blob/main/README.es.md)

### Italiano

- **LTE dai controlli rapidi.** Tocca il riquadro per passare da **LTE off** a **LTE dati**, **LTE voce**, **LTE v+d** e di nuovo **LTE off**. Per scegliere direttamente apri **Impostazioni → Connessioni → Rete mobile → Modalità LTE**.
- **Solo dati** sospende sul MAX l’accesso alle chiamate ordinarie e agli SMS. La rete può continuare a consegnarli. Il MAX conserva gli SMS senza avvisi e silenzia le chiamate senza rifiutarle. Possono risultare perse. I comandi di emergenza restano disponibili. Con **LTE dati** o **LTE v+d** puoi scegliere fra **Su richiesta** e **Sempre attivo**. Il MAX ricorda la scelta.
- **Gravity.** In **Connessioni → Reticulum → Avanzate → Gravity** assegna valori con segno a LoRa, TCP via Wi-Fi e TCP via LTE. Il valore iniziale è `0` per tutti. A parità di data di emissione dell’annuncio e con un numero di salti uguale o inferiore, una Gravity superiore può far preferire il nuovo percorso. Un annuncio più recente resta prioritario. La priorità IP si imposta a parte.
- **Chat RRC.** Il MAX cerca il servizio salvato di norma prima su Wi-Fi, poi su LTE e infine su LoRa. Rispetta le radio abilitate, la priorità IP, i dati disattivati e il silenzio radio. Dopo un’interruzione riprova secondo il profilo energetico e rientra nelle stanze salvate appena possibile. La consegna richiede un servizio raggiungibile.
- **Guida e configurazione USB** in italiano, inglese e spagnolo. Tocca **?** sul MAX o apri il [configuratore USB](https://shapeless-knt.github.io/jacce/#it).

Per aggiornare un MAX compatibile da 16 MiB con A7682E usa `scripts/update-app.py`. Salva prima i dati della microSD. L’immagine completa sovrascrive le impostazioni NVS. [Istruzioni](https://github.com/shapeless-kNt/jacce/blob/main/README.md#scarica-jacceos)

### English

- **LTE in Quick controls.** Tap the tile to cycle through **LTE off**, **LTE data**, **LTE voice**, **LTE v+d** and back to **LTE off**. Select a mode directly under **Settings → Connections → Mobile network → LTE mode**.
- **Data only** suspends access to ordinary calls and SMS on the MAX. The network can still deliver them. The MAX stores incoming SMS without alerts and silences calls without rejecting them. Calls may appear as missed. Emergency controls remain available. With **LTE data** or **LTE v+d**, choose **On demand** or **Always on**. The MAX remembers your choice.
- **Gravity.** In **Connections → Reticulum → Advanced → Gravity**, set signed values for LoRa, TCP via Wi-Fi and TCP via LTE. All three default to `0`. For announces with the same emission timestamp, a new route with the same or fewer hops and a higher Gravity can take priority. A newer announce still wins. Set IP priority separately.
- **RRC Chat.** By default, the MAX looks for the saved service over Wi-Fi, then LTE, then LoRa. It respects enabled radios, IP priority, disabled mobile data and radio silence. After an interruption it retries according to the power profile and rejoins saved rooms when possible. Delivery requires a reachable service.
- **Help and USB setup** in English, Italian and Spanish. Tap **?** on the MAX or open the [USB configurator](https://shapeless-knt.github.io/jacce/#en).

Use `scripts/update-app.py` to update a compatible 16 MiB MAX with A7682E. Back up your microSD data first. The full image overwrites NVS settings. [Instructions](https://github.com/shapeless-kNt/jacce/blob/main/README.en.md#download-jacceos)

### Español

- **LTE en los controles rápidos.** Toca el botón para pasar de **LTE off** a **LTE datos**, **LTE voz**, **LTE v+d** y de nuevo a **LTE off**. Para elegir directamente, abre **Ajustes → Conexiones → Red móvil → Modo LTE**.
- **Solo datos** suspende el acceso a las llamadas ordinarias y los SMS en el MAX. La red aún puede entregarlos. El MAX guarda los SMS sin avisar y silencia las llamadas sin rechazarlas. Pueden aparecer como perdidas. Los controles de emergencia siguen disponibles. Con **LTE datos** o **LTE v+d** puedes elegir entre **Bajo demanda** y **Siempre activo**. El MAX recuerda tu elección.
- **Gravity.** En **Conexiones → Reticulum → Avanzado → Gravity**, asigna valores con signo a LoRa, TCP por Wi-Fi y TCP por LTE. Los tres empiezan en `0`. Si dos anuncios tienen la misma marca temporal de emisión y la ruta nueva tiene los mismos saltos o menos, un valor de Gravity superior puede darle preferencia. Un anuncio más reciente sigue teniendo prioridad. La prioridad IP se configura por separado.
- **Chat RRC.** De forma predeterminada, el MAX busca el servicio guardado primero por Wi-Fi, después por LTE y por último por LoRa. Respeta las radios habilitadas, la prioridad IP, la desactivación de datos móviles y el silencio de radio. Tras un corte, reintenta la conexión según el perfil energético y vuelve a entrar en las salas guardadas en cuanto es posible. Para entregar mensajes hace falta un servicio accesible.
- **Ayuda y configuración USB** en español, italiano e inglés. Toca **?** en el MAX o abre el [configurador USB](https://shapeless-knt.github.io/jacce/#es).

Para actualizar un MAX compatible de 16 MiB con A7682E, usa `scripts/update-app.py`. Haz primero una copia de los datos de la microSD. La imagen completa sobrescribe la configuración NVS. [Instrucciones](https://github.com/shapeless-kNt/jacce/blob/main/README.es.md#descargar-jacceos)
