[Italiano](README.md) · [English](README.en.md) · [**Español**](README.es.md) &nbsp; · &nbsp; [Instalar](#actualizar-por-usb) · [Configurar](#configuración-usb) · [Transferir archivos](#transferir-archivos-por-usb) · [Guía](docs/guide.es.md)

![jacceOS 0.5b-15 para T-Deck MAX · shapeless-kNt/jacce](docs/jacceos.svg)

# jacceOS para T-Deck MAX

Con **jacceOS** puedes intercambiar mensajes y notas de voz por LXMF, participar en salas RRC en Reticulum y usar llamadas, SMS y datos LTE. Escribe con el teclado físico o en la pantalla táctil de tinta electrónica.

[![Instala y configura jacce por USB](web/configure-es.svg)](https://shapeless-knt.github.io/jacce/#es)

[Novedades de la versión 0.5b-15](release/NOTES.md#español) · [Descargar firmware](#descargar-jacceos) · [Compilar el código fuente](#compilación)

## Actualizar por USB

Usa este firmware solo en un **LILYGO T-Deck MAX con módem SIMCom A7682E**, ESP32-S3, 16 MiB de memoria flash y 8 MiB de PSRAM. Comprueba el [modelo de la placa](src/boards/tdeckmax/config/BoardConfig.h). El puerto USB solo identifica el chip.

> [!WARNING]
> Elige **Actualización de la aplicación** en un MAX compatible para conservar archivos, claves y ajustes. **Instalación completa** borra los 16 MiB de memoria flash. Sin las claves originales podrías perder el acceso a los archivos cifrados de la microSD.

1. Guarda una copia de la microSD por separado, mantén la batería conectada y cierra los monitores serie. Conecta un solo MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**.
2. Abre la [página USB](https://shapeless-knt.github.io/jacce/#es) en un ordenador de confianza con un navegador compatible con Web Serial. Pulsa **Instalar o actualizar**, elige la operación, confirma el modelo y pulsa **Conectar y comprobar**. El MAX se reinicia y se interrumpe la telefonía.
3. Pulsa **Guardar y verificar copia**. Guarda la copia en un lugar privado porque puede contener claves y contraseñas.
4. Revisa la operación antes de escribir. La instalación completa requiere dos confirmaciones, una de ellas escribiendo `MAX`. Deja el cable conectado hasta que termine la verificación. Si falla, detente y lee el error.

[Instalación paso a paso](docs/guide.es.md#instalar-o-actualizar-desde-el-navegador) · [Actualización desde el terminal](#descargar-jacceos)

## Configuración USB

Si solo quieres cambiar los ajustes, abre **Configurar** en la [página USB](https://shapeless-knt.github.io/jacce/#es). Rellena los campos que quieras cambiar. El navegador no lee los ajustes guardados.

1. Desbloquea el MAX, elige **Serie** y pulsa **Conectar T-Deck MAX** en el navegador.
2. En el MAX abre **Ajustes → Dispositivo y teclas → Configuración USB → Iniciar → Sí**.
3. Pulsa **Enviar configuración** en el navegador. Revisa los cambios en el MAX y toca **Aplicar** antes de que transcurran dos minutos desde el inicio de la sesión.

### Elegir el modo USB

Por defecto, el MAX activa **Solo carga** tras 10 segundos. Si el dispositivo está bloqueado, **Serie** y **Almacenamiento** requieren que lo desbloquees incluso al terminar la cuenta atrás. Al bloquear el MAX se cierra el puerto serie.

Abre **Configuración USB → Elegir modo USB** para cambiar de modo sin desconectar el cable. En el mismo menú puedes ajustar la espera y exigir un código de acceso a los archivos. El código no cifra los archivos. Si confirmas Serie o Almacenamiento como modo predeterminado, un ordenador podría acceder automáticamente al MAX desbloqueado.

[Ajustes y contraseñas USB](docs/guide.es.md#elegir-el-modo-usb) · [Configuración desde el navegador](docs/guide.es.md#configurar-el-max-desde-el-navegador)

## Transferir archivos por USB

**El modo Almacenamiento reinicia el MAX y suspende la telefonía y las aplicaciones. Puedes perder llamadas.**

1. Si usas una microSD, insértala antes de conectar el cable. Desbloquea el MAX y elige **Almacenamiento**.
2. Abre **jacce Internal** para acceder a los archivos personales. Puede aparecer vacía porque los ajustes, las claves y las bases de datos privadas se guardan por separado. Si se detecta la tarjeta, **jacce microSD** muestra todo su contenido. Cancela cualquier solicitud de formateo.
3. Espera a que termine la escritura y **expulsa de forma segura todas las unidades del MAX** desde el ordenador. Cuando el MAX recibe y confirma la última expulsión, se reinicia en **Solo carga** sin volver a mostrar el selector USB. Puedes dejar el cable conectado.

Si el MAX sigue en Almacenamiento, desconecta el cable solo cuando el ordenador confirme que puedes retirar todas las unidades con seguridad. [Detalles del almacenamiento](docs/guide.es.md#transferir-archivos-por-usb)

## Guía ilustrada

[Consulta los 13 capítulos de la guía](docs/guide.es.md) o elige una tarea.

| Tarea | Por dónde empezar |
| --- | --- |
| [Primeros pasos](docs/guide.es.md#1-primer-desbloqueo-inicio-y-teclados) | Crea un código personal. No hay un PIN de fábrica. |
| [Llamadas y SMS](docs/guide.es.md#lte-en-los-controles-rápidos) | Toca la barra de estado y elige **LTE voz** o **LTE v+d**. |
| [Mensajes directos](docs/guide.es.md#3-mensajes-privados-y-nodo-lxmf) | Abre **Mensajes → LoRa → LXMF directo**. |
| [Salas RRC](docs/guide.es.md#conectarse-al-chat-rrc) | Abre **Mensajes → LoRa → Chat RRC**, elige un hub y entra en una sala. |
| [Autonomía](docs/guide.es.md#perfiles-de-energía) | Elige **Ajustes → Gestión de energía → Perfil energético → Ahorro máximo**. |

Ten a mano un teléfono que funcione para las [emergencias](docs/guide.es.md#13-bloqueo-privacidad-y-emergencias). El servicio depende de la cobertura, la SIM y el operador. Nunca llames al 112 para hacer pruebas.

### Gravity y las rutas de Reticulum

Por defecto, el MAX busca el hub guardado por Wi-Fi, luego por LTE y por último por LoRa, según las radios activadas. En **Ajustes → Conexiones → Reticulum → Avanzado → Gravity** puedes [ajustar la preferencia entre rutas](docs/guide.es.md#gravity-y-las-rutas-de-reticulum). Para elegir la conexión IP usa **Prioridad de enlace**.

## Descargar jacceOS

[Versión 0.5b-15](https://github.com/shapeless-kNt/jacce/releases/tag/0.5b-15) · [Todas las versiones](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [Código fuente LGPL](release/jacce-0.5b-15-library-sources.tar.xz)

| Imagen | Dirección | Uso |
| --- | --- | --- |
| [Aplicación](release/jacce-0.5b-15-T-Deck-MAX-app.bin) | `0x10000` | Actualización con un cargador de arranque compatible, [las mismas particiones](partitions/jacce-16mb.csv) y la partición `app0` activa y estable. |
| [Firmware completo](release/jacce-0.5b-15-T-Deck-MAX-full.bin) | `0x0` | Primera instalación. Sobrescribe los ajustes de NVS y la aplicación. |

<details>
<summary>Actualizar solo la aplicación desde el terminal</summary>

Descomprime el [paquete completo del proyecto](https://github.com/shapeless-kNt/jacce/releases/download/0.5b-15/jacce-0.5b-15.zip). Usa el script y la imagen de la aplicación del mismo paquete.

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

Para usar la misma fecha de compilación que en la versión 0.5b-15, define `SOURCE_DATE_EPOCH` como se indica a continuación.

```bash
bash scripts/fetch-bhi260ap.sh
SOURCE_DATE_EPOCH=1797985672 python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

La imagen completa queda en `../jacce-build/jacce-0.5b-15-T-Deck-MAX-full.bin` y la aplicación en `../jacce-build/build/jacce.bin`. Puedes reutilizar la carpeta de dependencias con una carpeta de compilación nueva. El [núcleo del protocolo](protocol/) incluye la biblioteca Xtensa y su código fuente. Para volver a compilarlo con las [herramientas indicadas](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), ejecuta `bash scripts/fetch-core-sources.sh` y luego `bash protocol/build-xtensa-jacce.sh` con las dependencias de Cargo en caché.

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

## Licencia y créditos

**jacce** deriva de [Bothy](https://github.com/Metro-Olografix/bothy), creado por [Michelangelo](https://github.com/michelangelomo). [La historia del proyecto y de su nombre](docs/guide.es.md#de-pescara-a-los-apeninos) recoge las aportaciones de Metro Olografix, Abruzzo Off-Grid, Mark Qvist y Ratspeak.

La [licencia de Reticulum](LICENSE) exige conservar los avisos y excluye el uso en sistemas diseñados para causar daños deliberados a personas y en la creación de conjuntos de datos para entrenar modelos de lenguaje y otros sistemas de IA o aprendizaje automático. Consulta [NOTICE](NOTICE) y las [licencias de los componentes](THIRD_PARTY_NOTICES.md).
