[Italiano](README.md) · [English](README.en.md) · [**Español**](README.es.md) &nbsp; · &nbsp; [Guía ilustrada](#guía-ilustrada) · [Instalación y configuración por USB](#actualizar-por-usb) · [Descargar jacceOS](#descargar-jacceos) · [Compilación](#compilación)

![jacceOS 0.5c-2 para T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5c.svg)

# jacceOS 0.5c-2 · LILYGO T-Deck MAX

Entra en una sala RRC por LoRa, envía mensajes privados con LXMF o usa la SIM para llamadas, SMS y datos LTE. jacceOS es una bifurcación independiente de [Bothy](https://github.com/Metro-Olografix/bothy) diseñada para el teclado físico y la pantalla de tinta electrónica del MAX.

[![Instala y configura jacce por USB](web/configure-es.svg)](https://shapeless-knt.github.io/jacce/#es)

[Novedades de la versión 0.5c-2](release/NOTES.md#español) · [Leer la guía en una sola página](docs/guide.es.md) · [ZIP](https://github.com/shapeless-kNt/jacce/releases/download/0.5c-2/jacce-0.5c-2.zip) · [SHA-256](release/SHA256SUMS)

| Inicio | Chat RRC | Archivos | Notas de voz |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/es/home.png" width="172" alt="Inicio"> | <img src="docs/screens/es/ux-room.png" width="172" alt="Chat RRC"> | <img src="docs/screens/es/files.png" width="172" alt="Archivos"> | <img src="docs/screens/es/voice-controls.png" width="172" alt="Notas de voz"> |

> [!CAUTION]
> **En una emergencia, no dependas únicamente de jacceOS para pedir ayuda.** Ten a mano un teléfono que funcione. Las llamadas de emergencia y los avisos SOS aún no se han probado de principio a fin en un dispositivo físico. El modo Almacenamiento suspende la telefonía. **Nunca llames al [112](https://digital-strategy.ec.europa.eu/es/policies/112) para hacer pruebas.**

## Novedades de la versión 0.5c-2

- **Archivos** · Toca para abrir o mantén pulsado para ver las propiedades. Copia o mueve varios archivos en segundo plano. El módem requiere PIN.
- **Audio y RSS** · Escucha la radio mientras lees las noticias. Elige un intervalo por fuente y un micrófono para las notas de voz.
- **Teléfono** · Guarda un número desde el teclado. La grabación opcional requiere PIN y microSD. Lee el aviso y verifica ambas voces en una prueba autorizada.
- **RRC** · Toca un apodo para ver los datos del remitente. Si tiene dirección LXMF, puedes añadirlo a tus contactos.

## Primeros pasos

Crea tu código de desbloqueo en el primer arranque. Toca **Abrir apps** en la pantalla de inicio. Desde la barra de estado puedes elegir qué radios utilizar.

| Tarea | Por dónde empezar |
| --- | --- |
| [Primeros pasos](docs/guide.es.md#1-primer-desbloqueo-inicio-y-teclados) | Crea un código personal. No hay un PIN de fábrica. |
| [Llamadas y SMS](docs/guide.es.md#lte-en-los-controles-rápidos) | Toca la barra de estado y elige **LTE voz** o **LTE v+d**. |
| [Mensajes directos](docs/guide.es.md#3-mensajes-privados-y-nodo-lxmf) | Abre **Mensajes → LoRa → LXMF directo**. |
| [Salas RRC](docs/guide.es.md#conectarse-al-chat-rrc) | Abre **Mensajes → LoRa → Chat RRC**, elige un hub y entra en una sala. |
| [Autonomía](docs/guide.es.md#perfiles-de-energía) | Elige **Ajustes → Gestión de energía → Perfil energético → Ahorro máximo**. |

## Guía ilustrada

<!-- guide:start -->

**Comunicación**

- [01 · Primer desbloqueo, Inicio y teclados](docs/guide.es.md#1-primer-desbloqueo-inicio-y-teclados)
- [02 · Teléfono, contactos y SMS](docs/guide.es.md#2-teléfono-contactos-y-sms)
- [03 · Mensajes privados y nodo LXMF](docs/guide.es.md#3-mensajes-privados-y-nodo-lxmf)
- [04 · Salas RRC y chat de proximidad](docs/guide.es.md#4-salas-rrc-y-chat-de-proximidad)

**Aplicaciones y herramientas**

- [05 · Utilidades, alarmas y agenda](docs/guide.es.md#5-utilidades-alarmas-y-agenda)
- [06 · Mapas, noticias, música y lectura](docs/guide.es.md#6-mapas-noticias-música-y-lectura)
- [07 · Archivos, movimiento, PING, TRACEROUTE y SSH](docs/guide.es.md#7-archivos-movimiento-ping-traceroute-y-ssh)
- [08 · Juegos y puntuaciones](docs/guide.es.md#8-juegos-y-puntuaciones)

**Dispositivo y redes**

- [09 · Ajustes, USB y autonomía](docs/guide.es.md#9-ajustes-usb-y-autonomía)
- [10 · Wi-Fi, LTE y SIM](docs/guide.es.md#10-wi-fi-lte-y-sim)
- [11 · Ajustes de LoRa y Reticulum](docs/guide.es.md#11-ajustes-de-lora-y-reticulum)
- [12 · Notificaciones, tonos y vibración](docs/guide.es.md#12-notificaciones-tonos-y-vibración)
- [13 · Bloqueo, privacidad y emergencias](docs/guide.es.md#13-bloqueo-privacidad-y-emergencias)

<!-- guide:end -->

## Actualizar por USB

Si ya tienes jacceOS, desbloquea el dispositivo y elige **Serie**. Abre la [página USB](https://shapeless-knt.github.io/jacce/#es) en un ordenador de confianza. Puedes actualizar el firmware o cambiar solo los ajustes.

> [!WARNING]
> Elige **Actualización de la aplicación** para conservar archivos, claves y ajustes. La **instalación completa borra toda la memoria flash interna**. Antes de continuar, guarda y verifica la copia de seguridad y haz otra copia de la microSD por separado.

<details>
<summary><strong>Actualizar la aplicación o instalar desde cero</strong></summary>

Usa este firmware solo en un **LILYGO T-Deck MAX con módem SIMCom A7682E**, ESP32-S3, 16 MiB de memoria flash y 8 MiB de PSRAM. Comprueba el [modelo de la placa](src/boards/tdeckmax/config/BoardConfig.h). El puerto USB solo identifica el chip.

> Elige **Actualización de la aplicación** en un MAX compatible para conservar archivos, claves y ajustes. **Instalación completa** borra los 16 MiB de memoria flash. Sin las claves originales podrías perder el acceso a los archivos cifrados de la microSD.

1. Guarda una copia de la microSD por separado, mantén la batería conectada y cierra los monitores serie. Conecta un solo MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**.
2. Abre la [página USB](https://shapeless-knt.github.io/jacce/#es) en un ordenador de confianza con un navegador compatible con Web Serial. Pulsa **Instalar o actualizar**, elige la operación, confirma el modelo y pulsa **Conectar y comprobar**. El MAX se reinicia y se interrumpe la telefonía.
3. Pulsa **Guardar y verificar copia**. Guarda la copia en un lugar privado porque puede contener claves y contraseñas.
4. Revisa la operación antes de escribir. La instalación completa requiere dos confirmaciones, una de ellas escribiendo `MAX`. Deja el cable conectado hasta que termine la verificación. Si falla, detente y lee el error.

[Instalación paso a paso](docs/guide.es.md#instalar-o-actualizar-desde-el-navegador) · [Actualización desde el terminal](#descargar-jacceos)

</details>

### Configuración USB

<details>
<summary><strong>Configurar el dispositivo y elegir el modo USB</strong></summary>

Si solo quieres cambiar los ajustes, abre **Configurar** en la [página USB](https://shapeless-knt.github.io/jacce/#es). Rellena los campos que quieras cambiar. El navegador no lee los ajustes guardados.

1. Desbloquea el MAX, elige **Serie** y pulsa **Conectar T-Deck MAX** en el navegador.
2. En el MAX abre **Ajustes → Dispositivo y teclas → Configuración USB → Iniciar → Sí**.
3. Pulsa **Enviar configuración** en el navegador. Revisa los cambios en el MAX y toca **Aplicar** antes de que transcurran dos minutos desde el inicio de la sesión.

### Modo USB predeterminado

Por defecto, el MAX activa **Solo carga** tras 10 segundos. Si el dispositivo está bloqueado, **Serie** y **Almacenamiento** requieren que lo desbloquees incluso al terminar la cuenta atrás. El bloqueo cierra la configuración del navegador. El modo USB elegido sigue activo hasta que desconectes el cable o el puerto deje de suministrar energía.

Abre **Configuración USB → Elegir modo USB** para cambiar de modo sin desconectar el cable. En el mismo menú puedes ajustar la espera y exigir un código de acceso a los archivos. El código no cifra los archivos. Si confirmas Serie o Almacenamiento como modo predeterminado, un ordenador podría acceder automáticamente al MAX desbloqueado.

[Ajustes y contraseñas USB](docs/guide.es.md#elegir-el-modo-usb) · [Configuración desde el navegador](docs/guide.es.md#configurar-el-max-desde-el-navegador)

</details>

<details>
<summary><strong>Copiar archivos y expulsar las unidades</strong></summary>

**El modo Almacenamiento reinicia el MAX y suspende la telefonía y las aplicaciones. Puedes perder llamadas.**

1. Si usas una microSD, insértala antes de conectar el cable. Desbloquea el MAX y elige **Almacenamiento**.
2. Abre **jacce Internal** para acceder a los archivos personales. Puede aparecer vacía porque los ajustes, las claves y las bases de datos privadas se guardan por separado. Si se detecta la tarjeta, **jacce microSD** muestra todo su contenido. Cancela cualquier solicitud de formateo.
3. Espera a que termine la escritura y **expulsa de forma segura todas las unidades del MAX** desde el ordenador. Cuando el MAX recibe y confirma la última expulsión, se reinicia en **Solo carga** sin volver a mostrar el selector USB. Puedes dejar el cable conectado.

Si el MAX sigue en Almacenamiento, desconecta el cable solo cuando el ordenador confirme que puedes retirar todas las unidades con seguridad. [Detalles del almacenamiento](docs/guide.es.md#transferir-archivos-por-usb)

</details>

## Descargar jacceOS

[Versión 0.5c-2](https://github.com/shapeless-kNt/jacce/releases/tag/0.5c-2) · [Todas las versiones](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [Código fuente LGPL](release/jacce-0.5c-2-library-sources.tar.xz)

| Imagen | Dirección | Uso |
| --- | --- | --- |
| [Aplicación](release/jacce-0.5c-2-T-Deck-MAX-app.bin) | `0x10000` | Actualización con un cargador de arranque compatible, [las mismas particiones](partitions/jacce-16mb.csv) y la partición `app0` activa y estable. |
| [Firmware completo](release/jacce-0.5c-2-T-Deck-MAX-full.bin) | `0x0` | Primera instalación. Sobrescribe los ajustes de NVS y la aplicación. |

<details>
<summary>Actualizar solo la aplicación desde el terminal</summary>

Descomprime el [paquete completo del proyecto](https://github.com/shapeless-kNt/jacce/releases/download/0.5c-2/jacce-0.5c-2.zip). Usa el script y la imagen de la aplicación del mismo paquete.

Guarda una copia de los datos de la microSD, cierra el monitor serie y conecta un solo MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**. Abre PowerShell en la carpeta del proyecto y sustituye `COM5` por tu puerto.

```powershell
py -m pip install esptool==5.7.0
py .\scripts\update-app.py --port COM5 --write
```

El [actualizador](scripts/update-app.py) comprueba el chip, las particiones, la versión y la partición activa. Guarda una copia privada en `%USERPROFILE%\jacce-backups` y escribe solo la aplicación. Omite `--write` para limitarte a comprobar el dispositivo y hacer una copia de seguridad. Si es la primera instalación, copia la memoria flash antes de usar la imagen completa. El [mantenimiento del módem](docs/baseband-cli.md) se realiza por separado.

</details>

## Compilación

Notas técnicas en italiano · [Hardware](docs/T-Deck-MAX.md) · [Consumo](docs/energy.md) · [APN](docs/apn-directory.md) · [Conexión compartida por USB](docs/USB-LTE.md) · [Mantenimiento del módem](docs/baseband-cli.md)

<details>
<summary>Compilar el firmware, preparar la web y ejecutar las pruebas</summary>

En Linux x86-64, incluido WSL, instala Python 3.12 con `venv` y `pip`, las herramientas de compilación de C/C++, Git, Bash, curl y coreutils. Mantén las carpetas de trabajo fuera del repositorio. El primer comando descarga el firmware de Bosch. El segundo comprueba las descargas, prepara las herramientas y compila para ESP32-S3.

Este ejemplo fija la fecha de las dependencias que leen `SOURCE_DATE_EPOCH`.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

La imagen completa queda en `../jacce-build/jacce-0.5c-2-T-Deck-MAX-full.bin` y la aplicación en `../jacce-build/build/jacce.bin`. Puedes reutilizar la carpeta de dependencias con una carpeta de compilación nueva. El [núcleo del protocolo](protocol/) incluye la biblioteca Xtensa y su código fuente. Para volver a compilarlo con las [herramientas indicadas](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), ejecuta `bash scripts/fetch-core-sources.sh` y luego `bash protocol/build-xtensa-jacce.sh` con las dependencias de Cargo en caché.

Para preparar la página USB con el firmware verificado y las bibliotecas locales, ejecuta `python3 scripts/prepare-web.py ../jacce-web` con una carpeta de destino nueva. Sirve esa carpeta mediante HTTPS.

### Simulador y pruebas

Instala CMake, un compilador de C++17, zlib, Python, Pillow y NumPy. Usa Node.js 22 para las pruebas del configurador USB. El simulador sin ventana ejecuta la interfaz del firmware con datos de ejemplo. Para usarlo en una ventana interactiva, instala SDL2 y configura el proyecto con `-DJACCE_HEADLESS_ONLY=OFF`.

```bash
python3 scripts/verify-release.py
python3 tests/test_max_target.py
python3 tests/usbnet/run.py --deps ../jacce-deps
JACCE_USB_STAGE=../jacce-web node --test tests/usb_web/serial.test.cjs tests/usb_web/installer.test.mjs
python3 scripts/check-localizations.py
python3 scripts/check-pixel-icons.py
python3 scripts/check-packed-ink.py
cmake -S sim -B build/sim -DJACCE_HEADLESS_ONLY=ON -DJACCE_TEST_PACKED_INK=ON
cmake --build build/sim -j4
ctest --test-dir build/sim --output-on-failure
cmake -S tests/host -B build/host
cmake --build build/host -j4
ctest --test-dir build/host --output-on-failure
```

</details>

## Grabación de llamadas · Aviso legal

jacceOS permite grabar llamadas exclusivamente con fines lícitos. Las leyes varían según la jurisdicción y pueden exigir el consentimiento previo de todos los participantes.

Antes de grabar una conversación, comprueba la legislación aplicable y obtén todos los consentimientos necesarios.

La grabación está desactivada de forma predeterminada. Las grabaciones se guardan en el dispositivo y nunca se envían a los desarrolladores.

jacceOS no está diseñado para la interceptación no autorizada, la vigilancia encubierta ni el seguimiento ilícito de terceros.

Eres responsable del uso, la conservación, la protección y la divulgación de las grabaciones.

> Un reinicio puede dejar audio temporal sin cifrar en el módem. Quien tenga acceso a la microSD puede leer los archivos exportados.

<details>
<summary>El origen de jacce · Abruzos y Metro Olografix</summary>

## De Pescara a los Apeninos

[Metro Olografix](https://olografix.org/) es una asociación de hackers fundada en Pescara, Italia, en 1994. En aquellos años, para intercambiar mensajes a veces había que llamar por teléfono a un tablón de anuncios electrónico que gestionaba alguien de tu ciudad. Hoy en día, un nodo de radio instalado en una azotea puede poner en contacto a personas que viven en lados opuestos de un valle.

[Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) continúa esa tradición. Su objetivo es que las comunidades puedan mantenerse en contacto donde la cobertura escasea o fallan las redes habituales. La asociación ha probado enlaces LoRa de 868 MHz en los alrededores de Pescara y Chieti, en la costa del Adriático y hacia el interior, en dirección a L’Aquila. Sus redes Meshtastic y [Reticulum](https://reticulum.network/) utilizan protocolos distintos, aunque compartan la misma tecnología de radio.

En esta red Reticulum, Michelangelo desarrolló [Bothy](https://github.com/Metro-Olografix/bothy), el proyecto del que nace jacce. La base técnica procede de [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) y de las implementaciones de referencia de Reticulum y [LXMF](https://github.com/markqvist/LXMF) de Mark Qvist. Con LoRa puedes comunicarte con otro nodo compatible sin un operador de telefonía móvil, siempre que exista una ruta de radio. Por Wi-Fi o LTE puedes conectarte a la misma red mediante TCP. Las conversaciones en grupo requieren un servicio RRC accesible, como [rrcd](https://github.com/Metro-Olografix/rrcd).

## De un bothy a un jacce

En Escocia, un *bothy* es un refugio sencillo de montaña, a menudo una construcción de piedra que en su día usaron pastores o trabajadores de fincas. Hoy, muchos permanecen abiertos para que los caminantes se alojen gratis. La mayoría carece de electricidad y agua corriente. Quien pasa por allí encuentra un techo y deja el lugar preparado para la siguiente persona. Esa costumbre inspiró el nombre de Bothy.

En los pastos de verano de las montañas de los Abruzos, los pastores necesitaban un lugar para reunir a los rebaños por la noche, dormir y elaborar productos lácteos. Un *stazzo* podía incluir un redil y una cabaña construida con piedra de la zona. Estos lugares volvían a cobrar vida cada temporada, al llegar los rebaños desde sus pastos de invierno.

**jacce** toma su nombre de *iaccë*, palabra documentada en el dialecto de Scanno, en la provincia de L’Aquila, con el significado de *stazzo*. Se conserva en los topónimos *Iaccë dë lla Rjéië* e *Iaccë dë lla Sparvèra*. La j del nombre del proyecto representa el sonido inicial de la palabra inglesa *yes*. Un *jacce* puede designar el conjunto de las instalaciones pastoriles, incluido el redil. Lo que comparte con un *bothy* escocés es la idea de un lugar de descanso en la montaña, construido con recursos locales y mantenido gracias al trabajo de quienes pasaron antes.

**Para saber más** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entradas 78 y 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

</details>

## Licencia y créditos

El proyecto jacce conserva la [licencia Reticulum](LICENSE) de [Bothy](https://github.com/Metro-Olografix/bothy). Las condiciones completas incluyen los derechos de autor de Ratspeak LLC y obligan a conservar los avisos. Prohíben el uso en sistemas concebidos para causar daño deliberado a las personas y en la creación de conjuntos de datos para entrenar modelos de inteligencia artificial, aprendizaje automático o lenguaje. Consulta [NOTICE](NOTICE) y las [licencias de terceros](THIRD_PARTY_NOTICES.md).

Gracias a [Michelangelo (@michelangelomo)](https://github.com/michelangelomo) por crear Bothy y compartir su código fuente. Gracias también a quienes alojan nodos, instalan antenas y prueban enlaces sobre el terreno en Metro Olografix y Abruzzo Off-Grid, a Mark Qvist por Reticulum y LXMF y a Ratspeak por el software del dispositivo portátil.

Gracias a los autores de [BitchX](https://sourceforge.net/projects/bitchx/files/ircii-pana/bitchx-1.2.1/), en especial a Colten Edwards (panasync) y Kevin Easton (caf), y a NeURo por [BitchR](https://github.com/Metro-Olografix/bitchr).

### Licencia de BitchX

El [texto original](licenses/BitchX.txt) incluye los créditos de los gráficos y del rediseño de BitchR.

<details>
<summary><strong>Leer la licencia completa</strong></summary>

```text
BitchX artwork, including the BitchR redraw by kNt (shapeless).

Copyright (c) 1990 Michael Sandroff.
Copyright (c) 1991, 1992 Troy Rollo.
Copyright (c) 1992-1996 Matthew Green.
Copyright 1993, 1997 Jeremy Nelson.
Copyright 1994 Jake Khuon.
Copyright 1995, 1998 Jeremy Nelson and others ("EPIC Software Labs").
Copyright 1996-2004 Colten Edwards et al.
Copyright 2008-2012 Kevin Easton et al.
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:
1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.
3. The names of the author(s) may not be used to endorse or promote
   products derived from this software without specific prior written
   permission.

THIS SOFTWARE IS PROVIDED BY THE AUTHORS ``AS IS'' AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE AUTHORS BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
SUCH DAMAGE.
```

</details>
