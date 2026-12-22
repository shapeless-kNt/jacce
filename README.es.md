[Italiano](README.md) · [English](README.en.md) · [**Español**](README.es.md) &nbsp; | &nbsp; [Descarga](#descargar-jacceos) · [Configuración USB](#configuración-usb) · [Guía ilustrada](#guía-ilustrada) · [Compilar](#compilación) · [Licencia](#licencia-y-créditos)

![jacceOS 0.5b-14 para T-Deck MAX · shapeless-kNt/jacce](docs/jacceos.svg)

# jacce

[shapeless-kNt/jacce](https://github.com/shapeless-kNt/jacce) · [jacceOS 0.5b-14 · T-Deck MAX](https://github.com/shapeless-kNt/jacce/releases/tag/0.5b-14)

**jacce** es un proyecto independiente basado en [Bothy](https://github.com/Metro-Olografix/bothy) para el **LILYGO T-Deck MAX**. Su sistema operativo, **jacceOS**, permite intercambiar mensajes y notas de voz por Reticulum y LXMF, participar en salas RRC y gestionar SMS con el módem A7682E. Escribe con el teclado físico o en la pantalla táctil de tinta electrónica. Puedes usar la interfaz en español, italiano o inglés.

[![Instala y configura jacce por USB](web/configure-es.svg)](https://shapeless-knt.github.io/jacce/#es)

## Novedades de 0.5b-14

**Almacenamiento USB** ahora se cierra cuando el MAX confirma al ordenador la expulsión de la última unidad. Puedes dejar el cable conectado. El MAX se reinicia en **Solo carga** sin volver a mostrar el selector USB.

La primera vez, el MAX elige **Solo carga** de forma predeterminada tras 10 segundos. Con un cable de datos, elige **Serie** para configurar el MAX o **Almacenamiento** para transferir archivos. Si actualizas solo la aplicación desde la versión 0.5b-13, conservas las preferencias USB guardadas.

<table>
<tr>
<td align="center"><img src="docs/screens/usb-es-choice.png" width="172" alt="Solo carga, Serie y Almacenamiento"><br>Al conectar</td>
<td align="center"><img src="docs/screens/usb-es-settings.png" width="172" alt="Modo predeterminado, espera y acceso a archivos"><br>Configuración USB</td>
</tr>
</table>

También puedes instalar o actualizar el firmware desde el navegador en la [página USB](#configuración-usb). Si solo quieres cambiar ajustes, abre **Configurar** y rellena las secciones que te interesen.

### Historial de SMS y comandos RRC

Abre **Mensajes → SMS** y elige una conversación. El MAX busca los SMS recibidos y enviados en la memoria interna y en la microSD, incluso en las páginas más antiguas. Para los SMS nuevos, recuerda cuáles has leído incluso después de reiniciar. Los antiguos sin estado de lectura aparecen como leídos. Necesitas los archivos originales y sus claves para leerlos. No se pueden recuperar los SMS eliminados o que nunca se guardaron.

En **Mensajes → LoRa → Chat RRC**, abre una sala y elige **Más → Comandos**, o escribe `/help` y pulsa Intro. Elige `/who` para preguntar al hub quién está en la sala.

<table>
<tr>
<td align="center"><img src="docs/screens/commands-es-menu.png" width="172" alt="Menú de comandos de la sala RRC"><br>Comandos de la sala</td>
<td align="center"><img src="docs/screens/commands-es-who.png" width="172" alt="Respuesta del hub a la consulta /who"><br>Respuesta a /who</td>
</tr>
</table>

En **Más → Respuestas del hub** puedes recorrer todas las partes de la respuesta y leer los posibles errores. El hub puede reservar `/who` para los operadores. **Miembros conocidos** muestra a las personas que el MAX ha visto en la sala. Puede que ya hayan salido.

Con el MAX desbloqueado, elige **Toca para ver detalles** en un aviso largo del sistema para leer el texto completo. Los avisos de mensajes abren la conversación.

### Retomar la lectura

En **Mensajes → LoRa** verás por separado cuántos mensajes tienes sin leer en **LXMF directo** y en **Chat RRC**. Abre **Chat RRC** y elige una sala con un número junto al nombre. La marca **Sin leer** señala dónde retomar la lectura.

<table>
<tr>
<td align="center"><img src="docs/screens/ux-es-lora.png" width="172" alt="Menú LoRa con los contadores de LXMF y RRC"><br>Sin leer por servicio</td>
<td align="center"><img src="docs/screens/ux-es-rooms.png" width="172" alt="Lista de salas con mensajes sin leer"><br>Sin leer por sala</td>
<td align="center"><img src="docs/screens/ux-es-room.png" width="172" alt="Historial de la sala con la marca Sin leer"><br>Primer mensaje sin leer</td>
</tr>
</table>

El MAX abre los mensajes guardados en la memoria interna incluso mientras se reconecta. El contador baja a medida que ves los mensajes en la pantalla desbloqueada. Si te saltas una página, sus mensajes siguen pendientes de lectura.

Pulsa **Mensajes anteriores** arriba o **Mensajes posteriores** abajo para cambiar de página. Si aparece **Historial no disponible**, pulsa **Reintentar**. El historial muestra los mensajes que el MAX ha recibido y guardado. Pueden faltar los que se enviaron durante una interrupción.

En **SMS** y **LXMF directo** puedes pasar de página con los mismos controles. Para leer un mensaje LXMF largo, pulsa **Mensaje completo** y después **Parte siguiente** o **Parte anterior**.

## Guía de funciones

**Wi-Fi en la barra de estado.** En Inicio, en la pantalla de bloqueo, en los menús y en las aplicaciones, el icono aparece tachado si el Wi-Fi está apagado y en gris si está encendido sin conexión. Parpadea como el de LTE mientras se conecta. Las barras usan los mismos umbrales que **Ajustes → Conexiones → Wi-Fi**, sin buscar redes de nuevo.

| Barras | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Señal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 o desconocida |

### LTE en los controles rápidos

Toca la barra de estado. Cada toque en el botón LTE pasa al modo siguiente. Para elegir uno directamente, abre **Ajustes → Conexiones → Red móvil → Modo LTE**.

| Botón | Servicios en el MAX |
| --- | --- |
| **LTE off** | Módem apagado. |
| **LTE datos** | Solo datos móviles. Puedes leer los SMS guardados. Las llamadas ordinarias salientes y el envío de SMS quedan desactivados. |
| **LTE voz** | Llamadas y SMS sin datos móviles. |
| **LTE v+d** | Llamadas, SMS y datos. Otro toque vuelve a **LTE off**. |

**Solo datos es un ajuste del dispositivo.** La red aún puede entregar llamadas y mensajes. El MAX silencia las llamadas entrantes sin rechazarlas y guarda los SMS recibidos sin avisar. Las llamadas pueden aparecer como perdidas. Para llamar y enviar SMS, elige **LTE voz** o **LTE v+d**. Los controles de emergencia siguen disponibles. Al volver a activar los datos, el MAX recuerda tu elección entre **Bajo demanda** y **Siempre activo**.

### Gravity y las rutas de Reticulum

Abre **Ajustes → Conexiones → Reticulum → Avanzado → Gravity**. Introduce un número entero de 32 bits con signo para **LoRa**, **TCP por Wi-Fi** y **TCP por LTE**. Pulsa **Guardar**. Los tres valores empiezan en `0`. Déjalos a cero si quieres conservar las preferencias predeterminadas.

En el ejemplo, LoRa tiene el valor `1`, TCP por Wi-Fi `2` y TCP por LTE `-1`. En rutas equivalentes, el MAX prefiere TCP a LoRa cuando usa Wi-Fi y LoRa a TCP cuando usa LTE.

Cuando dos anuncios tienen la misma marca temporal de emisión y la ruta nueva tiene los mismos saltos o menos, un valor de Gravity estrictamente mayor puede dar preferencia a la nueva ruta. Un anuncio más reciente sigue teniendo prioridad. **Prioridad de enlace** determina por separado la conexión IP. Para TCP solo cuenta el enlace activo.

<img src="docs/screens/quick-controls-es.png" width="172" alt="Controles rápidos con voz, SMS y datos"> <img src="docs/screens/gravity-es.png" width="172" alt="Gravity para LoRa y TCP">

### Conectarse al Chat RRC

1. Abre **Mensajes → LoRa → Chat RRC**. Elige un hub anunciado o introduce el destino del servicio RRC de 32 dígitos hexadecimales que te facilite el administrador. Para usar TCP, configura también el host y el puerto en **Conexiones → Reticulum → Reticulum por IP**.
2. Entra en las salas que quieras seguir. Por defecto, el MAX busca el servicio guardado primero por Wi-Fi, después por LTE y por último por LoRa. Respeta las radios habilitadas, la prioridad IP elegida, la desactivación de datos móviles y el silencio de radio.
3. Tras un reinicio o un corte, el MAX intenta restablecer la conexión y vuelve a entrar en las salas guardadas en cuanto es posible. El perfil energético influye en la espera entre intentos. Para entregar mensajes hacen falta una ruta y un servicio accesible.

**Salir** elimina una sala de la recuperación automática. **Desconectar** la suspende para toda la sesión. Una sesión RRC por TCP puede mantener activos los datos LTE con la pantalla bloqueada incluso en modo **Bajo demanda**.

### Ayuda e idiomas

Elige español, italiano o inglés en **Ajustes → Idioma**. Toca **?** en la pantalla o **Ayuda** en los menús de selección. Las opciones de uso menos frecuente están en **Avanzado**. El [configurador USB](https://shapeless-knt.github.io/jacce/#es) también ofrece los tres idiomas.

### Conectividad y autonomía

**Inicio y recuperación de la red.** Si el MAX se reinicia con el módem encendido, busca un canal de comandos CMUX ya abierto antes de usar la tecla de encendido del módem. Después de una llamada o de recuperar el módem, una solicitud de datos pendiente puede reanudarse en cuanto quede libre la línea. El firmware nunca vuelve a marcar el número.

**Datos LTE.** Si el módem rechaza repetidamente la negociación de IPv4 con un perfil de doble pila, el MAX puede pasar a IPv4 en el mismo APN de Internet. Antes comprueba la SIM, el registro IMS y las operaciones en curso. El cambio reinicia brevemente la radio y puede interrumpir el servicio. El perfil IMS se mantiene intacto.

**El módem sigue a la escucha con la pantalla bloqueada.** Si el módem está encendido, todos los perfiles energéticos mantienen la UART interna del módem activa. En los modos **LTE voz** y **LTE v+d** puedes recibir llamadas y SMS. Cuando el módem está inactivo, el MAX programa una comprobación adicional de llamadas cada 3 segundos. Tras una sesión LTE vuelve a comprobar las llamadas y los mensajes y puede cerrar el canal de datos sin cerrar el de comandos. La disponibilidad del servicio y de VoLTE depende de la cobertura, la SIM, el operador y el módem.

En **Ajustes → Gestión de energía → Perfil energético**, elige **Ahorro máximo** para reducir las comprobaciones opcionales y la actividad en segundo plano conservando las radios seleccionadas. En reposo, la CPU puede bajar a 40 MHz si los periféricos lo permiten. **Equilibrado** es el perfil predeterminado. **Rendimiento** da prioridad a la rapidez de respuesta.

Selecciona **LTE datos** o **LTE v+d** para acceder a **Gestión de energía → Actividad en segundo plano → Datos móviles**. Elige **Bajo demanda** para conectarte cuando lo necesites. **Siempre activo** consume más batería. Si solo necesitas llamadas y SMS, elige **LTE voz** en los controles rápidos. En **Gestión de energía → Avanzado** puedes consultar la corriente y la carga restante. El registro de la microSD permite [comparar el consumo en tu MAX](docs/energy.md) (en italiano). La autonomía real depende de la red y las aplicaciones.

En **Herramientas → Podómetro**, toca **Detener conteo** para conservar el total actual. Para apagar el sensor por completo, desactiva también la activación por movimiento y la detección de caídas en **Avanzado**. Así también se desactivan las alertas automáticas de caídas.

<img src="docs/screens/energy-es.png" width="172" alt="Gestión de energía"> <img src="docs/screens/energy-profiles-es.png" width="172" alt="Perfil energético"> <img src="docs/screens/steps-stopped-es.png" width="172" alt="Podómetro detenido"> <img src="docs/screens/energy-help-es.png" width="172" alt="Ayuda">

### Herramientas y radio por Internet

- **PING** envía cinco solicitudes ICMP a un equipo. Muestra las respuestas, la pérdida de paquetes y los tiempos mínimo, medio y máximo de ida y vuelta.
- **TRACEROUTE** sigue la ruta hasta un destino IPv4. Muestra la dirección y el tiempo de respuesta de cada router que conteste, hasta un máximo de 30 saltos.
- **Radio por Internet** y el reproductor MP3 comparten búferes en la PSRAM. El espacio de trabajo del decodificador se reserva al arrancar.

Abre **Herramientas** y pulsa **P** para PING o **T** para TRACEROUTE. Ambas aplicaciones usan la conexión Wi-Fi o LTE activa.

<table>
<tr>
<td align="center"><img src="docs/screens/tools.png" width="172" alt="Herramientas"><br>Herramientas</td>
<td align="center"><img src="docs/screens/ping.png" width="172" alt="PING"><br>PING</td>
<td align="center"><img src="docs/screens/traceroute.png" width="172" alt="TRACEROUTE"><br>TRACEROUTE</td>
<td align="center"><img src="docs/screens/stream-icy.png" width="172" alt="Radio por Internet"><br>Radio por Internet</td>
</tr>
</table>

### Notificaciones y conectividad

<table>
<tr>
<td align="center"><img src="docs/screens/lock-clear-es.png" width="172" alt="Pantalla de bloqueo"><br>Pantalla de bloqueo</td>
<td align="center"><img src="docs/screens/lock-message-es.png" width="172" alt="Notificación"><br>Notificación</td>
<td align="center"><img src="docs/screens/lock-pin-es.png" width="172" alt="Desbloquear"><br>Desbloquear</td>
<td align="center"><img src="docs/screens/lock-opened-es.png" width="172" alt="Mensaje"><br>Mensaje</td>
</tr>
</table>

- **Notificaciones en la pantalla de bloqueo.** El fondo queda despejado hasta que llega un aviso. Toca una tarjeta e introduce el PIN para abrir el mensaje. En **Ajustes → Alertas y SOS → Notificaciones → Inicio y bloqueo** puedes ocultar los avisos, mostrar solo el número de mensajes o incluir una vista previa del texto.
- **Red móvil.** Las barras indican la intensidad de la señal y el distintivo identifica la red actual. El MAX distingue entre búsqueda de red, ausencia de señal y módem apagado. Consulta el [perfil del A7682E](docs/T-Deck-MAX.md).
- **SMS y datos.** Los SMS admiten tildes y mensajes de varias partes. Elige el [perfil de Internet de la SIM](docs/apn-directory.md), controla el consumo y [comparte la conexión LTE por USB](docs/USB-LTE.md).
- **Configuración USB.** Elige Serie en el MAX desbloqueado, selecciona el puerto en el navegador, rellena los campos y envía la configuración cuando el MAX esté listo. Revisa los cambios en el dispositivo antes de guardarlos.

## Descargar jacceOS

Descarga el [archivo de la rama principal](https://github.com/shapeless-kNt/jacce/archive/refs/heads/main.zip) para obtener el firmware, las herramientas y el código fuente. Para otros modelos, consulta las [versiones anteriores](https://github.com/shapeless-kNt/jacce/releases).

> [!IMPORTANT]
> Usa estas imágenes solo en un **LILYGO T-Deck MAX con SIMCom A7682E**, ESP32-S3, 16 MiB de memoria flash y 8 MiB de PSRAM. Comprueba el [modelo y la asignación de pines](src/boards/tdeckmax/config/BoardConfig.h). Deja la batería conectada cuando alimentes el módem por USB. El servicio de voz depende de la SIM, la red y el perfil del operador. Ten a mano un teléfono para emergencias.

| Archivo | Dirección | Uso |
| --- | --- | --- |
| [Firmware completo](release/jacce-0.5b-14-T-Deck-MAX-full.bin) | `0x0` | Primera instalación. **Sobrescribe la configuración NVS** y la aplicación. |
| [Aplicación](release/jacce-0.5b-14-T-Deck-MAX-app.bin) | `0x10000` | Actualización con un cargador de arranque compatible, [las mismas particiones](partitions/jacce-16mb.csv) y `app0` como partición activa. |
| [SHA-256](release/SHA256SUMS) · [Bibliotecas LGPL](release/jacce-0.5b-14-library-sources.tar.xz) | Ordenador | Verificación de los archivos y código fuente de las bibliotecas. |

### Actualizar por USB

Desde la **0.5b-7**, **0.5b-8**, **0.5b-9**, **0.5b-10**, **0.5b-11**, **0.5b-12** o **0.5b-13** puedes actualizar solo la aplicación por USB. Usa el script y la imagen de la aplicación del mismo paquete **0.5b-14** para conservar los ajustes y el historial de RRC en la memoria interna.

Descomprime el archivo, guarda una copia de los datos de la microSD, cierra el monitor serie y conecta un solo MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**. Abre PowerShell en la carpeta del proyecto y sustituye `COM5` por tu puerto.

```powershell
py -m pip install esptool==5.7.0
py .\scripts\update-app.py --port COM5 --write
```

El [actualizador](scripts/update-app.py) comprueba el chip, las particiones, la versión y la partición activa. Guarda una copia privada en `%USERPROFILE%\jacce-backups` y escribe solo la aplicación. Omite `--write` para limitarte a comprobar el dispositivo y hacer una copia de seguridad. Si es la primera instalación, copia la memoria flash antes de usar la imagen completa. El [mantenimiento del módem](docs/baseband-cli.md) se realiza por separado.

## Configuración USB

[![Instala y configura jacce por USB](web/configure-es.svg)](https://shapeless-knt.github.io/jacce/#es)

### Elegir el modo USB

El MAX muestra el selector cuando detecta alimentación en el puerto USB, incluso al conectar un cargador de pared. Puedes dejar el MAX bloqueado para cargarlo. Para transferir datos, usa un ordenador de confianza y un cable de datos.

En **Ajustes → Dispositivo y teclas → Configuración USB** puedes ajustar el comportamiento del MAX al conectarlo. Usa **Elegir modo USB** para volver a abrir el selector.

- En **Modo predeterminado**, lee el aviso de seguridad y confirma si quieres que el MAX active **Serie** o **Almacenamiento** por defecto. Con el MAX desbloqueado, el ordenador podría acceder automáticamente al puerto o a los archivos al terminar la cuenta atrás.
- **Espera USB** tiene un valor inicial de 10 segundos. Elige entre 1 y 120 segundos o indica **0** para mantener abierto el selector sin cuenta atrás ni selección automática.
- En **Acceso a archivos** puedes exigir el código de desbloqueo o una contraseña USB independiente para **Almacenamiento**, o desactivar esta comprobación adicional. Si la activas, se aplica incluso al terminar la cuenta atrás. Para cambiar la protección necesitas el código de desbloqueo. Usa de 6 a 64 caracteres ASCII imprimibles para la contraseña independiente, con al menos dos caracteres distintos y sin espacios al principio ni al final. El control de acceso USB no cifra los archivos.

**Si el MAX está bloqueado, tanto Serie como Almacenamiento requieren que lo desbloquees con el PIN, incluso al terminar la cuenta atrás.** Al volver a bloquear el MAX se cierran el puerto serie USB y la sesión de configuración del navegador. La [conexión LTE compartida](docs/USB-LTE.md) y el [mantenimiento del módem](docs/baseband-cli.md) se activan por separado en el MAX desbloqueado.

El cargador de arranque de la ROM del ESP32-S3 funciona independientemente de jacceOS. Al reiniciar, el ordenador puede detectar brevemente un puerto USB. Para iniciar el cargador de arranque, mantén pulsado **BOOT**, pulsa y suelta **RESET** y suelta **BOOT**.

### Instalar o actualizar desde el navegador

1. En un ordenador de confianza, abre la [página USB](https://shapeless-knt.github.io/jacce/#es) con un navegador compatible con Web Serial. Pulsa **Instalar o actualizar**. Comprueba en la propia placa que sea un **T-Deck MAX con módem A7682E**. La conexión USB identifica el chip. Confirma el modelo y elige la operación.
   - **Actualización de la aplicación** conserva los ajustes, las claves y los archivos. Requiere una aplicación jacceOS reconocida y la partición `app0` activa y estable.
   - **Instalación completa** borra los 16 MiB de memoria flash interna, incluso si jacceOS ya está instalado. Sin las claves podrías perder el acceso a los archivos cifrados de la microSD. Si la memoria flash está vacía o contiene otro firmware, es la única opción disponible.
2. Mantén la batería conectada. Guarda aparte los datos de la microSD, cierra los monitores serie y conecta el MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**. Pulsa **Conectar y comprobar** y selecciona el puerto USB Serial/JTAG del ESP32. La comprobación reinicia el MAX e interrumpe temporalmente las llamadas y los mensajes.
3. Antes de escribir, pulsa **Guardar y verificar copia**. La copia privada de los 16 MiB de memoria flash puede contener claves y contraseñas. Si el navegador descarga el archivo, vuelve a seleccionarlo cuando se te pida para verificarlo en el ordenador.
4. Revisa la operación elegida. Para actualizar, pulsa **Actualizar solo la aplicación**. La instalación completa requiere dos confirmaciones. Pulsa **Lo entiendo, continuar**, escribe `MAX` y pulsa **Borrar toda la memoria flash e instalar** solo si quieres eliminar todos los datos internos.
5. Mantén el cable conectado hasta terminar la verificación. La página comprueba la huella SHA-256 antes de la escritura y vuelve a leer los datos escritos. Si falla la verificación, detente y lee el motivo. Tras el reinicio, comprueba la versión en **Ajustes → Acerca de** y elige **Serie** para configurar el MAX.

### Configurar el MAX desde el navegador

1. Elige **Configurar**. Rellena solo las secciones que quieras cambiar, incluso antes de conectar el dispositivo. **Comprobar ajustes** revisa el formato en el ordenador. El navegador no lee los ajustes guardados en el MAX. Usa la versión 0.5b-14 para acceder a todos los campos.
2. Puedes añadir una red Wi-Fi por envío y configurar los servicios LTE, el perfil de energía, los sensores, la pantalla, las teclas y los avisos. En **Reticulum y chat RRC** indica el host y el puerto TCP, los datos IFAC si hacen falta y el destino RRC de 32 dígitos hexadecimales. **Eliminar** borra el IFAC solo de la interfaz elegida. En **LoRa** encontrarás los ajustes de radio y su propio IFAC.
3. Desbloquea el MAX y elige **Serie**. Pulsa **Conectar T-Deck MAX** en el navegador y selecciona el puerto. En el MAX, abre **Ajustes → Dispositivo y teclas → Configuración USB → Iniciar → Sí**.
4. Cuando el MAX esté listo, pulsa **Enviar configuración**. Revisa los cambios en el dispositivo y toca **Aplicar** antes de que transcurran dos minutos desde que pulsaste **Iniciar**. Pulsa **Cancelar** para descartarlos. Los ajustes se transfieren por cable con `JACCE-CONFIG/1`. Gestiona el PIN, el acceso a las unidades, la antena y la activación de avisos de caídas en el MAX.

### Transferir archivos por USB

> [!WARNING]
> **El modo Almacenamiento reinicia el MAX y suspende la telefonía y las aplicaciones.** Puedes perder llamadas durante las transferencias.

Desbloquea el MAX, elige **Almacenamiento** e introduce la contraseña si se solicita. Tras el reinicio, el ordenador detecta las unidades disponibles mediante USB Mass Storage. Puedes copiar, crear, renombrar y eliminar archivos y carpetas desde el gestor de archivos del ordenador.

Sin tarjeta, el ordenador solo ve **jacce Internal**. Si el MAX reconoce la tarjeta, también aparece **jacce microSD**. El ordenador puede mostrar las etiquetas de los volúmenes en lugar de los nombres USB. El MAX conserva las etiquetas FAT existentes. Para cambiar de tarjeta, vuelve primero a **Solo carga**. Sustituye la microSD con el cable desconectado, vuelve a conectar el MAX y elige **Almacenamiento** de nuevo.

| Unidad | Contenido |
| --- | --- |
| **jacce Internal** | Volumen FAT12 persistente para archivos personales. Puede estar vacío aunque ya tengas mensajes en el MAX. Los ajustes, las claves y las bases de datos privadas se guardan por separado. El MAX necesita al menos 2,125 MiB libres para crear el volumen la primera vez. Su capacidad varía entre 0,5 y 4 MiB según el espacio disponible. Tras el reinicio abre **Archivos → Unidad → Interna**. |
| **jacce microSD** | La tarjeta completa, incluidos los archivos de las aplicaciones. Insértala antes de conectar el cable y usa un formato compatible con el MAX y el ordenador. El MAX conserva el formato y la etiqueta originales. Si el ordenador propone formatear la tarjeta, cancela y comprueba la tarjeta. |

**Para terminar la transferencia**, espera a que finalice la escritura y expulsa de forma segura **todas** las unidades del MAX desde el ordenador. Si hay dos unidades, puedes expulsar una y seguir usando la otra. Cuando el MAX confirma al ordenador la expulsión de la última unidad, se reinicia en **Solo carga**. Puedes dejar el cable conectado. El selector USB permanece cerrado durante esta conexión aunque hayas elegido **Almacenamiento** como opción predeterminada. Para volver a abrirlo, ve a **Configuración USB → Elegir modo USB**.

Algunos ordenadores completan la expulsión sin enviar el comando al MAX. Si la pantalla de **Almacenamiento** sigue abierta, desconecta el USB **solo cuando** el ordenador confirme que puedes retirar todas las unidades con seguridad.

El búfer USB es de 4 KiB. El MAX agrupa sectores consecutivos y completa las escrituras antes de confirmarlas al ordenador. La velocidad depende del soporte y del tipo de transferencia.

[Detalles de almacenamiento](docs/T-Deck-MAX.md#file-e-modalità-usb).

## Guía ilustrada

Abre una sección para ver los controles y las pantallas a su resolución original. El simulador usa datos de ejemplo. La mayoría de las capturas muestran la interfaz italiana.

<details open>
<summary><strong>01 · Primer desbloqueo, Inicio y teclados</strong></summary>

<table>
<tr>
<td width="62%"><strong>Inicio de jacceOS</strong><br>Enciende el T-Deck MAX y espera a que aparezca la pantalla de bloqueo. La primera vez deberás crear un código personal. Lo necesitarás para llegar a Inicio después de cada reinicio.</td>
<td align="center"><img src="docs/screens/boot.png" width="138" alt="Inicio de jacceOS"></td>
</tr>
<tr>
<td width="62%"><strong>Crear un código</strong><br>Elige un PIN de seis cifras o una contraseña de 6 a 64 caracteres ASCII imprimibles. Debe contener al menos dos caracteres distintos y no puede empezar ni terminar con un espacio. No hay PIN de fábrica.</td>
<td align="center"><img src="docs/screens/enroll.png" width="138" alt="Crear un código"></td>
</tr>
<tr>
<td width="62%"><strong>Pantalla de bloqueo</strong><br>Consulta la hora, la fecha, la batería y el estado de las radios. Pulsa <code>Desbloquear</code> para introducir el código o <code>Reposo</code> para dejar en pantalla solo el fondo y la indicación para volver a activarla.</td>
<td align="center"><img src="docs/screens/lockscreen.png" width="138" alt="Pantalla de bloqueo"></td>
</tr>
<tr>
<td width="62%"><strong>De la notificación al chat</strong><br>Si eliges ver solo el número de avisos, se ocultan el nombre y el mensaje. La vista previa muestra una línea del SMS o del mensaje LXMF. Toca la tarjeta e introduce el PIN para abrirlo.</td>
<td align="center"><img src="docs/screens/lock-count-es.png" width="122" alt="Solo cantidades"> <img src="docs/screens/lock-lxmf-es.png" width="122" alt="Vista previa de LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Desbloqueo</strong><br>El botón inferior alterna entre el teclado numérico y el completo. También puedes usar las teclas físicas. El control de emergencia está disponible con la pantalla bloqueada.</td>
<td align="center"><img src="docs/screens/unlock-keyboard.png" width="122" alt="Contraseña"> <img src="docs/screens/unlock.png" width="122" alt="Teclado para el PIN"></td>
</tr>
<tr>
<td width="62%"><strong>Comprobación del código</strong><br>El primer desbloqueo tras reiniciar puede tardar unos segundos. Cada intento fallido aumenta la espera hasta un máximo de cinco minutos. El contador de fallos se conserva al reiniciar.</td>
<td align="center"><img src="docs/screens/unlock-check.png" width="138" alt="Comprobación del código"></td>
</tr>
<tr>
<td width="62%"><strong>Inicio y accesos rápidos</strong><br>Toca un icono o pulsa la letra que aparece en el recuadro. Usa <code>M</code> para Mensajes, <code>U</code> para Utilidades y <code>S</code> para Ajustes. La flecha superior izquierda vuelve al nivel anterior.</td>
<td align="center"><img src="docs/screens/home.png" width="138" alt="Inicio y accesos rápidos"></td>
</tr>
<tr>
<td width="62%"><strong>Controles rápidos</strong><br>Toca la barra de estado para gestionar LTE, Wi-Fi, LoRa, GNSS, Bluetooth, sonido y luces. Cada toque en LTE cambia de modo. El icono SD indica el estado de la tarjeta. Ajusta la reproducción entre 0 y 100 % y la luz frontal entre 0 y 3. Las llamadas tienen su propio volumen.</td>
<td align="center"><img src="docs/screens/quick-controls-es.png" width="138" alt="Controles rápidos"></td>
</tr>
<tr>
<td width="62%"><strong>Invertir la pantalla</strong><br>Pulsa <code>Invertir</code> para intercambiar el blanco y el negro en la pantalla de tinta electrónica. El cambio también afecta al arranque, al teclado del PIN y a los juegos.</td>
<td align="center"><img src="docs/screens/inverted.png" width="138" alt="Invertir la pantalla"></td>
</tr>
<tr>
<td width="62%"><strong>Teclado físico y táctil</strong><br>El teclado en pantalla mantiene visible el campo activo. En el físico, usa <code>Shift</code> para las mayúsculas y <code>SYM</code> o <code>Alt</code> para los símbolos impresos. Puedes pulsar la tecla una vez o mantenerla presionada. Con <code>SYM + MIC</code> escribes un cero.</td>
<td align="center"><img src="docs/screens/keyboard.png" width="122" alt="Teclado táctil"> <img src="docs/screens/keyboard-shift.png" width="122" alt="Mayúsculas"></td>
</tr>
<tr>
<td width="62%"><strong>Números, puntuación y símbolos</strong><br>Pulsa <code>123</code> para ver cifras y signos de puntuación. Las páginas de símbolos incluyen corchetes, monedas y fracciones. Las flechas desplazan el cursor sin cerrar el teclado.</td>
<td align="center"><img src="docs/screens/keyboard-numbers.png" width="92" alt="Cifras y signos"> <img src="docs/screens/keyboard-symbols.png" width="92" alt="Símbolos"> <img src="docs/screens/keyboard-more.png" width="92" alt="Más símbolos"></td>
</tr>
<tr>
<td width="62%"><strong>Letras acentuadas</strong><br>Las páginas de acentos también incluyen mayúsculas. Cuando acabes de escribir, oculta el teclado para revisar el formulario antes de guardarlo.</td>
<td align="center"><img src="docs/screens/keyboard-accents.png" width="122" alt="Acentos"> <img src="docs/screens/keyboard-capitals.png" width="122" alt="Mayúsculas acentuadas"></td>
</tr>
</table>

</details>

<details>
<summary><strong>02 · Teléfono, contactos y SMS</strong></summary>

<table>
<tr>
<td width="62%"><strong>Llamadas con altavoz</strong><br>Introduce el número con el prefijo internacional y pulsa <code>Llamar</code>. Para las llamadas ordinarias, elige <code>LTE voz</code> o <code>LTE v+d</code>. Necesitas una SIM compatible y estar registrado en la red del operador.</td>
<td align="center"><img src="docs/screens/phone.png" width="138" alt="Llamadas con altavoz"></td>
</tr>
<tr>
<td width="62%"><strong>Llamadas recientes</strong><br>Abre <code>Recientes</code> para ver llamadas entrantes, salientes y perdidas. Cada entrada indica la hora o el día y la duración, cuando está disponible. Tócala para recuperar el número en el teclado de marcación.</td>
<td align="center"><img src="docs/screens/recent-calls.png" width="138" alt="Llamadas recientes"></td>
</tr>
<tr>
<td width="62%"><strong>Responder y usar el buzón</strong><br>Si el número está guardado, aparece el nombre del contacto. Puedes contestar, rechazar o elegir el buzón de voz. Esta última opción rechaza la llamada y depende del desvío por línea ocupada de tu operador.</td>
<td align="center"><img src="docs/screens/incoming-call.png" width="138" alt="Responder y usar el buzón"></td>
</tr>
<tr>
<td width="62%"><strong>Durante una llamada</strong><br>Comprueba el contacto o número y el tiempo transcurrido. Puedes silenciar el micrófono, ajustar el volumen del altavoz y colgar.</td>
<td align="center"><img src="docs/screens/active-call.png" width="138" alt="Durante una llamada"></td>
</tr>
<tr>
<td width="62%"><strong>Tonos DTMF</strong><br>Durante la llamada, pulsa <code>Teclas</code> para responder a un menú de voz. El teclado envía los tonos de los números, el asterisco y la almohadilla. Ocúltalo para volver a los controles de llamada.</td>
<td align="center"><img src="docs/screens/dtmf.png" width="138" alt="Tonos DTMF"></td>
</tr>
<tr>
<td width="62%"><strong>Agenda compartida</strong><br>Pulsa <code>Añadir</code> e introduce el nombre y al menos un dato de contacto. Puedes guardar un teléfono, una dirección LXMF de 32 dígitos hexadecimales o ambos en la misma ficha.</td>
<td align="center"><img src="docs/screens/contacts.png" width="122" alt="Agenda"> <img src="docs/screens/new-contact.png" width="122" alt="Añadir un contacto"></td>
</tr>
<tr>
<td width="62%"><strong>Ficha del contacto</strong><br>Los botones junto a cada dirección permiten llamar, enviar un SMS o abrir una conversación LXMF. Pulsa <code>Editar</code> para corregir el nombre, el teléfono o el destino de la red de malla.</td>
<td align="center"><img src="docs/screens/contact.png" width="138" alt="Ficha del contacto"></td>
</tr>
<tr>
<td width="62%"><strong>Elegir el canal</strong><br>En Mensajes, <code>X</code> abre los SMS y <code>R</code> abre el menú LoRa con LXMF y RRC. Para dispositivos cercanos tienes Chat BT y ESP-NOW. Los requisitos y la confirmación de entrega dependen del canal.</td>
<td align="center"><img src="docs/screens/messaging.png" width="138" alt="Elegir el canal"></td>
</tr>
<tr>
<td width="62%"><strong>Escribir un SMS</strong><br>Elige una conversación para continuar desde el último mensaje o pulsa <code>Nuevo</code>. Escribe el teléfono o elige un contacto. Tu operador puede leer los SMS ordinarios.</td>
<td align="center"><img src="docs/screens/sms.png" width="122" alt="Bandeja de SMS"> <img src="docs/screens/sms-new.png" width="122" alt="Nuevo SMS"></td>
</tr>
<tr>
<td width="62%"><strong>Longitud y coste de los SMS</strong><br>El contador tiene en cuenta la codificación GSM-7 o UCS-2. Algunos caracteres reducen la capacidad de cada segmento. jacceOS pide confirmación antes de enviar un SMS dividido y admite hasta ocho segmentos por envío.</td>
<td align="center"><img src="docs/screens/sms-thread.png" width="138" alt="Longitud y coste de los SMS"></td>
</tr>
<tr>
<td width="62%"><strong>Del mensaje a la agenda</strong><br>Abre la información del remitente para comprobar el número. Puedes llamar, abrir su ficha o guardarlo como contacto nuevo.</td>
<td align="center"><img src="docs/screens/sms-info.png" width="122" alt="Datos del remitente"> <img src="docs/screens/sms-add.png" width="122" alt="Guardar remitente"></td>
</tr>
</table>

</details>

<details>
<summary><strong>03 · Mensajes privados y nodo LXMF</strong></summary>

<table>
<tr>
<td width="62%"><strong>Mensajes → LoRa</strong><br>Desde aquí accedes a mensajes directos, salas RRC y al panel del nodo. Reticulum funciona por LoRa sin SIM ni Internet o con una conexión IP configurada. Hace falta una ruta hasta el destino.</td>
<td align="center"><img src="docs/screens/lora-messages.png" width="138" alt="Mensajes → LoRa"></td>
</tr>
<tr>
<td width="62%"><strong>Nombre LXMF</strong><br>Escribe el nombre que figurará en tus anuncios LXMF o deja el campo vacío para usar el del dispositivo. Comprueba la dirección completa del contacto por un medio de confianza.</td>
<td align="center"><img src="docs/screens/lxmf-name.png" width="138" alt="Nombre LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Mensajes directos LXMF</strong><br>Cada conversación muestra el remitente, la hora, una vista previa y los mensajes sin leer. Pulsa <code>Anunciar</code> para publicar tu destino por las interfaces activas. En <code>Nodo</code> puedes consultar la red.</td>
<td align="center"><img src="docs/screens/lxmf.png" width="138" alt="Mensajes directos LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Elegir destinatario</strong><br>Pulsa <code>Nuevo</code> para ver tus contactos y los nodos detectados. Las direcciones abreviadas distinguen nombres iguales. Los saltos indican cuántos enlaces recorre la ruta.</td>
<td align="center"><img src="docs/screens/lxmf-new.png" width="122" alt="Nuevo mensaje LXMF"> <img src="docs/screens/lxmf-heard.png" width="122" alt="Destinos detectados"></td>
</tr>
<tr>
<td width="62%"><strong>Conversación y entrega</strong><br>Escribe y pulsa la flecha para enviar. Cada burbuja muestra la hora y los datos disponibles sobre transporte o entrega. Si se pierde la conexión, los mensajes en cola esperan a que haya una ruta.</td>
<td align="center"><img src="docs/screens/lxmf-thread.png" width="138" alt="Conversación y entrega"></td>
</tr>
<tr>
<td width="62%"><strong>Notas de voz LXMF</strong><br>Con el icono de audio junto al texto o la tecla <code>MIC</code> puedes grabar hasta 15 segundos. jacceOS comprime el audio con Codec2. Envía o descarta la grabación. Toca una nota recibida para escucharla. Cada nota viaja como mensaje.</td>
<td align="center"><img src="docs/screens/keyboard-chat.png" width="122" alt="Botón de grabación"> <img src="docs/screens/lxmf-voice.png" width="122" alt="Nota lista para enviar"></td>
</tr>
<tr>
<td width="62%"><strong>Dirección y privacidad</strong><br>Consulta la dirección LXMF completa en la ficha y guárdala en Contactos. Reticulum cifra el contenido de extremo a extremo. Un nodo de propagación disponible puede conservar el mensaje cifrado si el destinatario está desconectado.</td>
<td align="center"><img src="docs/screens/lxmf-info.png" width="122" alt="Datos del destino LXMF"> <img src="docs/screens/lxmf-add.png" width="122" alt="Guardar contacto de la malla"></td>
</tr>
<tr>
<td width="62%"><strong>Panel del nodo</strong><br>Consulta el último anuncio, las interfaces y la sincronización con el nodo de propagación. Puedes anunciarte, solicitar una sincronización y consultar el número de nodos detectados y rutas conocidas.</td>
<td align="center"><img src="docs/screens/lxmf-node.png" width="138" alt="Panel del nodo"></td>
</tr>
<tr>
<td width="62%"><strong>Nodos detectados</strong><br>Consulta la antigüedad y los saltos de cada anuncio. Si hay datos, verás la potencia recibida en dBm y la relación señal-ruido. PN identifica un nodo de propagación. Toca un destino para inspeccionarlo o guardarlo.</td>
<td align="center"><img src="docs/screens/lxmf-peers.png" width="138" alt="Nodos detectados"></td>
</tr>
<tr>
<td width="62%"><strong>Interfaces de red</strong><br>Comprueba la frecuencia, el ancho de banda y el estado de la radio. Revisa Wi-Fi, LTE y el nodo TCP para saber si Reticulum dispone también de una ruta IP.</td>
<td align="center"><img src="docs/screens/interfaces.png" width="138" alt="Interfaces de red"></td>
</tr>
</table>

</details>

<details>
<summary><strong>04 · Salas RRC y chat de proximidad</strong></summary>

<table>
<tr>
<td width="62%"><strong>Buscar un hub RRC</strong><br>Elige un hub anunciado en la malla. La lista muestra el transporte, los saltos y los hubs guardados. Toca uno para conectarte, guardarlo u olvidarlo.</td>
<td align="center"><img src="docs/screens/rrc-usb.png" width="138" alt="Buscar un hub RRC"></td>
</tr>
<tr>
<td width="62%"><strong>Conectar por dirección</strong><br>Si el hub no aparece, pide a su responsable el destino del servicio RRC de 32 dígitos hexadecimales. El host y el puerto de transporte TCP se configuran aparte en Reticulum por IP.</td>
<td align="center"><img src="docs/screens/rrc-usb-address.png" width="138" alt="Conectar por dirección"></td>
</tr>
<tr>
<td width="62%"><strong>Alias y conexión</strong><br>Elige el nombre que verán los demás en la sala. El panel del hub permite cambiar de destino o desconectarte. Si te desconectas, sales de todas las salas hasta que vuelvas a conectar.</td>
<td align="center"><img src="docs/screens/rrc-hub.png" width="122" alt="Elegir hub"> <img src="docs/screens/rrc-nickname.png" width="122" alt="Alias RRC"></td>
</tr>
<tr>
<td width="62%"><strong>Directorio de salas</strong><br>Tras conectarte, actualiza la lista de todas las salas para consultar el directorio del hub. Tus salas muestran las conversaciones y el número de mensajes sin leer. Los participantes y quien gestiona el hub pueden leer lo que publicas.</td>
<td align="center"><img src="docs/screens/rrc-rooms.png" width="122" alt="Directorio"> <img src="docs/screens/rrc-connected.png" width="122" alt="Hub RRC conectado"></td>
</tr>
<tr>
<td width="62%"><strong>Entrar, escribir y salir</strong><br>Puedes entrar por nombre sin consultar el directorio. Si el nombre es nuevo, el hub podría crear una sala. Respeta el límite de bytes. Salir conserva el historial local. Si lo borras, las copias de los demás permanecen intactas.</td>
<td align="center"><img src="docs/screens/rrc-join.png" width="122" alt="Entrar por nombre"> <img src="docs/screens/rrc-chat.png" width="122" alt="Conversación en la sala #hut"></td>
</tr>
<tr>
<td width="62%"><strong>Bluetooth de bajo consumo</strong><br>En Conexiones encontrarás el interruptor BLE y un acceso a Chat BT. La radio permite intercambiar datos. El MAX no admite auriculares ni micrófonos Bluetooth.</td>
<td align="center"><img src="docs/screens/bluetooth.png" width="138" alt="Bluetooth de bajo consumo"></td>
</tr>
<tr>
<td width="62%"><strong>Chat BT experimental</strong><br>Elige un nombre, busca dispositivos cercanos y compara los códigos de seis cifras. Acepta el emparejamiento solo si coinciden. Al salir o bloquear el MAX se cierra la sesión.</td>
<td align="center"><img src="docs/screens/bluetooth-chat.png" width="122" alt="Buscar dispositivos"> <img src="docs/screens/bluetooth-name.png" width="122" alt="Nombre Bluetooth"></td>
</tr>
<tr>
<td width="62%"><strong>Emparejar y enviar archivos</strong><br>El simulador muestra el emparejamiento, el chat y la selección de archivos. El protocolo conecta dos equipos y admite mensajes de hasta 120 bytes según el enlace y archivos de hasta 4 KiB. La tarjeta usa <code>/jacce/bt-outbox/</code> para envíos y <code>/jacce/bt-inbox/</code> para archivos aceptados.</td>
<td align="center"><img src="docs/screens/bluetooth-pair.png" width="92" alt="Código de emparejamiento"> <img src="docs/screens/bluetooth-conversation.png" width="92" alt="Chat simulado"> <img src="docs/screens/bluetooth-files.png" width="92" alt="Selector de archivos"></td>
</tr>
<tr>
<td width="62%"><strong>Entrar en ESP-NOW</strong><br>Activa el Wi-Fi en equipos compatibles que usen el mismo canal de radio. Elige un nombre e introduce la misma clave aleatoria de 128 bits en los dos equipos con 32 dígitos hexadecimales. La sala funciona sin Internet.</td>
<td align="center"><img src="docs/screens/esp-now.png" width="92" alt="Activar Wi-Fi"> <img src="docs/screens/esp-now-name.png" width="92" alt="Nombre en ESP-NOW"> <img src="docs/screens/esp-now-key.png" width="92" alt="Clave de la sala"></td>
</tr>
<tr>
<td width="62%"><strong>Sala ESP-NOW</strong><br>Los mensajes admiten hasta 160 bytes. Cualquiera que conozca la clave puede escribir con cualquier nombre. Se guardan en memoria hasta 12 líneas y se borran al salir. No hay reenvío entre nodos ni acuse de recibo.</td>
<td align="center"><img src="docs/screens/esp-now-chat.png" width="138" alt="Sala ESP-NOW"></td>
</tr>
</table>

</details>

<details>
<summary><strong>05 · Utilidades, alarmas y agenda</strong></summary>

<table>
<tr>
<td width="62%"><strong>Utilidades</strong><br>Pulsa <code>U</code> en Inicio para abrir la calculadora, la agenda, las notas, los mapas, el lector de noticias y las alarmas. Aquí también funcionan las letras junto a los iconos.</td>
<td align="center"><img src="docs/screens/utilities.png" width="138" alt="Utilidades"></td>
</tr>
<tr>
<td width="62%"><strong>Ocho alarmas independientes</strong><br>Antes de guardar una alarma, comprueba la fecha, la hora local y la zona horaria. Ajusta hora y minuto, elige una vez o a diario y selecciona una melodía. Toca una alarma guardada para modificarla, desactivarla o borrarla.</td>
<td align="center"><img src="docs/screens/alarms.png" width="122" alt="Lista de alarmas"> <img src="docs/screens/alarm.png" width="122" alt="Configurar alarma"></td>
</tr>
<tr>
<td width="62%"><strong>Sonido de alarma desde microSD</strong><br>En <code>Tono</code>, usa <code>Archivo de audio</code> para elegir un MP3 o WAV PCM compatible. Si falta la tarjeta o falla la reproducción, sonará la melodía interna elegida.</td>
<td align="center"><img src="docs/screens/alarm-file.png" width="92" alt="Sin tarjeta"> <img src="docs/screens/alarm-audio.png" width="92" alt="Elegir sonido"> <img src="docs/screens/alarm-custom.png" width="92" alt="Melodía de reserva"></td>
</tr>
<tr>
<td width="62%"><strong>Posponer o detener</strong><br>Pospón la alarma nueve minutos o detenla. Incluso en reposo o con la pantalla bloqueada, puede interrumpir la reproducción, la grabación y SSH, anular el silencio y subir el volumen temporalmente al 75 % como mínimo. Durante una llamada vibra si la vibración está activa. No suena con el equipo apagado. Prueba antes la alarma en tu MAX.</td>
<td align="center"><img src="docs/screens/alarm-ringing.png" width="138" alt="Posponer o detener"></td>
</tr>
<tr>
<td width="62%"><strong>Calculadora científica</strong><br>Escribe expresiones con paréntesis y potencias. Pulsa <code>SCI</code> para usar raíces, logaritmos, constantes y trigonometría. Alterna entre grados y radianes con <code>DEG</code> y <code>RAD</code>. En grados, <code>sin(30)+2^3</code> da 8,5.</td>
<td align="center"><img src="docs/screens/calculator.png" width="122" alt="Calculadora"> <img src="docs/screens/calculator-expression.png" width="122" alt="Expresión científica"></td>
</tr>
<tr>
<td width="62%"><strong>Calendario</strong><br>La semana empieza el lunes. Las flechas simples cambian de mes y las dobles, de año. Toca la cabecera para ir a un mes y año concretos o <code>Hoy</code> para volver a la fecha actual.</td>
<td align="center"><img src="docs/screens/calendar.png" width="122" alt="Vista mensual"> <img src="docs/screens/calendar-jump.png" width="122" alt="Ir a una fecha"></td>
</tr>
<tr>
<td width="62%"><strong>Vincular un evento a una tarea</strong><br>Toca una fecha para guardar un evento local de hasta 96 caracteres. Se admite uno por día. Marca <code>Mostrar también en Tareas</code> para añadirlo a la lista con su fecha. Al completarlo se actualiza el mismo evento.</td>
<td align="center"><img src="docs/screens/calendar-event.png" width="122" alt="Casilla para tareas"> <img src="docs/screens/calendar-tasks.png" width="122" alt="Tarea vinculada"></td>
</tr>
<tr>
<td width="62%"><strong>Tareas sin fecha</strong><br>Pulsa <code>Nuevo</code> en Tareas para crear una entrada sin fecha límite. Puedes guardar 64 tareas de hasta 120 caracteres. Marca la casilla para completarla, toca el texto para editarla o usa la papelera para borrarla.</td>
<td align="center"><img src="docs/screens/task-editor.png" width="122" alt="Crear una tarea"> <img src="docs/screens/task-list.png" width="122" alt="Tarea independiente"></td>
</tr>
<tr>
<td width="62%"><strong>Notas de texto</strong><br>Guarda hasta 64 notas locales de 120 caracteres cada una. Abre una nota para editarla. La opción <code>Notas de voz</code> de la lista conduce a las grabaciones.</td>
<td align="center"><img src="docs/screens/notes.png" width="122" alt="Lista de notas"> <img src="docs/screens/note-editor.png" width="122" alt="Editor"></td>
</tr>
<tr>
<td width="62%"><strong>Grabaciones locales</strong><br>Inserta una microSD, permite el uso del micrófono y pulsa <code>Grabar</code>. Cada grabación dura hasta cinco minutos y se guarda en <code>/Voice/</code> como WAV PCM mono a 8 kHz. Puedes escucharla aunque desactives la grabación. Estos archivos se guardan aparte de los mensajes LXMF.</td>
<td align="center"><img src="docs/screens/voice-notes.png" width="122" alt="Grabadora"> <img src="docs/screens/voice-notes-sd.png" width="122" alt="Tarjeta necesaria"></td>
</tr>
</table>

</details>

<details>
<summary><strong>06 · Mapas, noticias, música y lectura</strong></summary>

<table>
<tr>
<td width="62%"><strong>Posición local</strong><br>En Utilidades → Navegación activa <code>GPS local</code> para esta sesión. Cuando el receptor obtenga una posición válida verás la latitud y la longitud. Puedes ver mapas de la microSD sin señal de satélite.</td>
<td align="center"><img src="docs/screens/navigation.png" width="122" alt="Activar GPS"> <img src="docs/screens/gps.png" width="122" alt="Coordenadas"></td>
</tr>
<tr>
<td width="62%"><strong>Mapas sin conexión</strong><br>Abre un mapa monocromo PBM P4 de hasta 224 × 240 píxeles. Para marcar la posición usa una proyección equirrectangular con el norte arriba. Junto a <code>map.pbm</code> coloca <code>map.pbm.bounds</code> con los límites oeste, sur, este y norte en grados decimales separados por espacios.</td>
<td align="center"><img src="docs/screens/map.png" width="122" alt="Mapa PBM"> <img src="docs/screens/gps-map.png" width="122" alt="Posición simulada"></td>
</tr>
<tr>
<td width="62%"><strong>Lector RSS y Atom</strong><br>Guarda la URL directa de la fuente como favorita. Tócala para actualizar por Wi-Fi o LTE. Selecciona un titular para leer el resumen y el enlace. El lector admite 16 favoritos y 32 entradas por fuente.</td>
<td align="center"><img src="docs/screens/rss.png" width="122" alt="Lector RSS y Atom"> <img src="docs/screens/rss-add.png" width="122" alt="Añadir fuente"></td>
</tr>
<tr>
<td width="62%"><strong>Multimedia</strong><br>Pulsa <code>E</code> en Inicio. En Multimedia, <code>P</code> abre el reproductor de la microSD, <code>S</code> la radio por Internet y <code>L</code> la biblioteca. Solo la radio por Internet necesita una conexión IP.</td>
<td align="center"><img src="docs/screens/media.png" width="138" alt="Multimedia"></td>
</tr>
<tr>
<td width="62%"><strong>Reproductor local</strong><br>Explora las carpetas, abre una pista y pulsa el botón de reproducción. Admite MP3 y WAV PCM de 16 bits, en mono o estéreo, de 8 a 48 kHz. Detén la reproducción en la misma pantalla.</td>
<td align="center"><img src="docs/screens/player.png" width="122" alt="Elegir pista"> <img src="docs/screens/playback.png" width="122" alt="Reproducción local"></td>
</tr>
<tr>
<td width="62%"><strong>Radio por Internet</strong><br>Guarda una URL HTTP o HTTPS directa de una emisión MP3. Si el enlace abre la web de la emisora, busca la dirección de la emisión de audio. No se admiten redirecciones, listas de reproducción, AAC ni HLS.</td>
<td align="center"><img src="docs/screens/radio.png" width="122" alt="Radio por Internet"> <img src="docs/screens/radio-add.png" width="122" alt="Añadir emisora"></td>
</tr>
<tr>
<td width="62%"><strong>Emisoras y títulos</strong><br>Guarda hasta 16 emisoras favoritas. Cuando hay metadatos ICY, verás el título, la emisora y la tasa de bits. El contador indica los bytes recibidos durante la sesión.</td>
<td align="center"><img src="docs/screens/radio-favorites.png" width="122" alt="Emisoras guardadas"> <img src="docs/screens/radio-playing.png" width="122" alt="Metadatos y tráfico"></td>
</tr>
<tr>
<td width="62%"><strong>Biblioteca</strong><br>Lee texto, código fuente Markdown, CSV, registros e imágenes PBM. Explora ZIP y EPUB y lee como texto los archivos TXT, HTML o XHTML de hasta 8 KiB. Prepara las páginas de los PDF en el ordenador con <code>scripts/prepare-document.py</code>.</td>
<td align="center"><img src="docs/screens/library.png" width="122" alt="Biblioteca"> <img src="docs/screens/reader.png" width="122" alt="Lector de texto"></td>
</tr>
</table>

</details>

<details>
<summary><strong>07 · Archivos, movimiento, PING, TRACEROUTE y SSH</strong></summary>

<table>
<tr>
<td width="62%"><strong>PING</strong><br>Introduce un host o una dirección IPv4 y pulsa <code>Iniciar</code>. Cada fila indica el tiempo de ida y vuelta en milisegundos. RX/TX compara las respuestas recibidas con las peticiones enviadas.</td>
<td align="center"><img src="docs/screens/ping.png" width="148" alt="PING"></td>
</tr>
<tr>
<td width="62%"><strong>TRACEROUTE</strong><br>Indica el destino e inicia el rastreo. Un asterisco marca un salto que no respondió a tiempo. Los siguientes aún pueden responder. El signo de exclamación indica un destino inalcanzable.</td>
<td align="center"><img src="docs/screens/traceroute.png" width="148" alt="TRACEROUTE"></td>
</tr>
<tr>
<td width="62%"><strong>Explorar las unidades del MAX</strong><br>Abre Herramientas → Archivos y toca <code>Unidad</code> para cambiar entre microSD e Interna. La lista muestra hasta 24 entradas por página. Toca una carpeta para abrirla y <code>Carpeta superior</code> para subir un nivel.</td>
<td align="center"><img src="docs/screens/tools.png" width="122" alt="Herramientas"> <img src="docs/screens/files.png" width="122" alt="Explorador de archivos"></td>
</tr>
<tr>
<td width="62%"><strong>Nueva carpeta</strong><br>Ve al directorio donde quieras crearla, pulsa <code>Nueva carpeta</code> y escribe un nombre. Organiza grabaciones, documentos y mapas sin extraer la tarjeta.</td>
<td align="center"><img src="docs/screens/new-folder.png" width="138" alt="Nueva carpeta"></td>
</tr>
<tr>
<td width="62%"><strong>Vista previa y borrado</strong><br>Abre un documento y desplázate por su contenido. En Avanzado puedes cambiar el nombre, copiar o borrar el archivo. El borrado requiere confirmación. La carpeta reservada <code>/jacce/</code> queda fuera del explorador.</td>
<td align="center"><img src="docs/screens/file-actions.png" width="122" alt="Acciones del archivo"> <img src="docs/screens/file-preview.png" width="122" alt="Vista previa"></td>
</tr>
<tr>
<td width="62%"><strong>Extraer un archivo</strong><br>La Biblioteca muestra el contenido de cada archivo comprimido. Para extraer una entrada ve a Herramientas → Archivos. Selecciona una entrada sin comprimir o Deflate de hasta 8 KiB en un ZIP o EPUB e indica una ruta libre. No se admiten archivos cifrados ni ZIP64.</td>
<td align="center"><img src="docs/screens/archive.png" width="138" alt="Extraer un archivo"></td>
</tr>
<tr>
<td width="62%"><strong>Renombrar, mover y copiar</strong><br>Modifica la ruta de destino para cambiar el nombre o mover un archivo. Usa <code>Copiar</code> para crear una segunda copia. Elige un nombre que no exista en la carpeta de destino.</td>
<td align="center"><img src="docs/screens/rename.png" width="122" alt="Ruta al renombrar"> <img src="docs/screens/copy.png" width="122" alt="Ruta de la copia"></td>
</tr>
<tr>
<td width="62%"><strong>Podómetro</strong><br>Elige una meta de 1000 a 20 000 pasos. Puedes pausar y reanudar el conteo sin perder el total. En <code>Avanzado</code> puedes poner el contador a cero.</td>
<td align="center"><img src="docs/screens/steps.png" width="138" alt="Podómetro"></td>
</tr>
<tr>
<td width="62%"><strong>Activación por movimiento</strong><br>Activa el encendido de la pantalla por movimiento independientemente del podómetro. La detección de caídas abre los ajustes. Configura los destinatarios en Ajustes → Alertas y SOS → Emergencia.</td>
<td align="center"><img src="docs/screens/motion.png" width="138" alt="Activación por movimiento"></td>
</tr>
<tr>
<td width="62%"><strong>Conexión SSH-2</strong><br>Introduce el host, el puerto, el usuario y la contraseña. Comprueba por un canal independiente y de confianza la huella SHA-256 de la clave ECDSA o RSA del servidor. El cliente la verifica antes de enviar la contraseña y no guarda la contraseña.</td>
<td align="center"><img src="docs/screens/ssh.png" width="122" alt="Datos de conexión"> <img src="docs/screens/ssh-fingerprint.png" width="122" alt="Huella del servidor"></td>
</tr>
<tr>
<td width="62%"><strong>Terminal por líneas</strong><br>Envía una línea cada vez y lee el resultado. <code>Interrumpir</code> equivale a Ctrl+C. La sesión puede terminar al salir, bloquear el MAX, recibir una llamada o sonar una alarma. El cliente usa autenticación por contraseña y carece de SFTP y aplicaciones gráficas de terminal.</td>
<td align="center"><img src="docs/screens/ssh-terminal.png" width="138" alt="Terminal por líneas"></td>
</tr>
</table>

</details>

<details>
<summary><strong>08 · Juegos y puntuaciones</strong></summary>

<table>
<tr>
<td width="62%"><strong>Menú de juegos</strong><br>Abre Juegos y elige un título. Durante la partida, <code>B</code> activa o desactiva la música y <code>M</code> los efectos. La barra espaciadora pausa y reanuda el juego.</td>
<td align="center"><img src="docs/screens/games.png" width="138" alt="Menú de juegos"></td>
</tr>
<tr>
<td width="62%"><strong>Trail</strong><br>Usa <code>W A S D</code> para recoger señales. Cada señal alarga el rastro y deja menos espacio para girar. Evita los bordes y tu propio rastro.</td>
<td align="center"><img src="docs/screens/trail.png" width="138" alt="Trail"></td>
</tr>
<tr>
<td width="62%"><strong>Rebound</strong><br>Lanza la pelota con <code>W</code> o Intro. Mueve la pala con <code>A</code> y <code>D</code> para dirigir la pelota hacia los objetivos. Vigila las vidas restantes y pulsa <code>S</code> para pausar.</td>
<td align="center"><img src="docs/screens/rebound.png" width="138" alt="Rebound"></td>
</tr>
<tr>
<td width="62%"><strong>Stack</strong><br>Desplaza la pieza con <code>A D</code> y gírala con <code>P L</code>. Pulsa <code>S</code> para bajar un paso o <code>W</code> para dejarla caer. Con <code>O</code> o <code>H</code> la reservas. Completa filas para liberar espacio.</td>
<td align="center"><img src="docs/screens/stack.png" width="138" alt="Stack"></td>
</tr>
<tr>
<td width="62%"><strong>Pausa y salida</strong><br>La tecla táctil izquierda pausa el juego y pide confirmación para salir. Pulsa una tecla para reanudar. Si confirmas, pierdes la partida actual.</td>
<td align="center"><img src="docs/screens/pause.png" width="138" alt="Pausa y salida"></td>
</tr>
<tr>
<td width="62%"><strong>Récords locales</strong><br>Cada juego guarda las diez mejores puntuaciones. Si entras en la clasificación, escribe tres letras o cifras antes de empezar otra partida.</td>
<td align="center"><img src="docs/screens/trail-scores.png" width="122" alt="Récords de Trail"> <img src="docs/screens/stack-scores.png" width="122" alt="Récords de Stack"></td>
</tr>
</table>

</details>

<details>
<summary><strong>09 · Ajustes, reloj, botones, USB y pantalla</strong></summary>

<table>
<tr>
<td width="62%"><strong>Buscar un ajuste</strong><br>En Inicio pulsa <code>S</code> y después <code>Buscar</code>. Escribe una palabra como «hora», «fuente» o «PIN» para ir a la página correspondiente. El botón <code>?</code> abre la ayuda de la pantalla.</td>
<td align="center"><img src="docs/screens/settings.png" width="122" alt="Menú de ajustes"> <img src="docs/screens/settings-search.png" width="122" alt="Búsqueda"></td>
</tr>
<tr>
<td width="62%"><strong>Idioma</strong><br>Elige español, italiano o inglés. El cambio se aplica al instante y queda guardado. El buscador de ajustes reconoce las etiquetas del idioma seleccionado.</td>
<td align="center"><img src="docs/screens/language.png" width="122" alt="Elegir idioma"> <img src="docs/screens/spanish.png" width="122" alt="Interfaz en español"></td>
</tr>
<tr>
<td width="62%"><strong>Nombre y accesos rápidos</strong><br>En <code>Dispositivo y teclas</code> elige un nombre de hasta 16 caracteres. LXMF, RRC, Chat BT y ESP-NOW lo usan si no defines otro en la aplicación. Puedes ocultar las letras de acceso rápido de los iconos.</td>
<td align="center"><img src="docs/screens/device.png" width="122" alt="Dispositivo y teclas"> <img src="docs/screens/device-name.png" width="122" alt="Nombre del dispositivo"></td>
</tr>
<tr>
<td width="62%"><strong>Zona horaria y GNSS</strong><br>Elige la zona horaria local para el calendario y las alarmas. Activa GNSS para ajustar el reloj mediante los satélites. Si el MAX se queda sin alimentación, comprueba la hora antes de programar una alarma.</td>
<td align="center"><img src="docs/screens/clock.png" width="122" alt="Fecha y hora"> <img src="docs/screens/time-zone.png" width="122" alt="Zona horaria"></td>
</tr>
<tr>
<td width="62%"><strong>Ajuste manual de la hora</strong><br>Sin red ni señal de satélite, introduce año, mes, día, hora y minuto en formato local de 24 horas. Si están activos, GNSS y NTP pueden corregir el reloj.</td>
<td align="center"><img src="docs/screens/clock-entry.png" width="138" alt="Ajuste manual de la hora"></td>
</tr>
<tr>
<td width="62%"><strong>Hora de red</strong><br>Activa NTP automático, comprueba la sincronización y elige un servidor por nombre o IPv4. Puedes restablecer <code>pool.ntp.org</code>. Se usa la conexión IP activa sin iniciar LTE solo para ajustar el reloj. NTP funciona sin autenticación.</td>
<td align="center"><img src="docs/screens/ntp.png" width="122" alt="Hora de red"> <img src="docs/screens/ntp-server.png" width="122" alt="Servidor NTP"></td>
</tr>
<tr>
<td width="62%"><strong>Respuesta de las teclas</strong><br>Configura por separado la vibración y el sonido de las teclas y controles. Los perfiles de notificación son independientes. Pulsa <code>Restaurar valores</code> para recuperar las funciones originales de los botones.</td>
<td align="center"><img src="docs/screens/keys.png" width="122" alt="Teclas"> <img src="docs/screens/keys-reset.png" width="122" alt="Restaurar valores"></td>
</tr>
<tr>
<td width="62%"><strong>Botón lateral BOOT</strong><br>Con el MAX desbloqueado, una pulsación puede bloquearlo, volver a Inicio o no hacer nada. Con la pantalla bloqueada muestra u oculta el teclado del PIN. Cinco pulsaciones rápidas siempre abren el panel de emergencia.</td>
<td align="center"><img src="docs/screens/side-key.png" width="122" alt="Asignar botón lateral"> <img src="docs/screens/keys-help.png" width="122" alt="Uso de BOOT"></td>
</tr>
<tr>
<td width="62%"><strong>Tres teclas táctiles</strong><br>Personaliza el corazón, el círculo y la tecla Intro. Puedes volver, ir a Inicio, ejecutar la acción principal, cambiar de página, abrir LXMF, consultar el nodo, sincronizar, bloquear o grabar una nota. Elige <code>Ninguna</code> para desactivar una tecla.</td>
<td align="center"><img src="docs/screens/left-key.png" width="92" alt="Tecla izquierda"> <img src="docs/screens/center-key-lxmf.png" width="92" alt="Tecla central"> <img src="docs/screens/right-key-voice.png" width="92" alt="Nota de voz con la tecla derecha"></td>
</tr>
<tr>
<td width="62%"><strong>Encendido y reinicio</strong><br>El botón de encendido actúa sobre el circuito de alimentación. RST reinicia el equipo y tiene una función fija. Mantén BOOT pulsado al reiniciar para entrar en el modo de descarga del firmware.</td>
<td align="center"><img src="docs/screens/keys-reset-help.png" width="138" alt="Encendido y reinicio"></td>
</tr>
<tr>
<td width="62%"><strong>Autorizar la configuración USB</strong><br>Conecta un ordenador de confianza, desbloquea el MAX y elige <code>Serie</code>. Selecciona el puerto en el navegador. En el MAX abre Dispositivo y teclas → Configuración USB. Pulsa <code>Iniciar</code> y confirma. La ventana de recepción dura dos minutos y admite una sola configuración.</td>
<td align="center"><img src="docs/screens/usb-es-settings.png" width="122" alt="Configuración USB"> <img src="docs/screens/usb-consent.png" width="122" alt="Autorización"></td>
</tr>
<tr>
<td width="62%"><strong>Revisar y aplicar</strong><br>Comprueba en el MAX los valores recibidos. Las claves y contraseñas aparecen ocultas. Pulsa <code>Aplicar</code> o cancela. Bloquear el equipo o salir cierra la sesión. Después comprueba la red y los ajustes guardados.</td>
<td align="center"><img src="docs/screens/usb-review.png" width="138" alt="Revisar y aplicar"></td>
</tr>
<tr>
<td width="62%"><strong>Iluminación y refresco</strong><br>Ajusta por separado la luz frontal y la del teclado. Si quedan rastros de una imagen anterior, pulsa <code>Limpiar pantalla</code> para forzar un refresco completo del panel de tinta electrónica.</td>
<td align="center"><img src="docs/screens/display.png" width="122" alt="Pantalla y fuentes"> <img src="docs/screens/refresh.png" width="122" alt="Refresco completo"></td>
</tr>
<tr>
<td width="62%"><strong>Fuentes y legibilidad</strong><br>Previsualiza Open Sans, Atkinson, DejaVu Mono y ProgCleanCo. Elige texto compacto, estándar o grande. La barra de estado mantiene su propio tamaño y los botones adaptan las etiquetas al espacio disponible.</td>
<td align="center"><img src="docs/screens/fonts.png" width="122" alt="Familias tipográficas"> <img src="docs/screens/font-size.png" width="122" alt="Tamaño del texto"></td>
</tr>
<tr>
<td width="62%"><strong>Fondos incluidos</strong><br>Elige el refugio, la antena parabólica o el Cyberdeck. Vuelve a la pantalla de bloqueo para ver cómo se distribuyen la imagen, la hora y la fecha.</td>
<td align="center"><img src="docs/screens/wallpapers.png" width="92" alt="Elegir fondo"> <img src="docs/screens/wallpaper-dish.png" width="92" alt="Parabólica"> <img src="docs/screens/wallpaper-cyberdeck.png" width="92" alt="Cyberdeck"></td>
</tr>
<tr>
<td width="62%"><strong>Fondo personalizado</strong><br>Prepara un BMP monocromo de 240 × 320 píxeles y un bit con <code>scripts/lockscreen-wallpaper.py</code>. Cópialo a <code>/jacce/lockscreen.bmp</code> en la microSD y pulsa <code>Importar de SD</code>. Cualquiera puede ver la imagen sin el código.</td>
<td align="center"><img src="docs/screens/wallpaper-import.png" width="138" alt="Fondo personalizado"></td>
</tr>
<tr>
<td width="62%"><strong>Acerca de</strong><br>Abre <code>Acerca de</code> para comprobar la versión de jacceOS, la batería y el uso de almacenamiento. Esta página también reconoce el proyecto original.</td>
<td align="center"><img src="docs/screens/about.png" width="138" alt="Acerca de"></td>
</tr>
<tr>
<td width="62%"><strong>Reiniciar y apagar</strong><br>En el menú de energía puedes reiniciar o apagar. Para apagar por completo desconecta la alimentación USB. La pantalla conserva la última imagen sin corriente. Mantén pulsado el botón de encendido para volver a arrancar.</td>
<td align="center"><img src="docs/screens/power.png" width="122" alt="Menú de energía"> <img src="docs/screens/off.png" width="122" alt="Apagado"></td>
</tr>
<tr>
<td width="62%"><strong>Reposo</strong><br>El reloj deja de actualizarse en pantalla y se apagan las luces. Toca la pantalla o mueve el equipo si activaste esa opción. Volverás a la pantalla de bloqueo. Las radios y los servicios activos pueden seguir consumiendo energía.</td>
<td align="center"><img src="docs/screens/sleep.png" width="138" alt="Reposo"></td>
</tr>
</table>

</details>

<details>
<summary><strong>10 · Wi-Fi, red móvil y SIM</strong></summary>

<table>
<tr>
<td width="62%"><strong>Conexiones</strong><br>Revisa LoRa, Wi-Fi, Bluetooth, el módem y la SIM desde un solo lugar. En una instalación nueva, Wi-Fi, el módem y los datos móviles están desactivados. Activa los enlaces que necesites.</td>
<td align="center"><img src="docs/screens/connections.png" width="138" alt="Conexiones"></td>
</tr>
<tr>
<td width="62%"><strong>Redes Wi-Fi guardadas</strong><br>jacceOS prueba hasta ocho redes en el orden indicado, empezando por la última añadida. Toca una red para cambiar sus ajustes IP u olvidarla. El dispositivo almacena las contraseñas Wi-Fi sin cifrar.</td>
<td align="center"><img src="docs/screens/wifi.png" width="122" alt="Estado del Wi-Fi"> <img src="docs/screens/wifi-saved.png" width="122" alt="Opciones de red"></td>
</tr>
<tr>
<td width="62%"><strong>Buscar redes y añadir redes ocultas</strong><br>Pulsa <code>Añadir red</code> para buscar. Si la red está oculta, abre <code>Otra red</code> e introduce el nombre exacto y la contraseña. Deja la contraseña en blanco solo en redes abiertas.</td>
<td align="center"><img src="docs/screens/wifi-scan.png" width="122" alt="Buscar redes"> <img src="docs/screens/wifi-hidden.png" width="122" alt="Red oculta"></td>
</tr>
<tr>
<td width="62%"><strong>DHCP e IPv4 fija</strong><br>DHCP asigna la dirección y el DNS automáticamente. Para configurarlos a mano, indica una dirección libre, la máscara, la puerta de enlace, el DNS principal y, si quieres, un segundo DNS. Cada red conserva sus propios ajustes.</td>
<td align="center"><img src="docs/screens/wifi-ip.png" width="122" alt="Opciones de dirección"> <img src="docs/screens/wifi-static.png" width="122" alt="Formulario de IPv4 fija"></td>
</tr>
<tr>
<td width="62%"><strong>Módem y registro de red</strong><br>Comprueba el operador y el estado del módem. Apagar el módem interrumpe las llamadas ordinarias, los SMS y los datos móviles. Para usar llamadas y SMS sin datos, elige <code>LTE voz</code>.</td>
<td align="center"><img src="docs/screens/mobile.png" width="122" alt="Red móvil"> <img src="docs/screens/modem-off.png" width="122" alt="Apagar el módem"></td>
</tr>
<tr>
<td width="62%"><strong>Datos móviles bajo demanda</strong><br>Elige <code>LTE datos</code> o <code>LTE v+d</code>. En Conexiones → Red móvil → Datos móviles elige <code>Bajo demanda</code>. Si la prioridad de red lo permite, las aplicaciones, la sincronización y los mensajes en cola durante 15 segundos pueden activar los datos LTE. La sincronización periódica viene desactivada. Puedes elegir 15 o 30 minutos, una hora o dos.</td>
<td align="center"><img src="docs/screens/mobile-data.png" width="138" alt="Datos móviles bajo demanda"></td>
</tr>
<tr>
<td width="62%"><strong>Estado de la SIM, PIN y PUK</strong><br>Actualiza la información de la SIM para consultar la red, el operador y los intentos restantes si están disponibles. Introduce el PIN cuando se solicite. Para desbloquear la SIM, usa el PUK del operador y confirma un PIN nuevo. Los errores repetidos pueden bloquearla de forma permanente.</td>
<td align="center"><img src="docs/screens/sim.png" width="92" alt="Estado de la SIM"> <img src="docs/screens/sim-pin.png" width="92" alt="PIN de la SIM"> <img src="docs/screens/sim-puk.png" width="92" alt="PUK de la SIM"></td>
</tr>
<tr>
<td width="62%"><strong>Diagnóstico del módem</strong><br>Abre Conexiones → Red móvil → Avanzado → Diagnóstico del módem. Revisa el operador, la tecnología de radio, el registro IMS y la conexión de datos. Actualiza las lecturas con el botón de refresco y pulsa <code>Ir a la sección</code> para ver los detalles. La imagen muestra datos simulados.</td>
<td align="center"><img src="docs/screens/modem-es.png" width="138" alt="Diagnóstico del módem"></td>
</tr>
<tr>
<td width="62%"><strong>Servicios USSD</strong><br>Introduce el código facilitado por tu operador. Lee la respuesta o cancela la petición en la página de la SIM. La disponibilidad depende de la red y del módem. El MAX no admite aplicaciones SIM Toolkit.</td>
<td align="center"><img src="docs/screens/ussd.png" width="122" alt="Consulta USSD"> <img src="docs/screens/ussd-reply.png" width="122" alt="Respuesta USSD"></td>
</tr>
<tr>
<td width="62%"><strong>Uso de datos</strong><br>Consulta los bytes PPP recibidos y enviados por LTE. Hay contadores separados para el total, el mes y el uso desde el último reinicio del contador. <code>Restablecer contador</code> solo borra este último. El mes requiere una fecha válida. Las cifras excluyen Wi-Fi, voz y SMS y pueden diferir de la factura.</td>
<td align="center"><img src="docs/screens/data-totals.png" width="122" alt="Datos enviados y recibidos"> <img src="docs/screens/data-reset.png" width="122" alt="Reinicio del contador parcial"></td>
</tr>
</table>

</details>

<details>
<summary><strong>11 · Ajustes de LoRa y Reticulum</strong></summary>

<table>
<tr>
<td width="62%"><strong>Radio y perfil LoRa</strong><br>Puedes mantener la recepción y desactivar la transmisión por separado. Revisa región, frecuencia, ancho de banda, factor de expansión y tasa de codificación. Los nodos requieren parámetros compatibles. La pantalla muestra el perfil del firmware.</td>
<td align="center"><img src="docs/screens/lora.png" width="122" alt="Radio LoRa"> <img src="docs/screens/lora-profile.png" width="122" alt="Perfil de radio"></td>
</tr>
<tr>
<td width="62%"><strong>Antena y potencia</strong><br>Si usas SMA, conecta una antena adecuada para la banda antes de seleccionarla. Comprueba qué antena, potencia radiada y tiempo de transmisión están permitidos en tu zona. Los valores de las imágenes son ejemplos del simulador.</td>
<td align="center"><img src="docs/screens/lora-power.png" width="122" alt="Potencia de transmisión"> <img src="docs/screens/lora-antenna.png" width="122" alt="Elección de antena"></td>
</tr>
<tr>
<td width="62%"><strong>Identidad y anuncios</strong><br>Comprueba el nombre y la dirección LXMF. Puedes anunciar el nodo cada 30 minutos o cada una, dos o seis horas. Si desactivas los anuncios periódicos, puedes enviar uno desde el panel del nodo LXMF.</td>
<td align="center"><img src="docs/screens/reticulum.png" width="122" alt="Ajustes de Reticulum"> <img src="docs/screens/announce.png" width="122" alt="Intervalo de anuncios"></td>
</tr>
<tr>
<td width="62%"><strong>Nodo de transporte TCP</strong><br>En Conexiones → Reticulum → Reticulum por IP introduce el host y el puerto proporcionados por el administrador. Este enlace transporta tráfico de Reticulum. Para entrar en una sala también necesitas elegir un hub RRC. Borra el campo del host para eliminar el nodo TCP.</td>
<td align="center"><img src="docs/screens/reticulum-ip.png" width="122" alt="Reticulum por IP"> <img src="docs/screens/tcp-node.png" width="122" alt="Transporte TCP"></td>
</tr>
<tr>
<td width="62%"><strong>Prioridad de enlace</strong><br>Da preferencia al Wi-Fi o a LTE y deja el otro como alternativa, o limita el tráfico IP a uno de ellos. Reticulum usa un solo enlace IP a la vez. Gravity permite ajustar la elección entre rutas anunciadas.</td>
<td align="center"><img src="docs/screens/uplink.png" width="138" alt="Prioridad de enlace"></td>
</tr>
<tr>
<td width="62%"><strong>Nodo de propagación</strong><br>La selección automática busca un nodo capaz de guardar mensajes LXMF cuando no estás disponible. Comprueba qué nodo ha encontrado y pulsa <code>Sinc. ahora</code> para obtener los mensajes sin esperar a la próxima sincronización.</td>
<td align="center"><img src="docs/screens/propagation.png" width="138" alt="Nodo de propagación"></td>
</tr>
<tr>
<td width="62%"><strong>Claves de acceso IFAC</strong><br>En <code>Avanzado</code>, define por separado el nombre de red y la clave para LoRa y TCP. Deben coincidir con los de los demás nodos de cada interfaz. Deja ambos campos vacíos para desactivar IFAC en esa interfaz.</td>
<td align="center"><img src="docs/screens/ifac-lora.png" width="122" alt="IFAC de LoRa"> <img src="docs/screens/ifac-tcp.png" width="122" alt="IFAC de TCP"></td>
</tr>
<tr>
<td width="62%"><strong>Sellos y rotación de claves</strong><br>Si exiges sellos, se descartan anuncios y solicitudes de ruta sin un sello válido. Por defecto se exige una clave de tipo ratchet para los mensajes dirigidos a ti, excepto en enlaces ya establecidos. Algunos equipos podrían ser incompatibles.</td>
<td align="center"><img src="docs/screens/reticulum-advanced.png" width="122" alt="Opciones avanzadas"> <img src="docs/screens/ratchet-help.png" width="122" alt="Ayuda sobre sellos y claves"></td>
</tr>
</table>

</details>

<details>
<summary><strong>12 · Notificaciones, tonos y vibración</strong></summary>

<table>
<tr>
<td width="62%"><strong>Alertas y SOS</strong><br>Abre Notificaciones para ajustar llamadas, mensajes, salas y avisos del dispositivo. También puedes silenciar el sonido y elegir si aparecen avisos de mensajes. La vibración configurada sigue activa en silencio si la habilitas en Gestión de energía → Sonido y vibración → Vibración.</td>
<td align="center"><img src="docs/screens/alerts.png" width="122" alt="Alertas y SOS"> <img src="docs/screens/notifications.png" width="122" alt="Ajustes de notificaciones"></td>
</tr>
<tr>
<td width="62%"><strong>Vistas previas</strong><br>En <code>Inicio y bloqueo</code> puedes ocultar avisos, mostrar solo cantidades o incluir texto. La tinta electrónica puede conservar la última imagen durante el reposo.</td>
<td align="center"><img src="docs/screens/lock-settings-es.png" width="122" alt="Notificaciones"> <img src="docs/screens/lock-options-es.png" width="122" alt="Vistas previas"></td>
</tr>
<tr>
<td width="62%"><strong>Perfiles por evento</strong><br>Abre un evento y elige silencio, solo sonido, solo vibración o ambos. Pulsa <code>Probar</code> para comprobar el resultado.</td>
<td align="center"><img src="docs/screens/message-alerts.png" width="122" alt="Llamadas y mensajes"> <img src="docs/screens/alert-mode.png" width="122" alt="Modos de aviso"></td>
</tr>
<tr>
<td width="62%"><strong>SMS, LXMF y Chat BT</strong><br>Asigna avisos distintos a los SMS, los mensajes privados de la malla y el chat Bluetooth. Así podrás reconocer el canal por el sonido o el ritmo incluso con la pantalla bloqueada.</td>
<td align="center"><img src="docs/screens/alert-sms.png" width="92" alt="Perfil de SMS"> <img src="docs/screens/alert-lxmf.png" width="92" alt="Perfil LXMF"> <img src="docs/screens/alert-bluetooth.png" width="92" alt="Perfil de Chat BT"></td>
</tr>
<tr>
<td width="62%"><strong>Perfiles por sala RRC</strong><br>Elige un perfil común y personaliza cada sala después de entrar. jacceOS guarda hasta 12 excepciones por dirección de hub y nombre de sala. Para quitar una excepción, restablece el perfil predeterminado del canal.</td>
<td align="center"><img src="docs/screens/room-alerts.png" width="122" alt="Excepciones por sala"> <img src="docs/screens/alert-rrc.png" width="122" alt="Perfil RRC"></td>
</tr>
<tr>
<td width="62%"><strong>Llamadas entrantes y perdidas</strong><br>Elige un tono de llamada y otro aviso para llamadas perdidas. Mientras suena el teléfono, pulsa una tecla física para silenciarlo sin responder.</td>
<td align="center"><img src="docs/screens/alert-call.png" width="122" alt="Llamada entrante"> <img src="docs/screens/alert-missed.png" width="122" alt="Llamada perdida"></td>
</tr>
<tr>
<td width="62%"><strong>Batería y carga</strong><br>En los avisos del dispositivo, distingue el nivel bajo de batería del inicio de la carga. Puedes silenciar un evento y asignar una melodía o vibración al otro.</td>
<td align="center"><img src="docs/screens/device-alerts.png" width="122" alt="Avisos del dispositivo"> <img src="docs/screens/alert-battery.png" width="122" alt="Batería baja"></td>
</tr>
<tr>
<td width="62%"><strong>Avisos públicos, caídas y errores de envío</strong><br>Personaliza la señal de cada aviso. El perfil determina cómo se te avisa. Configura la detección de caídas y los destinatarios por separado en Emergencia.</td>
<td align="center"><img src="docs/screens/alert-public.png" width="92" alt="Aviso público"> <img src="docs/screens/alert-fall.png" width="92" alt="Posible caída"> <img src="docs/screens/alert-failed.png" width="92" alt="Error de envío"></td>
</tr>
<tr>
<td width="62%"><strong>Avisos de difusión celular</strong><br>Cuando el módem recibe un aviso público compatible, jacceOS muestra el texto y su identificador incluso con la pantalla bloqueada. Las llamadas tienen prioridad. Marca el aviso como leído para cerrarlo. La recepción no está garantizada.</td>
<td align="center"><img src="docs/screens/cell-broadcast.png" width="138" alt="Avisos de difusión celular"></td>
</tr>
<tr>
<td width="62%"><strong>Tonos integrados</strong><br>Elige entre once melodías. Los nombres indican los eventos predeterminados, pero puedes asignar cualquier melodía a cualquier perfil.</td>
<td align="center"><img src="docs/screens/ringtones.png" width="92" alt="Tonos de mensajes"> <img src="docs/screens/ringtones-calls.png" width="92" alt="Tonos de llamada"> <img src="docs/screens/ringtones-device.png" width="92" alt="Tonos del dispositivo"></td>
</tr>
<tr>
<td width="62%"><strong>Avisos WAV desde microSD</strong><br>Coloca los archivos en <code>/jacce/ringtones/</code> y elige <code>WAV de microSD</code> en el perfil. Usa PCM de 16 bits en formato little-endian, mono o estéreo, a 8 o 16 kHz. El aviso reproduce hasta ocho segundos. Si el archivo falta o no es válido, suena la melodía integrada.</td>
<td align="center"><img src="docs/screens/call-alerts.png" width="122" alt="Perfiles de llamada"> <img src="docs/screens/alert-charging.png" width="122" alt="Selector de WAV"></td>
</tr>
<tr>
<td width="62%"><strong>Componer una melodía</strong><br>Ajusta el tempo en BPM. Usa <code>1–7</code> para las notas, <code>0</code> para un silencio, <code>8/9</code> para la duración, <code>*</code> para la octava, <code>#</code> para el sostenido y <code>.</code> para el puntillo. Puedes deshacer el último paso, escuchar y guardar hasta 24 eventos en ocho segundos.</td>
<td align="center"><img src="docs/screens/melody.png" width="122" alt="Editor de melodías"> <img src="docs/screens/melody-help.png" width="122" alt="Controles del compositor"></td>
</tr>
<tr>
<td width="62%"><strong>Patrones de vibración</strong><br>Elige uno de los once patrones para acompañar al sonido o úsalo solo. Puedes cambiar el ritmo sin alterar el tono.</td>
<td align="center"><img src="docs/screens/vibrations.png" width="92" alt="Vibración de mensajes"> <img src="docs/screens/vibrations-calls.png" width="92" alt="Vibración de llamadas"> <img src="docs/screens/vibrations-device.png" width="92" alt="Vibración de avisos"></td>
</tr>
<tr>
<td width="62%"><strong>Crear una vibración</strong><br>Alterna pulsos y pausas de 60 a 1500 milisegundos. Por ejemplo, <code>250,100,250</code> produce dos pulsos cortos. Prueba y guarda una secuencia de hasta 24 intervalos en ocho segundos.</td>
<td align="center"><img src="docs/screens/vibration.png" width="138" alt="Crear una vibración"></td>
</tr>
</table>

</details>

<details>
<summary><strong>13 · Bloqueo, privacidad y emergencias</strong></summary>

<table>
<tr>
<td width="62%"><strong>Bloqueo automático</strong><br>En Seguridad y privacidad → Bloqueo de pantalla elige 30 segundos, un minuto o cinco minutos. Para bloquear de inmediato usa el botón de bloqueo o BOOT con su función predeterminada.</td>
<td align="center"><img src="docs/screens/security.png" width="122" alt="Menú de seguridad"> <img src="docs/screens/lock-timeout.png" width="122" alt="Espera de bloqueo"></td>
</tr>
<tr>
<td width="62%"><strong>Cambiar el código</strong><br>Introduce el código actual, elige uno nuevo y repítelo para confirmar. El código del dispositivo es independiente del PIN de la SIM.</td>
<td align="center"><img src="docs/screens/screen-lock.png" width="122" alt="Bloqueo de pantalla"> <img src="docs/screens/change-code.png" width="122" alt="Cambiar el código"></td>
</tr>
<tr>
<td width="62%"><strong>Protección de datos</strong><br>El bloqueo restringe el acceso a la interfaz. jacceOS cifra con AES-GCM las nuevas entradas del registro telefónico en la microSD. Esta protección no cubre la memoria flash, otros archivos ni el acceso físico por USB o JTAG.</td>
<td align="center"><img src="docs/screens/lock-now.png" width="122" alt="Bloquear ahora"> <img src="docs/screens/screen-lock-help.png" width="122" alt="Límites del bloqueo"></td>
</tr>
<tr>
<td width="62%"><strong>Silencio de radio</strong><br>Bloquea nuevas transmisiones LoRa, apaga el Wi-Fi y solicita apagar el módem. Una transmisión LoRa ya iniciada puede terminar. Una llamada de emergencia confirmada puede reactivar temporalmente el módem.</td>
<td align="center"><img src="docs/screens/privacy.png" width="122" alt="Privacidad"> <img src="docs/screens/privacy-help.png" width="122" alt="Ayuda sobre silencio de radio"></td>
</tr>
<tr>
<td width="62%"><strong>Micrófono de notas de voz</strong><br>Puedes impedir nuevas grabaciones mediante este ajuste de software. El micrófono sigue conectado físicamente. El módem gestiona por separado el micrófono de las llamadas.</td>
<td align="center"><img src="docs/screens/microphone-help.png" width="138" alt="Micrófono de notas de voz"></td>
</tr>
<tr>
<td width="62%"><strong>Límites de SOS</strong><br><strong>Ten a mano un teléfono que funcione. Nunca llames al 112 para hacer pruebas.</strong> Las funciones de emergencia aún no se han validado de extremo a extremo en el dispositivo físico. La red, la alimentación, la cobertura o el estado del módem pueden impedir una llamada o la entrega de un aviso.</td>
<td align="center"><img src="docs/screens/emergency.png" width="122" alt="Ajustes de emergencia"> <img src="docs/screens/emergency-help.png" width="122" alt="Ayuda de SOS"></td>
</tr>
<tr>
<td width="62%"><strong>Contacto de emergencia</strong><br>Elige un número de Contactos o introduce entre 6 y 15 cifras con un <code>+</code> inicial opcional. Se usará en el deslizador SOS y, si lo activas, para enviar SMS por caída. El número se oculta en la pantalla de bloqueo.</td>
<td align="center"><img src="docs/screens/emergency-contact.png" width="122" alt="Elegir contacto"> <img src="docs/screens/emergency-number.png" width="122" alt="Número de emergencia"></td>
</tr>
<tr>
<td width="62%"><strong>Destinatario LXMF</strong><br>Elige un contacto de la malla o escribe los 32 dígitos hexadecimales del destino. Puede ser una persona distinta del contacto telefónico. Comprueba ambos destinatarios antes de activar los avisos.</td>
<td align="center"><img src="docs/screens/emergency-peer.png" width="122" alt="Elegir contacto de la malla"> <img src="docs/screens/emergency-destination.png" width="122" alt="Destino LXMF"></td>
</tr>
<tr>
<td width="62%"><strong>Panel de emergencia</strong><br>Pulsa BOOT cinco veces seguidas, incluso con la pantalla bloqueada. Abrir el panel por sí solo no inicia llamadas. Hay controles separados para llamar al contacto SOS, solicitar el 112 o apagar el equipo. Desliza hasta el final para confirmar.</td>
<td align="center"><img src="docs/screens/sos.png" width="138" alt="Panel de emergencia"></td>
</tr>
<tr>
<td width="62%"><strong>Llamada de emergencia</strong><br>Usa el 112 solo ante una emergencia real. La llamada usa el módem móvil y ofrece controles de silencio, volumen y fin de llamada. Las imágenes son una simulación. Si el dispositivo falla, utiliza otro teléfono de inmediato.</td>
<td align="center"><img src="docs/screens/sos-confirm.png" width="122" alt="Confirmación simulada"> <img src="docs/screens/emergency-call.png" width="122" alt="Llamada de emergencia simulada"></td>
</tr>
<tr>
<td width="62%"><strong>Detección de caídas</strong><br>Configura al menos un destinatario y selecciona SMS, LXMF o ambos. El sensor busca una disminución de la aceleración seguida de un impacto y un periodo de inmovilidad. Puede pasar por alto una caída o activarse si se cae el MAX. No es un dispositivo médico.</td>
<td align="center"><img src="docs/screens/fall-alerts.png" width="138" alt="Detección de caídas"></td>
</tr>
<tr>
<td width="62%"><strong>Cancelar una falsa alarma</strong><br>Tienes diez segundos para cancelar con el deslizador. Después, jacceOS intenta avisar a los destinatarios respetando el silencio de radio. La última posición GPS y su hora UTC pueden estar desactualizadas o faltar. <strong>La detección de caídas nunca llama automáticamente al 112.</strong></td>
<td align="center"><img src="docs/screens/fall-countdown.png" width="138" alt="Cancelar una falsa alarma"></td>
</tr>
</table>

</details>

## De Pescara a los Apeninos

[Metro Olografix](https://olografix.org/) es una asociación de hackers fundada en Pescara, Italia, en 1994. En aquellos años, para intercambiar mensajes a veces había que llamar por teléfono a un tablón de anuncios electrónico que gestionaba alguien de tu ciudad. Hoy en día, un nodo de radio instalado en una azotea puede poner en contacto a personas que viven en lados opuestos de un valle.

[Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) continúa esa tradición. Su objetivo es que las comunidades puedan mantenerse en contacto donde la cobertura escasea o fallan las redes habituales. La asociación ha probado enlaces LoRa de 868 MHz en los alrededores de Pescara y Chieti, en la costa del Adriático y hacia el interior, en dirección a L’Aquila. Sus redes Meshtastic y [Reticulum](https://reticulum.network/) utilizan protocolos distintos, aunque compartan la misma tecnología de radio.

En esta red Reticulum, Michelangelo desarrolló [Bothy](https://github.com/Metro-Olografix/bothy), el proyecto del que nace jacce. La base técnica procede de [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) y de las implementaciones de referencia de Reticulum y [LXMF](https://github.com/markqvist/LXMF) de Mark Qvist. Con LoRa puedes comunicarte con otro nodo compatible sin un operador de telefonía móvil, siempre que exista una ruta de radio. Por Wi-Fi o LTE puedes conectarte a la misma red mediante TCP. Las conversaciones en grupo requieren un servicio RRC accesible, como [rrcd](https://github.com/Metro-Olografix/rrcd).

## De un bothy a un jacce

En Escocia, un *bothy* es un refugio sencillo de montaña, a menudo una construcción de piedra que en su día usaron pastores o trabajadores de fincas. Hoy, muchos permanecen abiertos para que los caminantes se alojen gratis. La mayoría carece de electricidad y agua corriente. Quien pasa por allí encuentra un techo y deja el lugar preparado para la siguiente persona. Esa costumbre inspiró el nombre de Bothy.

En los pastos de verano de las montañas de los Abruzos, los pastores necesitaban un lugar para reunir a los rebaños por la noche, dormir y elaborar productos lácteos. Un *stazzo* podía incluir un redil y una cabaña construida con piedra de la zona. Estos lugares volvían a cobrar vida cada temporada, al llegar los rebaños desde sus pastos de invierno.

**jacce** toma su nombre de *iaccë*, palabra documentada en el dialecto de Scanno, en la provincia de L’Aquila, con el significado de *stazzo*. Se conserva en los topónimos *Iaccë dë lla Rjéië* e *Iaccë dë lla Sparvèra*. La j del nombre del proyecto representa el sonido inicial de la palabra inglesa *yes*. Un *jacce* puede designar el conjunto de las instalaciones pastoriles, incluido el redil. Lo que comparte con un *bothy* escocés es la idea de un lugar de descanso en la montaña, construido con recursos locales y mantenido gracias al trabajo de quienes pasaron antes.

**Para saber más** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entradas 78 y 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

## Compilación

En Linux x86-64, incluido WSL, instala Python 3.12 con `venv` y `pip`, las herramientas de compilación de C/C++, Git, Bash, curl y coreutils. Mantén las carpetas de trabajo fuera del repositorio. El primer comando descarga el firmware de Bosch. El segundo comprueba las descargas, prepara las herramientas y compila para ESP32-S3.

```bash
bash scripts/fetch-bhi260ap.sh
python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

La imagen completa queda en `../jacce-build/jacce-0.5b-14-T-Deck-MAX-full.bin` y la aplicación en `../jacce-build/build/jacce.bin`. Puedes reutilizar la carpeta de dependencias con una carpeta de compilación nueva. El [núcleo del protocolo](protocol/) incluye la biblioteca Xtensa y su código fuente. Para volver a compilarlo con las [herramientas indicadas](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), ejecuta `bash scripts/fetch-core-sources.sh` y luego `bash protocol/build-xtensa-jacce.sh` con las dependencias de Cargo en caché.

Para preparar la página USB con el firmware verificado y las bibliotecas locales, ejecuta `python3 scripts/prepare-web.py ../jacce-web` con una carpeta de destino nueva. Sirve esa carpeta mediante HTTPS.

### Simulador y pruebas

Instala CMake, un compilador de C++17, zlib, Python, Pillow y NumPy. Usa Node.js 22 para las pruebas del configurador USB. El simulador sin ventana ejecuta la interfaz del firmware con datos de ejemplo. Para usarlo en una ventana interactiva, instala SDL2 y configura el proyecto con `-DJACCE_HEADLESS_ONLY=OFF`.

```bash
python3 scripts/verify-release.py
python3 tests/test_max_target.py
node --test tests/usb_web/serial.test.cjs tests/usb_web/installer.test.mjs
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

## Licencia y créditos

El proyecto jacce conserva la [licencia Reticulum](LICENSE) de [Bothy](https://github.com/Metro-Olografix/bothy). Las condiciones completas incluyen los derechos de autor de Ratspeak LLC y obligan a conservar los avisos. Prohíben el uso en sistemas concebidos para causar daño deliberado a las personas y en la creación de conjuntos de datos para entrenar modelos de inteligencia artificial, aprendizaje automático o lenguaje. Consulta [NOTICE](NOTICE) y las [licencias de terceros](THIRD_PARTY_NOTICES.md).

Gracias a [Michelangelo (@michelangelomo)](https://github.com/michelangelomo) por crear Bothy y compartir su código fuente. Gracias también a quienes alojan nodos, instalan antenas y prueban enlaces sobre el terreno en Metro Olografix y Abruzzo Off-Grid, a Mark Qvist por Reticulum y LXMF y a Ratspeak por el software del dispositivo portátil.
