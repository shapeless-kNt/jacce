[Italiano](README.md) · [English](README.en.md) · [**Español**](README.es.md) &nbsp; · &nbsp; [Guía ilustrada](#guía-ilustrada) · [Instalación y configuración por USB](#actualizar-por-usb) · [Descargar jacceOS](#descargar-jacceos) · [Compilación](#compilación)

![jacceOS 0.5d para T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5d.svg)

**jacceOS 0.5d** reúne mensajería por radio, telefonía y mapas en el **T-Deck MAX**. Fuera de la cobertura móvil, puedes enviar mensajes privados LXMF mediante LoRa y [Reticulum](https://reticulum.network/) o entrar en una sala RRC si la red alcanza el nodo central. Con una SIM y cobertura compatibles puedes llamar, enviar SMS y usar datos móviles.

[![Instala y configura jacce por USB](web/configure-es.svg)](https://shapeless-knt.github.io/jacce/#es)

[Novedades de la versión 0.5d](release/NOTES.md#español) · [Leer la guía en una sola página](docs/guide.es.md) · [Firmware](release/) · [SHA-256](release/SHA256SUMS)

[Primeros pasos](#primeros-pasos) · [Ajustes](#ajustes-de-un-vistazo) · [Red móvil](#red-móvil) · [Tareas y RSS](#tareas-y-lector-rss) · [Copia de seguridad](#copia-de-seguridad-y-restauración)

| Inicio | Chat RRC | Mapa GPS | Notas de voz |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/es/home.png" width="172" alt="Inicio"> | <img src="docs/screens/es/ux-room.png" width="172" alt="Chat RRC"> | <img src="docs/screens/es/gps-map.png" width="172" alt="Mapa GPS"> | <img src="docs/screens/es/voice-controls.png" width="172" alt="Notas de voz"> |

> [!CAUTION]
> **En una emergencia, no dependas únicamente de jacceOS para pedir ayuda.** Ten a mano un teléfono que funcione. Las llamadas de emergencia, incluido el 112, y los avisos SOS aún no se han probado de principio a fin en un dispositivo físico. El modo Almacenamiento suspende la telefonía. **Nunca llames a los números de emergencia para hacer pruebas.**

## Primeros pasos

1. **Elige tu código de desbloqueo.** En el primer arranque, elige un PIN de seis cifras o una frase más larga. Es independiente del PIN de la SIM. Para desbloquear, arrastra la flecha hacia la derecha y suéltala al recorrer al menos tres cuartos de la barra. Tienes 5 segundos para empezar a escribir. Después, el teclado se cierra tras 20 segundos de inactividad.
2. **Elige cómo comunicarte.** Toca la barra de estado para abrir los controles rápidos. Activa las radios que necesites y ajusta por separado la luz de la pantalla, la del teclado y el volumen. En **Mensajes → LoRa** elige **LXMF directo** para escribir a una persona o **Chat RRC** para elegir un hub y una sala.
3. **Abre las aplicaciones desde Inicio.** Pulsa `S` para Ajustes, `U` para Utilidades o `E` para los contenidos multimedia. Los mapas sin conexión, las notas, las alarmas y el calendario funcionan también sin red.

### Bloqueo, llamadas y SOS

**Llamadas y SMS.** Teléfono y SMS comparten los contactos. Abre **Recientes** para volver a llamar a un número o **Mensajes → SMS** para retomar una conversación. La grabación requiere un módem compatible y el consentimiento aplicable a la llamada.

En la pantalla de bloqueo, pulsa **BOOT** una vez para poner el dispositivo en reposo. Cinco pulsaciones rápidas abren el panel SOS. Los controles deslizantes también confirman la acción al soltarlos a partir de los tres cuartos del recorrido.

Toca **[Emergency](docs/guide.es.md#emergency)** en la pantalla del PIN para abrir un teclado vacío, sin contactos ni historial. La SIM y la red determinan qué números admite. El teclado 3×4 conserva la misma disposición en Teléfono, en emergencias y durante las llamadas. Las letras ayudan a localizar las cifras. En la última fila están `*`, `0` y `#`. Durante una llamada, muestra el teclado para enviar tonos DTMF y ocúltalo para volver a los controles de audio.

## Ajustes de un vistazo

Las ocho secciones caben en la primera pantalla. Toca **Buscar** para ir a un ajuste por su nombre o **?** para abrir la ayuda de la página cuando esté disponible.

| Sección | Qué puedes ajustar |
| --- | --- |
| [Red móvil](#red-móvil) | Servicios, tecnología de radio, operador, datos, SIM y diagnóstico |
| Conexiones | Wi-Fi, dispositivos cercanos, LoRa y Reticulum |
| Teléfono | Llamadas, audio y reglas de grabación |
| Alertas y SOS | Notificaciones, tonos, vibración, contactos de emergencia y detección de caídas |
| [Seguridad y privacidad](#copia-de-seguridad-y-restauración) | Código, bloqueo de pantalla, información visible y copia en microSD |
| Gestión de energía | Perfiles de consumo, sensores y actividad en segundo plano |
| Pantalla y fuentes | Iluminación, tipografía, tamaño del texto y fondo |
| Dispositivo y teclas | Idioma, hora, teclas, USB, información y registros |

### Mensajes y rutas de radio

En **Conexiones → LoRa**, comprueba la región, la frecuencia, el ancho de banda, el factor de ensanchamiento, la codificación, la potencia y la antena. Puedes controlar la recepción y la transmisión por separado. Los nodos deben usar parámetros compatibles. Abre [LXMF](docs/guide.es.md#3-mensajes-privados-y-nodo-lxmf) para las notas de voz y los mensajes directos.

En **Conexiones → Reticulum** puedes añadir un nodo TCP, configurar los códigos de acceso IFAC y ajustar las preferencias de ruta con **Gravity**. TCP puede usar Wi-Fi o LTE. Las [salas RRC](docs/guide.es.md#4-salas-rrc-y-chat-de-proximidad) requieren además un hub accesible. El chat experimental por BLE permite emparejar dispositivos cercanos. Las salas locales por Wi-Fi usan un canal y una clave comunes.

### Red móvil

El primer botón de los controles rápidos abre los servicios móviles. Con el módem encendido también puedes elegir la tecnología de radio. En **Ajustes → Red móvil** encontrarás las opciones de la SIM y del operador.

| Para elegir… | Abre | Opciones |
| --- | --- | --- |
| Los servicios | **Voz y datos** | Apagado · Solo datos · Voz y SMS · Voz, SMS y datos |
| Las redes permitidas | **Tecnología de radio** | Automático, Solo LTE 4G o Solo GSM 2G |
| El operador | **Selección de red** | Automático o **Buscar redes**. Compara los nombres, códigos, tecnologías y disponibilidad. Confirma la red para esta SIM. |
| La conexión de datos | **Datos móviles** | APN automático o manual, conexión bajo demanda o permanente, consumo y conexión compartida por USB |
| El acceso y la voz | **SIM** e **IMS y llamadas** | PIN, PUK, operador, estado de IMS y VoLTE |

**Cómo leer las barras de señal.** La marca indica tu preferencia. La sigla en la esquina superior izquierda de las barras indica el acceso confirmado por la red. **4G** significa LTE, **2G** GSM, **G** GPRS y **E** EDGE. La red negocia GPRS y EDGE. La sigla permanece oculta hasta que se confirma la tecnología. En modo solo LTE, las llamadas requieren VoLTE.

La búsqueda interrumpe el servicio durante unos minutos y puede retrasar incluso una llamada SOS. Al terminar, el MAX comprueba la reconexión. Que una red figure en la lista no garantiza el registro. La disponibilidad de 2G depende del módem, la SIM, el operador y la cobertura local. Para volver al modo automático, revisa tanto **Tecnología de radio** como **Selección de red**.

**Diagnóstico del módem** muestra señal, registro, eventos, versión y funciones detectadas. En **Consola AT** elige entre 30 consultas en cinco grupos o escribe un comando compatible de hasta 160 caracteres ASCII. Envía `AT+CSQ` para consultar la señal.

### Tareas y lector RSS

- **Barra de estado → Tareas** muestra las aplicaciones en uso y el consumo de memoria estimado de cada una. Toca un nombre para volver a la aplicación o **×** para cerrarla tras confirmar. Guarda antes los cambios. Termina las grabaciones y las copias en su aplicación de origen. Cuando queda poca memoria, jacceOS puede ofrecerte la misma lista.
- El [panel de memoria](docs/tasks.md) muestra el espacio libre y el mayor bloque contiguo en KiB para la RAM, la PSRAM y el área gráfica. La interfaz y el lector RSS disponen de espacios de trabajo reservados.
- **Multimedia → RSS** lee fuentes RSS y Atom por Wi-Fi o datos móviles. Guarda hasta 16 favoritos, elige los intervalos y abre un titular para leer el resumen. La caché conserva hasta tres fuentes. Al cerrar el lector desde Tareas, se suspenden las actualizaciones hasta que lo abras de nuevo y se conservan las suscripciones.

| Teclado en llamada | Selección de red | Fuentes RSS | Copia en microSD |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/es/dtmf.png" width="172" alt="Teclado en llamada"> | <img src="docs/screens/es/operator-scan.png" width="172" alt="Selección de red"> | <img src="docs/screens/es/rss.png" width="172" alt="Fuentes RSS"> | <img src="docs/screens/es/backup-menu.png" width="172" alt="Copia en microSD"> |

## Copia de seguridad y restauración

**Ajustes → Seguridad y privacidad → Copia en microSD** guarda un único archivo de texto, `/jacce.txt`, cifrado con el código de desbloqueo actual. El formato **JBK5** incluye ajustes, luces y teclas, perfiles de radio, identidades y claves, contactos, conversaciones, borradores, grabaciones y archivos gestionados por jacce. Excluye el firmware y el espacio libre. Los datos que solo están en la SIM, los archivos privados del módem y los demás archivos personales de la tarjeta se conservan por separado.

1. **Crea la copia.** Inserta la tarjeta antes de encender el MAX, mantén la SIM original y conecta la alimentación. Guarda los cambios pendientes y termina las llamadas. **Crear copia** lee el APN y el volumen de llamada en reposo, sin tener que llamar. Puede encender brevemente el módem. Con el silencio de radio activo solo se usan valores ya verificados.
2. **Guarda un duplicado.** Espera a que termine la verificación y copia `jacce.txt` en otro soporte. Cada copia completada sustituye a la anterior. Los perfiles de hasta ocho SIM conservan APN, familia IP, estado de IMS, tecnología y selección de operador. La restauración no repite los comandos AT ajenos al perfil gestionado.
3. **Restaura.** Elige **Restaurar copia** e introduce el código actual y el de la copia. La confirmación sustituye los datos y claves del MAX y las carpetas `/jacce`, `/Voice` y `/.jacce051`. También recupera las reglas autorizadas de grabación automática. Mantén la alimentación y la tarjeta conectadas hasta que vuelva la pantalla de bloqueo. Usa el código de la copia y comprueba por separado el perfil del módem con la SIM correspondiente.

**Paso de 4 a 8 MiB.** La capacidad se refiere al espacio de la aplicación. El firmware de destino debe admitir JBK5 y ofrecer un procedimiento de instalación para sus particiones. Para el primer arranque prepara una tarjeta que solo contenga `jacce.txt`. Si falta ese archivo, la versión 0.5d también admite un archivo binario en `/jacce.jbk`.

[Procedimiento y límites](docs/backup.md) · [Datos incluidos](docs/backup-audit.md) · [Formato del archivo](docs/backup-format.md)

## Guía ilustrada

[Lee la guía completa](docs/guide.es.md) o abre directamente un capítulo.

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

La [página USB](https://shapeless-knt.github.io/jacce/#es) siempre se abre en **Instalar o actualizar**. Usa un ordenador de confianza y un navegador compatible con Web Serial. Para cambiar solo los ajustes, pulsa **Configurar**.

> [!WARNING]
> **Actualización de la aplicación** conserva los archivos, las claves y los ajustes. **Instalación completa borra los 16 MiB de memoria flash interna.** Guarda por separado los archivos de la microSD. Sin las claves originales, los archivos cifrados de la tarjeta podrían quedar ilegibles.

Si usas una versión anterior a la 0.5d, elige primero **Actualización de la aplicación**, si es compatible. Tras el reinicio, crea la [copia cifrada en microSD](#copia-de-seguridad-y-restauración). Solo entonces valora la instalación completa. Si no puedes actualizar solo la aplicación y quieres conservar los datos, detente antes de borrar la memoria flash.

<details>
<summary><strong>Actualizar la aplicación o instalar desde cero</strong></summary>

Usa este firmware solo en un **T-Deck MAX con módem A7682E**, ESP32-S3, 16 MiB de memoria flash y 8 MiB de PSRAM. Comprueba el [modelo de la placa](src/boards/tdeckmax/config/BoardConfig.h). El puerto USB solo identifica el chip.

**Antes de una instalación completa**, la opción **Crear una copia en microSD antes de instalar** está activada por defecto.

1. En el MAX, abre **Ajustes → Seguridad y privacidad → Copia en microSD → Crear copia**. Introduce el código solo en el MAX, pulsa **Siguiente → Reiniciar** y comprueba el resultado en la página de la copia tras el reinicio.
2. Elige **Almacenamiento** y abre desde el navegador `/jacce.txt` en la raíz de **jacce microSD**, o selecciona una copia local. La página comprueba la estructura del archivo en el ordenador sin pedirte el PIN ni enviar el archivo. El MAX autentica el contenido al restaurarlo.
3. Si has usado Almacenamiento, expulsa de forma segura todas las unidades del MAX y espera al reinicio. Desbloquea el MAX y vuelve a elegir **Serie**. Confirma en el navegador que es la copia más reciente de este MAX y que has vuelto al modo Serie.

En un MAX vacío, puedes desactivar la opción y confirmar **Continuar sin copia en microSD**. Hazlo solo si aceptas perder los datos y las claves.

**Para ambas operaciones**

1. Mantén la batería conectada, cierra los monitores serie y conecta un solo MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**. Confirma el modelo y pulsa **Conectar y comprobar**. El MAX se reinicia y se interrumpe la telefonía.
2. Antes de cada escritura es obligatorio pulsar **Guardar y verificar la copia de la flash · 16 MiB**. Guarda el archivo `.bin` en un lugar privado del ordenador. Puede contener claves y contraseñas y no incluye la microSD.
3. Revisa la operación antes de escribir. La instalación completa requiere dos confirmaciones, una de ellas escribiendo `MAX`. Deja el cable conectado hasta que termine la verificación. Si falla, detente y lee el error.

[Instalación paso a paso](docs/guide.es.md#instalar-o-actualizar-desde-el-navegador) · [Actualización desde el terminal](#descargar-jacceos)

</details>

### Configuración USB

Una sesión **Serie** autorizada puede reanudarse tras un reinicio de software o del USB mientras el cable siga conectado y reciba alimentación. El MAX arranca bloqueado. Desconectar el cable o cortar la alimentación del puerto cierra la sesión. Una suspensión prolongada del USB también puede revocarla.

<details>
<summary><strong>Configurar el dispositivo y elegir el modo USB</strong></summary>

Si solo quieres cambiar los ajustes, abre **Configurar** en la [página USB](https://shapeless-knt.github.io/jacce/#es). Rellena los campos que quieras cambiar. El navegador no lee los ajustes guardados.

1. Desbloquea el MAX, elige **Serie** y pulsa **Conectar T-Deck MAX** en el navegador.
2. En el MAX abre **Ajustes → Dispositivo y teclas → Configuración USB → Iniciar → Sí**.
3. Pulsa **Enviar configuración** en el navegador. Revisa los cambios en el MAX y toca **Aplicar** antes de que transcurran dos minutos desde el inicio de la sesión.

### Modo USB predeterminado

Por defecto, el MAX activa **Solo carga** tras 10 segundos. Desbloquea el MAX para iniciar una nueva sesión de Serie o Almacenamiento. El bloqueo cierra la configuración del navegador.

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

### Mantenimiento del módem

Actualizar jacceOS conserva el firmware del módem. Abre **Diagnóstico del módem** para consultar las funciones detectadas. El MAX contrasta los datos de la revisión incluso cuando el módem devuelve un identificador abreviado. Comprueba por separado las funciones de audio, grabación y acceso a archivos.

Para [actualizar el módem, volver a una revisión anterior o cambiar de rama](docs/baseband-cli.md) por **microSD** o **Serie**, necesitas un paquete diferencial LFOTA oficial para las revisiones exactas de origen y destino. Se obtiene por separado. Verifica la variante y la huella SHA-256, guarda los archivos del módem y confirma en el dispositivo. Durante el mantenimiento se suspende la telefonía. El módem puede reiniciarse mientras el MAX mantiene la sesión serie autorizada.

## Descargar jacceOS

[Versión 0.5d](release/) · [Todas las versiones](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [Código fuente LGPL](release/jacce-0.5d-library-sources.tar.xz)

| Imagen | Dirección | Uso |
| --- | --- | --- |
| [Aplicación](release/jacce-0.5d-T-Deck-MAX-app.bin) | `0x10000` | Actualización con un cargador de arranque compatible, [las mismas particiones](partitions/jacce-16mb.csv) y la partición `app0` activa y estable. |
| [Firmware completo](release/jacce-0.5d-T-Deck-MAX-full.bin) | `0x0` | Primera instalación. Sobrescribe los ajustes de NVS y la aplicación. |

<details>
<summary>Actualizar solo la aplicación desde el terminal</summary>

Descomprime el paquete completo del proyecto **jacce-0.5d.zip**. Usa el script y la imagen de la aplicación del mismo paquete.

Guarda una copia de los datos de la microSD, cierra el monitor serie y conecta un solo MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**. Desde un terminal en la carpeta del proyecto, sustituye `COM5` por tu puerto.

```sh
python3 -m pip install esptool==5.7.0
python3 scripts/update-app.py --port COM5 --write
```

El [actualizador](scripts/update-app.py) comprueba el chip, las particiones, la versión y la partición activa. Guarda una copia privada en `~/jacce-backups` y escribe solo la aplicación. Omite `--write` para limitarte a comprobar el dispositivo y hacer una copia de seguridad. Si es la primera instalación, copia la memoria flash antes de usar la imagen completa. El [mantenimiento del módem](docs/baseband-cli.md) se realiza por separado.

</details>

## Compilación

Notas técnicas en italiano · [Hardware](docs/T-Deck-MAX.md) · [Consumo](docs/energy.md) · [APN](docs/apn-directory.md) · [Conexión compartida por USB](docs/USB-LTE.md) · [Mantenimiento del módem](docs/baseband-cli.md)

<details>
<summary>Compilar el firmware, preparar la web y ejecutar las pruebas</summary>

Usa un entorno x86-64 compatible con las herramientas del proyecto, Python 3.12 con `venv` y `pip`, un compilador de C/C++, Git, Bash, curl y coreutils. Mantén las carpetas de trabajo fuera del repositorio. El primer comando descarga el firmware del sensor de movimiento. El segundo comprueba las descargas, prepara las herramientas y compila para ESP32-S3.

Este ejemplo fija la fecha de las dependencias que leen `SOURCE_DATE_EPOCH`.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

La imagen completa queda en `../jacce-build/jacce-0.5d-T-Deck-MAX-full.bin` y la aplicación en `../jacce-build/build/jacce.bin`. Puedes reutilizar la carpeta de dependencias con una carpeta de compilación nueva. El [núcleo del protocolo](protocol/) incluye la biblioteca Xtensa y su código fuente. Para volver a compilarlo con las [herramientas indicadas](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), ejecuta `bash scripts/fetch-core-sources.sh` y luego `bash protocol/build-xtensa-jacce.sh` con las dependencias de Cargo en caché.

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

## Orígenes del proyecto

El proyecto tiene sus raíces en los Abruzos, en Italia. [Metro Olografix](https://olografix.org/), una asociación de cultura hacker fundada en Pescara en 1994, puso en marcha [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) para que las comunidades sigan en contacto cuando fallan las redes convencionales. En esta red Michelangelo desarrolló [Bothy](https://github.com/Metro-Olografix/bothy), del que nació **jacce** como proyecto independiente.

El nombre une dos tradiciones de montaña. Un *bothy* es un refugio sencillo de las Tierras Altas de Escocia. En Scanno, en los Apeninos, *iaccë* significa *stazzo*, el lugar donde los pastores pasaban la noche con sus rebaños. [La historia de jacce](docs/guide.es.md#de-pescara-a-los-apeninos)

## Grabación de llamadas · Aviso legal

jacceOS permite grabar llamadas exclusivamente con fines lícitos. Las leyes varían según la jurisdicción y pueden exigir el consentimiento previo de todos los participantes.

Antes de grabar una conversación, comprueba la legislación aplicable y obtén todos los consentimientos necesarios.

La grabación está desactivada de forma predeterminada. Las grabaciones se guardan en el dispositivo y nunca se envían a los desarrolladores.

jacceOS no está diseñado para la interceptación no autorizada, la vigilancia encubierta ni el seguimiento ilícito de terceros.

Eres responsable del uso, la conservación, la protección y la divulgación de las grabaciones.

> Un reinicio puede dejar audio temporal sin cifrar en el módem. Quien tenga acceso a la microSD puede leer los archivos exportados.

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
