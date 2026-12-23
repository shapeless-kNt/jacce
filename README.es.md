[Italiano](README.md) · [English](README.en.md) · [**Español**](README.es.md) &nbsp; · &nbsp; [Guía ilustrada](#guía-ilustrada) · [Instalación y configuración por USB](#actualizar-por-usb) · [Descargar jacceOS](#descargar-jacceos) · [Compilación](#compilación)

![jacceOS 0.5c para T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5c.svg)

# jacce · jacceOS 0.5c

**jacce** es un proyecto independiente basado en [Bothy](https://github.com/Metro-Olografix/bothy) para el **LILYGO T-Deck MAX**. Su sistema operativo, **jacceOS**, permite intercambiar mensajes y notas de voz por Reticulum y LXMF, participar en salas RRC y gestionar llamadas, SMS y datos LTE con el módem A7682E. Escribe con el teclado físico o en la pantalla táctil de tinta electrónica. Puedes usar la interfaz en español, italiano o inglés.

> [!CAUTION]
> **En una emergencia, no dependas únicamente de jacceOS para pedir ayuda.** Ten a mano un teléfono que funcione. Las llamadas de emergencia y los avisos SOS aún no se han probado de principio a fin en un dispositivo físico. El modo Almacenamiento suspende la telefonía. **Nunca llames al [112](https://digital-strategy.ec.europa.eu/es/policies/112) para hacer pruebas.**

[![Instala y configura jacce por USB](web/configure-es.svg)](https://shapeless-knt.github.io/jacce/#es)

[Novedades de la versión 0.5c](release/NOTES.md#español) · [Leer la guía en una sola página](docs/guide.es.md)

| Arranque | Inicio | Salas RRC | Acerca de |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/es/boot.png" width="174" alt="Arranque"> | <img src="docs/screens/es/home.png" width="174" alt="Inicio"> | <img src="docs/screens/es/ux-rooms.png" width="174" alt="Salas RRC"> | <img src="docs/screens/es/about.png" width="174" alt="Acerca de"> |

## Primeros pasos con 0.5c

| ¿Qué quieres hacer? | En el T-Deck MAX |
| :--- | :--- |
| [Actualizar](#actualizar-por-usb) | Para actualizar un MAX compatible elige **App** en `0x10000`. Comprueba las particiones y guarda una copia antes de empezar. |
| [Instalar](#descargar-jacceos) | En la primera instalación usa **Full** en `0x0`. Sobrescribe los ajustes NVS y la aplicación. Guarda una copia completa antes de escribir. |
| [USB](https://shapeless-knt.github.io/jacce/#es) | El bloqueo cierra la configuración del navegador. El modo USB elegido sigue activo hasta que desconectes el cable o el puerto deje de suministrar energía. |
| [RRC](docs/guide.es.md#4-salas-rrc-y-chat-de-proximidad) | La flecha hacia abajo te lleva al último mensaje y marca como leídos todos los anteriores de esa sala. Las respuestas de registro quedan en **Más → Respuestas del hub**. Al reconectar no aparecen avisos de historial local en el chat. |

**BitchX · IRC** &nbsp; / &nbsp; **BitchR · RRC** &nbsp; · &nbsp; Dos clientes para el teclado. Encontrarás los primeros comandos en el capítulo 4.

## De Pescara a los Apeninos

[Metro Olografix](https://olografix.org/) es una asociación de hackers fundada en Pescara, Italia, en 1994. En aquellos años, para intercambiar mensajes a veces había que llamar por teléfono a un tablón de anuncios electrónico que gestionaba alguien de tu ciudad. Hoy en día, un nodo de radio instalado en una azotea puede poner en contacto a personas que viven en lados opuestos de un valle.

[Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) continúa esa tradición. Su objetivo es que las comunidades puedan mantenerse en contacto donde la cobertura escasea o fallan las redes habituales. La asociación ha probado enlaces LoRa de 868 MHz en los alrededores de Pescara y Chieti, en la costa del Adriático y hacia el interior, en dirección a L’Aquila. Sus redes Meshtastic y [Reticulum](https://reticulum.network/) utilizan protocolos distintos, aunque compartan la misma tecnología de radio.

En esta red Reticulum, Michelangelo desarrolló [Bothy](https://github.com/Metro-Olografix/bothy), el proyecto del que nace jacce. La base técnica procede de [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) y de las implementaciones de referencia de Reticulum y [LXMF](https://github.com/markqvist/LXMF) de Mark Qvist. Con LoRa puedes comunicarte con otro nodo compatible sin un operador de telefonía móvil, siempre que exista una ruta de radio. Por Wi-Fi o LTE puedes conectarte a la misma red mediante TCP. Las conversaciones en grupo requieren un servicio RRC accesible, como [rrcd](https://github.com/Metro-Olografix/rrcd).

## De un bothy a un jacce

En Escocia, un *bothy* es un refugio sencillo de montaña, a menudo una construcción de piedra que en su día usaron pastores o trabajadores de fincas. Hoy, muchos permanecen abiertos para que los caminantes se alojen gratis. La mayoría carece de electricidad y agua corriente. Quien pasa por allí encuentra un techo y deja el lugar preparado para la siguiente persona. Esa costumbre inspiró el nombre de Bothy.

En los pastos de verano de las montañas de los Abruzos, los pastores necesitaban un lugar para reunir a los rebaños por la noche, dormir y elaborar productos lácteos. Un *stazzo* podía incluir un redil y una cabaña construida con piedra de la zona. Estos lugares volvían a cobrar vida cada temporada, al llegar los rebaños desde sus pastos de invierno.

**jacce** toma su nombre de *iaccë*, palabra documentada en el dialecto de Scanno, en la provincia de L’Aquila, con el significado de *stazzo*. Se conserva en los topónimos *Iaccë dë lla Rjéië* e *Iaccë dë lla Sparvèra*. La j del nombre del proyecto representa el sonido inicial de la palabra inglesa *yes*. Un *jacce* puede designar el conjunto de las instalaciones pastoriles, incluido el redil. Lo que comparte con un *bothy* escocés es la idea de un lugar de descanso en la montaña, construido con recursos locales y mantenido gracias al trabajo de quienes pasaron antes.

**Para saber más** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entradas 78 y 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)

## Primeros pasos

Crea tu código de desbloqueo en el primer arranque. Toca **Abrir apps** en la pantalla de inicio. Desde la barra de estado puedes elegir qué radios utilizar.

Si estás en un refugio sin Wi-Fi ni cobertura móvil, puedes entrar en una sala RRC si hay una ruta LoRa hasta el hub. Cuando vuelvas a tener Wi-Fi o LTE, jacceOS intentará llegar al mismo hub a través del nodo TCP configurado. Puedes leer los mensajes guardados mientras se restablece la conexión.

| Tarea | Por dónde empezar |
| --- | --- |
| [Primeros pasos](docs/guide.es.md#1-primer-desbloqueo-inicio-y-teclados) | Crea un código personal. No hay un PIN de fábrica. |
| [Llamadas y SMS](docs/guide.es.md#lte-en-los-controles-rápidos) | Toca la barra de estado y elige **LTE voz** o **LTE v+d**. |
| [Mensajes directos](docs/guide.es.md#3-mensajes-privados-y-nodo-lxmf) | Abre **Mensajes → LoRa → LXMF directo**. |
| [Salas RRC](docs/guide.es.md#conectarse-al-chat-rrc) | Abre **Mensajes → LoRa → Chat RRC**, elige un hub y entra en una sala. |
| [Autonomía](docs/guide.es.md#perfiles-de-energía) | Elige **Ajustes → Gestión de energía → Perfil energético → Ahorro máximo**. |

## Guía ilustrada

Despliega un capítulo para leerlo aquí o [abre la guía completa con su índice](docs/guide.es.md) para buscar en todas las secciones.

[Primer arranque](docs/guide.es.md#inicio-de-jacceos) · [SMS y llamadas](docs/guide.es.md#historial-de-sms) · [LXMF](docs/guide.es.md#mensajes-directos-lxmf) · [Chat RRC](docs/guide.es.md#conectarse-al-chat-rrc) · [Autonomía](docs/guide.es.md#perfiles-de-energía) · [LTE](docs/guide.es.md#lte-en-los-controles-rápidos) · [Emergencias](docs/guide.es.md#límites-de-sos)

Las imágenes proceden del simulador y muestran datos de ejemplo. Selecciona una imagen para ampliarla. Algunas etiquetas se han traducido para la guía y pueden variar ligeramente respecto a la versión instalada.

<!-- guide:start -->

### Comunicación

<details>
<summary><strong>01 · Primer desbloqueo, Inicio y teclados</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#1-primer-desbloqueo-inicio-y-teclados)

[Ayuda e idiomas](docs/guide.es.md#ayuda-e-idiomas) · [Inicio de jacceOS](docs/guide.es.md#inicio-de-jacceos) · [Inicio y accesos rápidos](docs/guide.es.md#inicio-y-accesos-rápidos) · [Teclado físico y táctil](docs/guide.es.md#teclado-físico-y-táctil)

#### Ayuda e idiomas

Elige español, italiano o inglés en **Ajustes → Idioma**. Toca **?** en la pantalla o **Ayuda** en los menús de selección. Las opciones de uso menos frecuente están en **Avanzado**. El [configurador USB](https://shapeless-knt.github.io/jacce/#es) también ofrece los tres idiomas.

#### Inicio de jacceOS

Enciende el T-Deck MAX y espera a que aparezca la pantalla de bloqueo. La primera vez deberás crear un código personal. Lo necesitarás para llegar a Inicio después de cada reinicio.

<img src="docs/screens/es/boot.png" width="202" alt="Inicio de jacceOS">

**Crear un código**

Elige un PIN de seis cifras o una contraseña de 6 a 64 caracteres ASCII imprimibles. Debe contener al menos dos caracteres distintos y no puede empezar ni terminar con un espacio. No hay PIN de fábrica.

<img src="docs/screens/es/enroll.png" width="202" alt="Crear un código">

**Pantalla de bloqueo**

Consulta la hora, la fecha, la batería y el estado de las radios. Pulsa `Desbloquear` para introducir el código o `Reposo` para dejar en pantalla solo el fondo y la indicación para volver a activarla.

<img src="docs/screens/es/lockscreen.png" width="202" alt="Pantalla de bloqueo"> <img src="docs/screens/es/lock-pin.png" width="202" alt="Desbloquear con PIN">

**De la notificación al chat**

Si eliges ver solo el número de avisos, se ocultan el nombre y el mensaje. La vista previa muestra una línea del SMS o del mensaje LXMF. Toca la tarjeta e introduce el PIN para abrirlo.

<img src="docs/screens/es/lock-count.png" width="196" alt="Solo cantidades"> <img src="docs/screens/es/lock-lxmf.png" width="196" alt="Vista previa de LXMF">

**Desbloqueo**

El botón inferior alterna entre el teclado numérico y el completo. También puedes usar las teclas físicas. El control de emergencia está disponible con la pantalla bloqueada.

<img src="docs/screens/es/unlock-keyboard.png" width="196" alt="Contraseña"> <img src="docs/screens/es/unlock.png" width="196" alt="Teclado para el PIN">

**Comprobación del código**

El primer desbloqueo tras reiniciar puede tardar unos segundos. Cada intento fallido aumenta la espera hasta un máximo de cinco minutos. El contador de fallos se conserva al reiniciar.

<img src="docs/screens/es/unlock-check.png" width="202" alt="Comprobación del código">

#### Inicio y accesos rápidos

Desbloquea el dispositivo y toca **Abrir apps** en la pantalla de inicio. En **Aplicaciones**, toca un icono o pulsa la letra del recuadro. Usa `M` para Mensajes, `U` para Utilidades y `S` para Ajustes. La flecha superior izquierda vuelve al nivel anterior.

<img src="docs/screens/es/home.png" width="196" alt="Inicio y accesos rápidos"> <img src="docs/screens/es/apps.png" width="196" alt="Aplicaciones y atajos">

**Controles rápidos**

Toca la barra de estado para gestionar LTE, Wi-Fi, LoRa, GNSS, Bluetooth, sonido y luces. Cada toque en LTE cambia de modo. El icono SD indica el estado de la tarjeta. Ajusta la reproducción entre 0 y 100 % y la luz frontal entre 0 y 3. Las llamadas tienen su propio volumen.

<img src="docs/screens/es/quick-controls.png" width="202" alt="Controles rápidos">

**Invertir la pantalla**

Pulsa `Invertir` para intercambiar el blanco y el negro en la pantalla de tinta electrónica. El cambio también afecta al arranque, al teclado del PIN y a los juegos.

<img src="docs/screens/es/inverted.png" width="202" alt="Invertir la pantalla">

#### Teclado físico y táctil

El teclado en pantalla mantiene visible el campo activo. En el físico, usa `Shift` para las mayúsculas y `SYM` o `Alt` para los símbolos impresos. Puedes pulsar la tecla una vez o mantenerla presionada. Con `SYM + MIC` escribes un cero.

<img src="docs/screens/es/keyboard.png" width="196" alt="Teclado táctil"> <img src="docs/screens/es/keyboard-shift.png" width="196" alt="Mayúsculas">

**Números, puntuación y símbolos**

Pulsa `123` para ver cifras y signos de puntuación. Las páginas de símbolos incluyen corchetes, monedas y fracciones. Las flechas desplazan el cursor sin cerrar el teclado.

<img src="docs/screens/es/keyboard-numbers.png" width="182" alt="Cifras y signos"> <img src="docs/screens/es/keyboard-symbols.png" width="182" alt="Símbolos"> <img src="docs/screens/es/keyboard-more.png" width="182" alt="Más símbolos">

**Letras acentuadas**

Las páginas de acentos también incluyen mayúsculas. Cuando acabes de escribir, oculta el teclado para revisar el formulario antes de guardarlo.

<img src="docs/screens/es/keyboard-accents.png" width="196" alt="Acentos"> <img src="docs/screens/es/keyboard-capitals.png" width="196" alt="Mayúsculas acentuadas">

</details>

<details>
<summary><strong>02 · Teléfono, contactos y SMS</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#2-teléfono-contactos-y-sms)

[Historial de SMS](docs/guide.es.md#historial-de-sms) · [Llamadas con altavoz](docs/guide.es.md#llamadas-con-altavoz) · [Agenda compartida](docs/guide.es.md#agenda-compartida) · [Escribir un SMS](docs/guide.es.md#escribir-un-sms)

#### Historial de SMS

Abre **Mensajes → SMS** y elige una conversación. El MAX busca los SMS recibidos y enviados en la memoria interna y en la microSD, incluso en las páginas más antiguas. Para los SMS nuevos, recuerda cuáles has leído incluso después de reiniciar. Los antiguos sin estado de lectura aparecen como leídos. Necesitas los archivos originales y sus claves para leerlos. No se pueden recuperar los SMS eliminados o que nunca se guardaron.

#### Llamadas con altavoz

Introduce el número con el prefijo internacional y pulsa `Llamar`. Para las llamadas ordinarias, elige `LTE voz` o `LTE v+d`. Necesitas una SIM compatible y estar registrado en la red del operador.

<img src="docs/screens/es/phone.png" width="202" alt="Llamadas con altavoz">

**Llamadas recientes**

Abre `Recientes` para ver llamadas entrantes, salientes y perdidas. Cada entrada indica la hora o el día y la duración, cuando está disponible. Tócala para recuperar el número en el teclado de marcación.

<img src="docs/screens/es/recent-calls.png" width="202" alt="Llamadas recientes">

**Responder y usar el buzón**

Si el número está guardado, aparece el nombre del contacto. Puedes contestar, rechazar o elegir el buzón de voz. Esta última opción rechaza la llamada y depende del desvío por línea ocupada de tu operador.

<img src="docs/screens/es/incoming-call.png" width="202" alt="Responder y usar el buzón">

**Durante una llamada**

Comprueba el contacto o número y el tiempo transcurrido. Puedes silenciar el micrófono, ajustar el volumen del altavoz y colgar.

<img src="docs/screens/es/active-call.png" width="202" alt="Durante una llamada">

**Tonos DTMF**

Durante la llamada, pulsa `Teclas` para responder a un menú de voz. El teclado envía los tonos de los números, el asterisco y la almohadilla. Ocúltalo para volver a los controles de llamada.

<img src="docs/screens/es/dtmf.png" width="202" alt="Tonos DTMF">

#### Agenda compartida

Pulsa `Añadir` e introduce el nombre y al menos un dato de contacto. Puedes guardar un teléfono, una dirección LXMF de 32 dígitos hexadecimales o ambos en la misma ficha.

<img src="docs/screens/es/contacts.png" width="196" alt="Agenda"> <img src="docs/screens/es/new-contact.png" width="196" alt="Añadir un contacto">

**Ficha del contacto**

Los botones junto a cada dirección permiten llamar, enviar un SMS o abrir una conversación LXMF. Pulsa `Editar` para corregir el nombre, el teléfono o el destino de la red de malla.

<img src="docs/screens/es/contact.png" width="202" alt="Ficha del contacto">

**Elegir el canal**

En Mensajes, `X` abre los SMS y `R` abre el menú LoRa con LXMF y RRC. Para dispositivos cercanos tienes Chat BT y ESP-NOW. Los requisitos y la confirmación de entrega dependen del canal.

<img src="docs/screens/es/messaging.png" width="202" alt="Elegir el canal">

#### Escribir un SMS

Elige una conversación para continuar desde el último mensaje o pulsa `Nuevo`. Escribe el teléfono o elige un contacto. Tu operador puede leer los SMS ordinarios.

<img src="docs/screens/es/sms.png" width="196" alt="Bandeja de SMS"> <img src="docs/screens/es/sms-new.png" width="196" alt="Nuevo SMS">

**Longitud y coste de los SMS**

El contador tiene en cuenta la codificación GSM-7 o UCS-2. Algunos caracteres reducen la capacidad de cada segmento. jacceOS pide confirmación antes de enviar un SMS dividido y admite hasta ocho segmentos por envío.

<img src="docs/screens/es/sms-thread.png" width="202" alt="Longitud y coste de los SMS">

**Del mensaje a la agenda**

Abre la información del remitente para comprobar el número. Puedes llamar, abrir su ficha o guardarlo como contacto nuevo.

<img src="docs/screens/es/sms-info.png" width="196" alt="Datos del remitente"> <img src="docs/screens/es/sms-add.png" width="196" alt="Guardar remitente">

</details>

<details>
<summary><strong>03 · Mensajes privados y nodo LXMF</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#3-mensajes-privados-y-nodo-lxmf)

**Mensajes → LoRa**

Desde aquí accedes a mensajes directos, salas RRC y al panel del nodo. Reticulum funciona por LoRa sin SIM ni Internet o con una conexión IP configurada. Hace falta una ruta hasta el destino.

<img src="docs/screens/es/lora-messages.png" width="202" alt="Mensajes → LoRa"> <img src="docs/screens/es/ux-lora.png" width="202" alt="Conversaciones LoRa">

**Nombre LXMF**

Escribe el nombre que figurará en tus anuncios LXMF o deja el campo vacío para usar el del dispositivo. Comprueba la dirección completa del contacto por un medio de confianza.

<img src="docs/screens/es/lxmf-name.png" width="202" alt="Nombre LXMF">

#### Mensajes directos LXMF

Cada conversación muestra el remitente, la hora, una vista previa y los mensajes sin leer. Abre **Nodo LXMF** para consultar el estado de la red y pulsa **Anunciar** para publicar tu destino por las interfaces activas.

<img src="docs/screens/es/lxmf.png" width="202" alt="Mensajes directos LXMF">

**Elegir destinatario**

Pulsa `Nuevo` para ver tus contactos y los nodos detectados. Las direcciones abreviadas distinguen nombres iguales. Los saltos indican cuántos enlaces recorre la ruta.

<img src="docs/screens/es/lxmf-new.png" width="196" alt="Nuevo mensaje LXMF"> <img src="docs/screens/es/lxmf-heard.png" width="196" alt="Destinos detectados">

**Conversación y entrega**

Escribe y pulsa la flecha para enviar. Cada burbuja muestra la hora y los datos disponibles sobre transporte o entrega. Si se pierde la conexión, los mensajes en cola esperan a que haya una ruta.

<img src="docs/screens/es/lxmf-thread.png" width="202" alt="Conversación y entrega">

**Notas de voz LXMF**

Con el icono de audio junto al texto o la tecla `MIC` puedes grabar hasta 15 segundos. jacceOS comprime el audio con Codec2. Envía o descarta la grabación. Toca una nota recibida para escucharla. Cada nota viaja como mensaje.

<img src="docs/screens/es/keyboard-chat.png" width="196" alt="Botón de grabación"> <img src="docs/screens/es/lxmf-voice.png" width="196" alt="Nota lista para enviar">

**Dirección y privacidad**

Consulta la dirección LXMF completa en la ficha y guárdala en Contactos. Reticulum cifra el contenido de extremo a extremo. Un nodo de propagación disponible puede conservar el mensaje cifrado si el destinatario está desconectado.

<img src="docs/screens/es/lxmf-info.png" width="196" alt="Datos del destino LXMF"> <img src="docs/screens/es/lxmf-add.png" width="196" alt="Guardar contacto de la malla">

#### Panel del nodo

Consulta el último anuncio, las interfaces y la sincronización con el nodo de propagación. Puedes anunciarte, solicitar una sincronización y consultar el número de nodos detectados y rutas conocidas.

<img src="docs/screens/es/lxmf-node.png" width="202" alt="Panel del nodo">

**Nodos detectados**

Consulta la antigüedad y los saltos de cada anuncio. Si hay datos, verás la potencia recibida en dBm y la relación señal-ruido. PN identifica un nodo de propagación. Toca un destino para inspeccionarlo o guardarlo.

<img src="docs/screens/es/lxmf-peers.png" width="202" alt="Nodos detectados">

**Interfaces de red**

Comprueba la frecuencia, el ancho de banda y el estado de la radio. Revisa Wi-Fi, LTE y el nodo TCP para saber si Reticulum dispone también de una ruta IP.

<img src="docs/screens/es/interfaces.png" width="202" alt="Interfaces de red">

</details>

<details>
<summary><strong>04 · Salas RRC y chat de proximidad</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#4-salas-rrc-y-chat-de-proximidad)

[Conectarse al Chat RRC](docs/guide.es.md#conectarse-al-chat-rrc) · [Comandos y respuestas del hub](docs/guide.es.md#comandos-y-respuestas-del-hub) · [Retomar la lectura](docs/guide.es.md#retomar-la-lectura) · [Buscar un hub RRC](docs/guide.es.md#buscar-un-hub-rrc) · [Bluetooth de bajo consumo](docs/guide.es.md#bluetooth-de-bajo-consumo) · [Entrar en ESP-NOW](docs/guide.es.md#entrar-en-esp-now)

#### Conectarse al Chat RRC

1. Abre **Mensajes → LoRa → Chat RRC**. Elige un hub anunciado o introduce el destino del servicio RRC de 32 dígitos hexadecimales que te facilite el administrador. Para usar TCP, configura también el host y el puerto en **Conexiones → Reticulum → Reticulum por IP**.
2. Entra en las salas que quieras seguir. Por defecto, el MAX busca el servicio guardado primero por Wi-Fi, después por LTE y por último por LoRa. Respeta las radios habilitadas, la prioridad IP elegida, la desactivación de datos móviles y el silencio de radio.
3. Tras un reinicio o un corte, el MAX intenta restablecer la conexión y vuelve a entrar en las salas guardadas en cuanto es posible. El perfil energético influye en la espera entre intentos. Para entregar mensajes hacen falta una ruta y un servicio accesible.

**Salir** elimina una sala de la recuperación automática. **Desconectar** la suspende para toda la sesión. Una sesión RRC por TCP puede mantener activos los datos LTE con la pantalla bloqueada incluso en modo **Bajo demanda**.

#### Comandos y respuestas del hub

En **Mensajes → LoRa → Chat RRC**, abre una sala y elige **Más → Comandos**, o escribe `/help` y pulsa Intro. Elige `/who` para preguntar al hub quién está en la sala.

<img src="docs/screens/es/commands-menu.png" width="196" alt="Menú de comandos de la sala RRC"> <img src="docs/screens/es/commands-who.png" width="196" alt="Respuesta del hub a la consulta /who">

En **Más → Respuestas del hub** puedes recorrer todas las partes de la respuesta y leer los posibles errores. El hub puede reservar `/who` para los operadores. **Miembros conocidos** muestra a las personas que el MAX ha visto en la sala. Puede que ya hayan salido.

#### Retomar la lectura

En **Mensajes → LoRa** verás por separado cuántos mensajes tienes sin leer en **LXMF directo** y en **Chat RRC**. Abre **Chat RRC** y elige una sala con un número junto al nombre. La marca **Sin leer** señala dónde retomar la lectura.

<img src="docs/screens/es/lora-messages.png" width="182" alt="Menú LoRa con los contadores de LXMF y RRC"> <img src="docs/screens/es/ux-rooms.png" width="182" alt="Lista de salas con mensajes sin leer"> <img src="docs/screens/es/ux-room.png" width="182" alt="Historial de la sala con la marca Sin leer">

El MAX abre los mensajes guardados en la memoria interna incluso mientras se reconecta. El contador baja a medida que ves los mensajes en la pantalla desbloqueada. Si te saltas una página, sus mensajes siguen pendientes de lectura. La flecha hacia abajo te lleva al último mensaje y marca como leídos todos los anteriores de esa sala. Las respuestas de registro quedan en **Más → Respuestas del hub**. Al reconectar no aparecen avisos de historial local en el chat.

Pulsa **Mensajes anteriores** arriba o **Mensajes posteriores** abajo para cambiar de página. Si aparece **Historial no disponible**, pulsa **Reintentar**. El historial muestra los mensajes que el MAX ha recibido y guardado. Pueden faltar los que se enviaron durante una interrupción.

En **SMS** y **LXMF directo** puedes pasar de página con los mismos controles. Para leer un mensaje LXMF largo, pulsa **Mensaje completo** y después **Parte siguiente** o **Parte anterior**.

#### Buscar un hub RRC

Elige un hub anunciado en la malla. La lista muestra el transporte, los saltos y los hubs guardados. Toca uno para conectarte, guardarlo u olvidarlo.

<img src="docs/screens/es/rrc-usb.png" width="202" alt="Buscar un hub RRC">

**Conectar por dirección**

Si el hub no aparece, pide a su responsable el destino del servicio RRC de 32 dígitos hexadecimales. El host y el puerto de transporte TCP se configuran aparte en Reticulum por IP.

<img src="docs/screens/es/rrc-usb-address.png" width="202" alt="Conectar por dirección">

**Alias y conexión**

Elige el nombre que verán los demás en la sala. El panel del hub permite cambiar de destino o desconectarte. Si te desconectas, sales de todas las salas hasta que vuelvas a conectar.

<img src="docs/screens/es/rrc-hub.png" width="196" alt="Elegir hub"> <img src="docs/screens/es/rrc-nickname.png" width="196" alt="Alias RRC">

**Directorio de salas**

Tras conectarte, actualiza la lista de todas las salas para consultar el directorio del hub. Tus salas muestran las conversaciones y el número de mensajes sin leer. Los participantes y quien gestiona el hub pueden leer lo que publicas.

<img src="docs/screens/es/rrc-rooms.png" width="196" alt="Directorio"> <img src="docs/screens/es/rrc-connected.png" width="196" alt="Hub RRC conectado">

**Entrar, escribir y salir**

Puedes entrar por nombre sin consultar el directorio. Si el nombre es nuevo, el hub podría crear una sala. Respeta el límite de bytes. Salir conserva el historial local. Si lo borras, las copias de los demás permanecen intactas.

<img src="docs/screens/es/rrc-join.png" width="196" alt="Entrar por nombre"> <img src="docs/screens/es/rrc-chat.png" width="196" alt="Conversación en la sala #rrc">

#### Bluetooth de bajo consumo

En Conexiones encontrarás el interruptor BLE y un acceso a Chat BT. La radio permite intercambiar datos. El MAX no admite auriculares ni micrófonos Bluetooth.

<img src="docs/screens/es/bluetooth.png" width="202" alt="Bluetooth de bajo consumo">

**Chat BT experimental**

Elige un nombre, busca dispositivos cercanos y compara los códigos de seis cifras. Acepta el emparejamiento solo si coinciden. Al salir o bloquear el MAX se cierra la sesión.

<img src="docs/screens/es/bluetooth-chat.png" width="196" alt="Buscar dispositivos"> <img src="docs/screens/es/bluetooth-name.png" width="196" alt="Nombre Bluetooth">

**Emparejar y enviar archivos**

El simulador muestra el emparejamiento, el chat y la selección de archivos. El protocolo conecta dos equipos y admite mensajes de hasta 120 bytes según el enlace y archivos de hasta 4 KiB. La tarjeta usa `/jacce/bt-outbox/` para envíos y `/jacce/bt-inbox/` para archivos aceptados.

<img src="docs/screens/es/bluetooth-pair.png" width="182" alt="Código de emparejamiento"> <img src="docs/screens/es/bluetooth-conversation.png" width="182" alt="Chat simulado"> <img src="docs/screens/es/bluetooth-files.png" width="182" alt="Selector de archivos">

#### Entrar en ESP-NOW

Activa el Wi-Fi en equipos compatibles que usen el mismo canal de radio. Elige un nombre e introduce la misma clave aleatoria de 128 bits en los dos equipos con 32 dígitos hexadecimales. La sala funciona sin Internet.

<img src="docs/screens/es/esp-now.png" width="182" alt="Activar Wi-Fi"> <img src="docs/screens/es/esp-now-name.png" width="182" alt="Nombre en ESP-NOW"> <img src="docs/screens/es/esp-now-key.png" width="182" alt="Clave de la sala">

**Sala ESP-NOW**

Los mensajes admiten hasta 160 bytes. Cualquiera que conozca la clave puede escribir con cualquier nombre. Se guardan en memoria hasta 12 líneas y se borran al salir. No hay reenvío entre nodos ni acuse de recibo.

<img src="docs/screens/es/esp-now-chat.png" width="202" alt="Sala ESP-NOW">

#### BitchX · IRC   /   BitchR · RRC

Abre **BitchX** para IRC. Usa `/server +irc.example.org 6697 fox` para activar TLS. Sustituye el servidor y el apodo por los tuyos y entra con `/join #radio`. Consulta los comandos con `/help`.

Para RRC abre **BitchR** y elige un hub y una sala. Vuelve al hub con `/window 1` y revisa los mensajes pendientes con `/queue`.

| BitchX · IRC | Comando IRC | BitchR · RRC | Sala RRC |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/es/bitchx.png" width="174" alt="BitchX · IRC"> | <img src="docs/screens/es/bitchx-input.png" width="174" alt="Comando IRC"> | <img src="docs/screens/es/bitchr.png" width="174" alt="BitchR · RRC"> | <img src="docs/screens/es/bitchr-chat.png" width="174" alt="Sala RRC"> |

</details>

### Aplicaciones y herramientas

<details>
<summary><strong>05 · Utilidades, alarmas y agenda</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#5-utilidades-alarmas-y-agenda)

[Ocho alarmas independientes](docs/guide.es.md#ocho-alarmas-independientes) · [Calendario](docs/guide.es.md#calendario) · [Notas de texto](docs/guide.es.md#notas-de-texto)

**Utilidades**

Pulsa `U` en Inicio para abrir la calculadora, la agenda, las notas, los mapas, el lector de noticias y las alarmas. Aquí también funcionan las letras junto a los iconos.

<img src="docs/screens/es/utilities.png" width="202" alt="Utilidades">

#### Ocho alarmas independientes

Antes de guardar una alarma, comprueba la fecha, la hora local y la zona horaria. Ajusta hora y minuto, elige una vez o a diario y selecciona una melodía. Toca una alarma guardada para modificarla, desactivarla o borrarla.

<img src="docs/screens/es/alarms.png" width="196" alt="Lista de alarmas"> <img src="docs/screens/es/alarm.png" width="196" alt="Configurar alarma">

**Sonido de alarma desde microSD**

En `Tono` → `Archivo de audio`, elige un MP3 o WAV PCM compatible de la microSD. Selecciona un tono de reserva por si falta la tarjeta o falla la reproducción.

<img src="docs/screens/es/alarm-file.png" width="182" alt="Sin tarjeta"> <img src="docs/screens/es/alarm-audio.png" width="182" alt="Elegir sonido"> <img src="docs/screens/es/alarm-custom.png" width="182" alt="Melodía de reserva">

**Posponer o detener**

Pospón la alarma nueve minutos o detenla. Incluso en reposo o con la pantalla bloqueada, puede interrumpir la reproducción, la grabación y SSH, anular el silencio y subir el volumen temporalmente al 75 % como mínimo. Durante una llamada vibra si la vibración está activa. No suena con el equipo apagado. Prueba antes la alarma en tu MAX.

<img src="docs/screens/es/alarm-ringing.png" width="202" alt="Posponer o detener">

**Calculadora científica**

Escribe expresiones con paréntesis y potencias. Pulsa `SCI` para usar raíces, logaritmos, constantes y trigonometría. Alterna entre grados y radianes con `DEG` y `RAD`. En grados, `sin(30)+2^3` da 8,5.

<img src="docs/screens/es/calculator.png" width="196" alt="Calculadora"> <img src="docs/screens/es/calculator-expression.png" width="196" alt="Expresión científica">

#### Calendario

La semana empieza el lunes. Usa las flechas para cambiar de mes y `-1 año` o `+1 año` para cambiar de año. Toca el nombre del mes para elegir mes y año, o `Hoy` para volver a la fecha actual.

<img src="docs/screens/es/calendar.png" width="196" alt="Vista mensual"> <img src="docs/screens/es/calendar-jump.png" width="196" alt="Ir a una fecha">

**Vincular un evento a una tarea**

Toca una fecha para guardar un evento local de hasta 96 caracteres. Se admite uno por día. Marca `Mostrar también en Tareas` para añadirlo a la lista con su fecha. Al completarlo se actualiza el mismo evento.

<img src="docs/screens/es/calendar-event.png" width="196" alt="Casilla para tareas"> <img src="docs/screens/es/calendar-tasks.png" width="196" alt="Tarea vinculada">

**Tareas sin fecha**

En Tareas, toca `Nuevo` para añadir una tarea sin fecha límite. Puedes guardar hasta 64 tareas de 120 caracteres cada una. Marca la casilla para completarla. Toca el texto para editarla o pulsa `Eliminar` en la pantalla de edición.

<img src="docs/screens/es/task-editor.png" width="196" alt="Crear una tarea"> <img src="docs/screens/es/task-list.png" width="196" alt="Tarea independiente">

#### Notas de texto

Guarda hasta 64 notas locales de 120 caracteres cada una. Toca una nota para editarla. Abre `Notas de voz` al principio de la lista para grabar o escuchar un audio.

<img src="docs/screens/es/notes.png" width="196" alt="Lista de notas"> <img src="docs/screens/es/note-editor.png" width="196" alt="Editor">

**Grabaciones locales**

Inserta una microSD, permite el uso del micrófono y pulsa `Grabar`. Cada grabación dura hasta cinco minutos y se guarda en `/Voice/` como WAV PCM mono a 8 kHz. Puedes escucharla aunque desactives la grabación. Estos archivos se guardan aparte de los mensajes LXMF.

<img src="docs/screens/es/voice-notes.png" width="196" alt="Grabadora"> <img src="docs/screens/es/voice-notes-sd.png" width="196" alt="Tarjeta necesaria">

</details>

<details>
<summary><strong>06 · Mapas, noticias, música y lectura</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#6-mapas-noticias-música-y-lectura)

[Mapas sin conexión](docs/guide.es.md#mapas-sin-conexión) · [Multimedia](docs/guide.es.md#multimedia) · [Biblioteca](docs/guide.es.md#biblioteca)

**Posición local**

En Utilidades → Navegación activa `GNSS` y luego `GPS local` para esta sesión. Verás la latitud y la longitud cuando el receptor obtenga una posición válida. Puedes consultar los mapas de la microSD sin señal de satélite.

<img src="docs/screens/es/navigation.png" width="196" alt="Activar GPS"> <img src="docs/screens/es/gps.png" width="196" alt="Coordenadas">

#### Mapas sin conexión

Abre un mapa monocromo PBM P4 de hasta 224 × 240 píxeles. Para marcar la posición usa una proyección equirrectangular con el norte arriba. Junto a `map.pbm` coloca `map.pbm.bounds` con los límites oeste, sur, este y norte en grados decimales separados por espacios.

<img src="docs/screens/es/map.png" width="196" alt="Mapa PBM"> <img src="docs/screens/es/gps-map.png" width="196" alt="Posición simulada">

**Lector RSS y Atom**

Guarda la URL directa de la fuente como favorita. Tócala para actualizar por Wi-Fi o LTE. Selecciona un titular para leer el resumen y el enlace. El lector admite 16 favoritos y 32 entradas por fuente.

<img src="docs/screens/es/rss.png" width="196" alt="Lector RSS y Atom"> <img src="docs/screens/es/rss-add.png" width="196" alt="Añadir fuente">

#### Multimedia

Pulsa `E` en Inicio. En Multimedia, `P` abre el reproductor de la microSD, `S` la radio por Internet y `L` la biblioteca. Solo la radio por Internet necesita una conexión IP.

<img src="docs/screens/es/media.png" width="202" alt="Multimedia">

**Reproductor local**

Explora las carpetas, abre una pista y pulsa el botón de reproducción. Admite MP3 y WAV PCM de 16 bits, en mono o estéreo, de 8 a 48 kHz. Detén la reproducción en la misma pantalla.

<img src="docs/screens/es/player.png" width="196" alt="Elegir pista"> <img src="docs/screens/es/playback.png" width="196" alt="Reproducción local">

**Radio por Internet**

Guarda una URL HTTP o HTTPS directa de una emisión MP3. Si el enlace abre la web de la emisora, busca la dirección de la emisión de audio. No se admiten redirecciones, listas de reproducción, AAC ni HLS.

<img src="docs/screens/es/radio.png" width="196" alt="Radio por Internet"> <img src="docs/screens/es/radio-add.png" width="196" alt="Añadir emisora">

**Emisoras y títulos**

Guarda hasta 16 emisoras favoritas. Cuando hay metadatos ICY, verás el título, la emisora y la tasa de bits. El contador indica los bytes recibidos durante la sesión.

<img src="docs/screens/es/radio-favorites.png" width="196" alt="Emisoras guardadas"> <img src="docs/screens/es/radio-playing.png" width="196" alt="Metadatos y tráfico">

#### Biblioteca

Lee texto, código fuente Markdown, CSV, registros e imágenes PBM. Explora ZIP y EPUB y lee como texto los archivos TXT, HTML o XHTML de hasta 8 KiB. Prepara las páginas de los PDF en el ordenador con [`scripts/prepare-document.py`](scripts/prepare-document.py).

<img src="docs/screens/es/library.png" width="196" alt="Biblioteca"> <img src="docs/screens/es/reader.png" width="196" alt="Lector de texto">

</details>

<details>
<summary><strong>07 · Archivos, movimiento, PING, TRACEROUTE y SSH</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#7-archivos-movimiento-ping-traceroute-y-ssh)

[Herramientas y radio por Internet](docs/guide.es.md#herramientas-y-radio-por-internet) · [PING](docs/guide.es.md#ping) · [Explorar las unidades del MAX](docs/guide.es.md#explorar-las-unidades-del-max) · [Podómetro](docs/guide.es.md#podómetro) · [Conexión SSH-2](docs/guide.es.md#conexión-ssh-2)

#### Herramientas y radio por Internet

- **PING** envía cinco solicitudes ICMP a un equipo. Muestra las respuestas, la pérdida de paquetes y los tiempos mínimo, medio y máximo de ida y vuelta.
- **TRACEROUTE** sigue la ruta hasta un destino IPv4. Muestra la dirección y el tiempo de respuesta de cada router que conteste, hasta un máximo de 30 saltos.
- Abre **Multimedia → Radio web** para escuchar una emisora. Para añadir una, consulta [Multimedia](docs/guide.es.md#multimedia).

Abre **Herramientas** y pulsa **P** para PING o **T** para TRACEROUTE. Ambas aplicaciones usan la conexión Wi-Fi o LTE activa.

<img src="docs/screens/es/tools.png" width="158" alt="Herramientas"> <img src="docs/screens/es/ping.png" width="158" alt="PING"> <img src="docs/screens/es/traceroute.png" width="158" alt="TRACEROUTE"> <img src="docs/screens/es/stream-icy.png" width="158" alt="Radio por Internet">

#### PING

Introduce un host o una dirección IPv4 y pulsa `Iniciar`. Cada fila indica el tiempo de ida y vuelta en milisegundos. RX/TX compara las respuestas recibidas con las peticiones enviadas.

<img src="docs/screens/es/ping.png" width="202" alt="PING">

**TRACEROUTE**

Indica el destino e inicia el rastreo. Un asterisco marca un salto que no respondió a tiempo. Los siguientes aún pueden responder. El signo de exclamación indica un destino inalcanzable.

<img src="docs/screens/es/traceroute.png" width="202" alt="TRACEROUTE">

#### Explorar las unidades del MAX

Abre Herramientas → Archivos y toca `Unidad` para cambiar entre microSD e Interna. La lista muestra hasta 24 entradas por página. Toca una carpeta para abrirla y `Carpeta superior` para subir un nivel.

<img src="docs/screens/es/tools.png" width="196" alt="Herramientas"> <img src="docs/screens/es/files.png" width="196" alt="Explorador de archivos">

**Nueva carpeta**

Ve al directorio donde quieras crearla, pulsa `Nueva carpeta` y escribe un nombre. Organiza grabaciones, documentos y mapas sin extraer la tarjeta.

<img src="docs/screens/es/new-folder.png" width="202" alt="Nueva carpeta">

**Vista previa y borrado**

Abre un documento para ver su contenido. Toca `Avanzado` para renombrar, copiar o eliminar el archivo. El borrado requiere confirmación. La carpeta reservada `/jacce/` queda fuera del explorador.

<img src="docs/screens/es/file-actions.png" width="196" alt="Acciones del archivo"> <img src="docs/screens/es/file-preview.png" width="196" alt="Vista previa">

**Extraer un archivo**

La Biblioteca muestra el contenido de cada archivo comprimido. Para extraer una entrada ve a Herramientas → Archivos. Selecciona una entrada sin comprimir o Deflate de hasta 8 KiB en un ZIP o EPUB e indica una ruta libre. No se admiten archivos cifrados ni ZIP64.

<img src="docs/screens/es/archive.png" width="202" alt="Extraer un archivo">

**Renombrar, mover y copiar**

Usa `Renombrar` para cambiar el nombre o mover el archivo dentro de la misma unidad. Para pasarlo a otra unidad, elige `Copiar`. Empieza la ruta con `/` para la microSD o `int:/` para la memoria interna. Elige un nombre libre y verifica la copia antes de borrar el original.

<img src="docs/screens/es/rename.png" width="196" alt="Ruta al renombrar"> <img src="docs/screens/es/copy.png" width="196" alt="Ruta de la copia">

#### Podómetro

Elige una meta de 1000 a 20 000 pasos. Puedes pausar y reanudar el conteo sin perder el total. En `Avanzado` puedes poner el contador a cero.

<img src="docs/screens/es/steps.png" width="202" alt="Podómetro">

**Activación por movimiento**

La activación por movimiento funciona aunque el podómetro esté en pausa. Para recibir avisos de caídas, configura primero un destinatario de SMS o LXMF en Ajustes → Alertas y SOS → Emergencia. Vuelve a Podómetro → Avanzado, toca `Detectar caídas` y confirma.

<img src="docs/screens/es/motion.png" width="202" alt="Activación por movimiento">

#### Conexión SSH-2

Introduce el servidor, el usuario y la contraseña. Para cambiar el puerto 22, abre `Avanzado`. Verifica la huella SHA256 de la clave del servidor con una fuente de confianza antes de introducirla. Si la huella no coincide, MAX se detiene antes de enviar la contraseña. Consulta al administrador del servidor antes de volver a intentarlo.

<img src="docs/screens/es/ssh.png" width="196" alt="Datos de conexión"> <img src="docs/screens/es/ssh-fingerprint.png" width="196" alt="Huella del servidor">

**Terminal por líneas**

Envía una línea cada vez y lee el resultado. `Interrumpir` equivale a Ctrl+C. La sesión puede terminar al salir, bloquear el MAX, recibir una llamada o sonar una alarma. El cliente usa autenticación por contraseña y carece de SFTP y aplicaciones gráficas de terminal.

<img src="docs/screens/es/ssh-terminal.png" width="202" alt="Terminal por líneas">

</details>

<details>
<summary><strong>08 · Juegos y puntuaciones</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#8-juegos-y-puntuaciones)

#### Menú de juegos

Abre Juegos y elige un título. Durante la partida, `B` activa o desactiva la música y `M` los efectos. La barra espaciadora pausa y reanuda el juego.

<img src="docs/screens/es/games.png" width="202" alt="Menú de juegos">

**Trail**

Usa `W A S D` para recoger señales. Cada señal alarga el rastro y deja menos espacio para girar. Evita los bordes y tu propio rastro.

<img src="docs/screens/es/trail.png" width="202" alt="Trail">

**Rebound**

Lanza la pelota con `W` o Intro. Mueve la pala con `A` y `D` para dirigir la pelota hacia los objetivos. Vigila las vidas restantes y pulsa `S` para pausar.

<img src="docs/screens/es/rebound.png" width="202" alt="Rebound">

**Stack**

Desplaza la pieza con `A D` y gírala con `P L`. Pulsa `S` para bajar un paso o `W` para dejarla caer. Con `O` o `H` la reservas. Completa filas para liberar espacio.

<img src="docs/screens/es/stack.png" width="202" alt="Stack">

#### Pausa y salida

La tecla táctil izquierda pausa el juego y pide confirmación para salir. Pulsa una tecla para reanudar. Si confirmas, pierdes la partida actual.

<img src="docs/screens/es/pause.png" width="202" alt="Pausa y salida">

**Récords locales**

Cada juego guarda las diez mejores puntuaciones. Si entras en la clasificación, escribe tres letras o cifras antes de empezar otra partida.

<img src="docs/screens/es/trail-scores.png" width="196" alt="Récords de Trail"> <img src="docs/screens/es/stack-scores.png" width="196" alt="Récords de Stack">

</details>

### Dispositivo y redes

<details>
<summary><strong>09 · Ajustes, USB y autonomía</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#9-ajustes-usb-y-autonomía)

[Perfiles de energía](docs/guide.es.md#perfiles-de-energía) · [Elegir el modo USB](docs/guide.es.md#elegir-el-modo-usb) · [Instalar o actualizar desde el navegador](docs/guide.es.md#instalar-o-actualizar-desde-el-navegador) · [Configurar el MAX desde el navegador](docs/guide.es.md#configurar-el-max-desde-el-navegador) · [Transferir archivos por USB](docs/guide.es.md#transferir-archivos-por-usb) · [Buscar un ajuste](docs/guide.es.md#buscar-un-ajuste) · [Zona horaria y GNSS](docs/guide.es.md#zona-horaria-y-gnss) · [Respuesta de las teclas](docs/guide.es.md#respuesta-de-las-teclas) · [Autorizar la configuración USB](docs/guide.es.md#autorizar-la-configuración-usb) · [Iluminación y refresco](docs/guide.es.md#iluminación-y-refresco) · [Reiniciar y apagar](docs/guide.es.md#reiniciar-y-apagar)

#### Perfiles de energía

En **Ajustes → Gestión de energía → Perfil energético**, elige **Ahorro máximo** para reducir las comprobaciones opcionales y la actividad en segundo plano conservando las radios seleccionadas. En reposo, la CPU puede bajar a 40 MHz si los periféricos lo permiten. **Equilibrado** es el perfil predeterminado. **Rendimiento** da prioridad a la rapidez de respuesta.

Selecciona **LTE datos** o **LTE v+d** para acceder a **Gestión de energía → Actividad en segundo plano → Datos móviles**. Elige **Bajo demanda** para conectarte cuando lo necesites. **Siempre activo** consume más batería. Si solo necesitas llamadas y SMS, elige **LTE voz** en los controles rápidos. En **Gestión de energía → Avanzado** puedes consultar la corriente y la carga restante. El registro de la microSD permite [comparar el consumo en tu MAX](docs/energy.md) (en italiano). La autonomía real depende de la red y las aplicaciones.

En **Herramientas → Podómetro**, toca **Detener conteo** para conservar el total actual. Para apagar el sensor por completo, desactiva también la activación por movimiento y la detección de caídas en **Avanzado**. Así también se desactivan las alertas automáticas de caídas.

<img src="docs/screens/es/energy.png" width="158" alt="Gestión de energía"> <img src="docs/screens/es/energy-profiles.png" width="158" alt="Perfil energético"> <img src="docs/screens/es/steps-stopped.png" width="158" alt="Podómetro detenido"> <img src="docs/screens/es/energy-help.png" width="158" alt="Ayuda">

#### Elegir el modo USB

<img src="docs/screens/es/usb-choice.png" width="196" alt="Solo carga, Serie y Almacenamiento"> <img src="docs/screens/es/usb-settings.png" width="196" alt="Modo predeterminado, espera y acceso a archivos">

El MAX muestra el selector cuando detecta alimentación en el puerto USB, incluso al conectar un cargador de pared. Puedes dejar el MAX bloqueado para cargarlo. Para transferir datos, usa un ordenador de confianza y un cable de datos.

En **Ajustes → Dispositivo y teclas → Configuración USB** puedes ajustar el comportamiento del MAX al conectarlo. Usa **Elegir modo USB** para volver a abrir el selector.

- En **Modo predeterminado**, lee el aviso de seguridad y confirma si quieres que el MAX active **Serie** o **Almacenamiento** por defecto. Con el MAX desbloqueado, el ordenador podría acceder automáticamente al puerto o a los archivos al terminar la cuenta atrás.
- **Espera USB** tiene un valor inicial de 10 segundos. Elige entre 1 y 120 segundos o indica **0** para mantener abierto el selector sin cuenta atrás ni selección automática.
- En **Acceso a archivos** puedes exigir el código de desbloqueo o una contraseña USB independiente para **Almacenamiento**, o desactivar esta comprobación adicional. Si la activas, se aplica incluso al terminar la cuenta atrás. Para cambiar la protección necesitas el código de desbloqueo. Usa de 6 a 64 caracteres ASCII imprimibles para la contraseña independiente, con al menos dos caracteres distintos y sin espacios al principio ni al final. El control de acceso USB no cifra los archivos.

**Si el MAX está bloqueado, tanto Serie como Almacenamiento requieren que lo desbloquees con el PIN, incluso al terminar la cuenta atrás.** Al bloquear el MAX se cierra la configuración del navegador. El puerto serie autorizado sigue activo hasta que desconectes el cable o el puerto deje de suministrar energía. La [conexión LTE compartida](docs/USB-LTE.md) y el [mantenimiento del módem](docs/baseband-cli.md) se activan por separado en el MAX desbloqueado.

El cargador de arranque de la ROM del ESP32-S3 funciona independientemente de jacceOS. Al reiniciar, el ordenador puede detectar brevemente un puerto USB. Para iniciar el cargador de arranque, mantén pulsado **BOOT**, pulsa y suelta **RESET** y suelta **BOOT**.

#### Instalar o actualizar desde el navegador

1. En un ordenador de confianza, abre la [página USB](https://shapeless-knt.github.io/jacce/#es) con un navegador compatible con Web Serial. Pulsa **Instalar o actualizar**. Comprueba en la propia placa que sea un **T-Deck MAX con módem A7682E**. La conexión USB identifica el chip. Confirma el modelo y elige la operación.
   - **Actualización de la aplicación** conserva los ajustes, las claves y los archivos. Requiere una aplicación jacceOS reconocida y la partición `app0` activa y estable.
   - **Instalación completa** borra los 16 MiB de memoria flash interna, incluso si jacceOS ya está instalado. Sin las claves podrías perder el acceso a los archivos cifrados de la microSD. Si la memoria flash está vacía o contiene otro firmware, es la única opción disponible.
2. Mantén la batería conectada. Guarda aparte los datos de la microSD, cierra los monitores serie y conecta el MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**. Pulsa **Conectar y comprobar** y selecciona el puerto USB Serial/JTAG del ESP32. La comprobación reinicia el MAX e interrumpe temporalmente las llamadas y los mensajes.
3. Antes de escribir, pulsa **Guardar y verificar copia**. La copia privada de los 16 MiB de memoria flash puede contener claves y contraseñas. Si el navegador descarga el archivo, vuelve a seleccionarlo cuando se te pida para verificarlo en el ordenador.
4. Revisa la operación elegida. Para actualizar, pulsa **Actualizar solo la aplicación**. La instalación completa requiere dos confirmaciones. Pulsa **Lo entiendo, continuar**, escribe `MAX` y pulsa **Borrar toda la memoria flash e instalar** solo si quieres eliminar todos los datos internos.
5. Mantén el cable conectado hasta terminar la verificación. La página comprueba la huella SHA-256 antes de la escritura y vuelve a leer los datos escritos. Si falla la verificación, detente y lee el motivo. Tras el reinicio, comprueba la versión en **Ajustes → Acerca de** y elige **Serie** para configurar el MAX.

#### Configurar el MAX desde el navegador

1. Elige **Configurar**. Rellena solo las secciones que quieras cambiar, incluso antes de conectar el dispositivo. **Comprobar ajustes** revisa el formato en el ordenador. El navegador no lee los ajustes guardados en el MAX. Usa la versión 0.5c para acceder a todos los campos.
2. Puedes añadir una red Wi-Fi por envío y configurar los servicios LTE, el perfil de energía, los sensores, la pantalla, las teclas y los avisos. En **Reticulum y chat RRC** indica el host y el puerto TCP, los datos IFAC si hacen falta y el destino RRC de 32 dígitos hexadecimales. **Eliminar** borra el IFAC solo de la interfaz elegida. En **LoRa** encontrarás los ajustes de radio y su propio IFAC.
3. Desbloquea el MAX y elige **Serie**. Pulsa **Conectar T-Deck MAX** en el navegador y selecciona el puerto. En el MAX, abre **Ajustes → Dispositivo y teclas → Configuración USB → Iniciar → Sí**.
4. Cuando el MAX esté listo, pulsa **Enviar configuración**. Revisa los cambios en el dispositivo y toca **Aplicar** antes de que transcurran dos minutos desde que pulsaste **Iniciar**. Pulsa **Cancelar** para descartarlos. Los ajustes se transfieren por cable con `JACCE-CONFIG/1`. Gestiona el PIN, el acceso a las unidades, la antena y la activación de avisos de caídas en el MAX.

#### Transferir archivos por USB

> **El modo Almacenamiento reinicia el MAX y suspende la telefonía y las aplicaciones.** Puedes perder llamadas durante las transferencias.

Desbloquea el MAX, elige **Almacenamiento** e introduce la contraseña si se solicita. Tras el reinicio, el ordenador detecta las unidades disponibles mediante USB Mass Storage. Puedes copiar, crear, renombrar y eliminar archivos y carpetas desde el gestor de archivos del ordenador.

Sin tarjeta, el ordenador solo ve **jacce Internal**. Si el MAX reconoce la tarjeta, también aparece **jacce microSD**. El ordenador puede mostrar las etiquetas de los volúmenes en lugar de los nombres USB. El MAX conserva las etiquetas FAT existentes. Para cambiar de tarjeta, vuelve primero a **Solo carga**. Sustituye la microSD con el cable desconectado, vuelve a conectar el MAX y elige **Almacenamiento** de nuevo.

| Unidad | Contenido |
| --- | --- |
| **jacce Internal** | Volumen FAT12 persistente para archivos personales. Puede estar vacío aunque ya tengas mensajes en el MAX. Los ajustes, las claves y las bases de datos privadas se guardan por separado. El MAX necesita al menos 2,125 MiB libres para crear el volumen la primera vez. Su capacidad varía entre 0,5 y 4 MiB según el espacio disponible. Tras el reinicio abre **Archivos → Unidad → Interna**. |
| **jacce microSD** | La tarjeta completa, incluidos los archivos de las aplicaciones. Insértala antes de conectar el cable y usa un formato compatible con el MAX y el ordenador. El MAX conserva el formato y la etiqueta originales. Si el ordenador propone formatear la tarjeta, cancela y comprueba la tarjeta. |

<img src="docs/screens/es/drive-single.png" width="196" alt="Solo memoria interna"> <img src="docs/screens/es/drive-double.png" width="196" alt="Memoria interna y microSD">

**Para terminar la transferencia**, espera a que finalice la escritura y expulsa de forma segura **todas** las unidades del MAX desde el ordenador. Si hay dos unidades, puedes expulsar una y seguir usando la otra. Cuando el MAX confirma al ordenador la expulsión de la última unidad, se reinicia en **Solo carga**. Puedes dejar el cable conectado. El selector USB permanece cerrado durante esta conexión aunque hayas elegido **Almacenamiento** como opción predeterminada. Para volver a abrirlo, ve a **Configuración USB → Elegir modo USB**.

Algunos ordenadores completan la expulsión sin enviar el comando al MAX. Si la pantalla de **Almacenamiento** sigue abierta, desconecta el USB **solo cuando** el ordenador confirme que puedes retirar todas las unidades con seguridad.

[Detalles de almacenamiento](docs/T-Deck-MAX.md#file-e-modalità-usb).

#### Buscar un ajuste

En Inicio pulsa `S` y después `Buscar`. Escribe una palabra como «hora», «fuente» o «PIN» para ir a la página correspondiente. El botón `?` abre la ayuda de la pantalla.

<img src="docs/screens/es/settings.png" width="196" alt="Menú de ajustes"> <img src="docs/screens/es/settings-search.png" width="196" alt="Búsqueda">

**Idioma**

Elige español, italiano o inglés. El cambio se aplica al instante y queda guardado. El buscador de ajustes reconoce las etiquetas del idioma seleccionado.

<img src="docs/screens/es/language.png" width="196" alt="Elegir idioma"> <img src="docs/screens/es/language-help.png" width="196" alt="Ayuda sobre el idioma de los menús">

**Nombre y accesos rápidos**

En `Dispositivo y teclas` elige un nombre de hasta 16 caracteres. LXMF, RRC, Chat BT y ESP-NOW lo usan si no defines otro en la aplicación. Puedes ocultar las letras de acceso rápido de los iconos.

<img src="docs/screens/es/device.png" width="196" alt="Dispositivo y teclas"> <img src="docs/screens/es/device-name.png" width="196" alt="Nombre del dispositivo">

#### Zona horaria y GNSS

Elige la zona horaria local para el calendario y las alarmas. Activa GNSS para ajustar el reloj mediante los satélites. Si el MAX se queda sin alimentación, comprueba la hora antes de programar una alarma.

<img src="docs/screens/es/clock.png" width="196" alt="Fecha y hora"> <img src="docs/screens/es/time-zone.png" width="196" alt="Zona horaria">

**Ajuste manual de la hora**

Sin red ni señal de satélite, introduce año, mes, día, hora y minuto en formato local de 24 horas. Si están activos, GNSS y NTP pueden corregir el reloj.

<img src="docs/screens/es/clock-entry.png" width="202" alt="Ajuste manual de la hora">

**Hora de red**

Activa NTP automático, comprueba la sincronización y elige un servidor por nombre o IPv4. Puedes restablecer `pool.ntp.org`. Se usa la conexión IP activa sin iniciar LTE solo para ajustar el reloj. NTP funciona sin autenticación.

<img src="docs/screens/es/ntp.png" width="196" alt="Hora de red"> <img src="docs/screens/es/ntp-server.png" width="196" alt="Servidor NTP">

#### Respuesta de las teclas

Configura por separado la vibración y el sonido de las teclas y controles. Los perfiles de notificación son independientes. Pulsa `Restaurar valores` para recuperar las funciones originales de los botones.

<img src="docs/screens/es/keys.png" width="196" alt="Teclas"> <img src="docs/screens/es/keys-reset.png" width="196" alt="Restaurar valores">

**Botón lateral BOOT**

Con el MAX desbloqueado, una pulsación puede bloquearlo, volver a Inicio o no hacer nada. Con la pantalla bloqueada muestra u oculta el teclado del PIN. Cinco pulsaciones rápidas siempre abren el panel de emergencia.

<img src="docs/screens/es/side-key.png" width="196" alt="Asignar botón lateral"> <img src="docs/screens/es/keys-help.png" width="196" alt="Uso de BOOT">

**Tres teclas táctiles**

Personaliza el corazón, el círculo y la tecla Intro. Puedes volver, ir a Inicio, ejecutar la acción principal, cambiar de página, abrir LXMF, consultar el nodo, sincronizar, bloquear o grabar una nota. Elige `Ninguna` para desactivar una tecla.

<img src="docs/screens/es/left-key.png" width="182" alt="Tecla izquierda"> <img src="docs/screens/es/center-key-lxmf.png" width="182" alt="Tecla central"> <img src="docs/screens/es/right-key-voice.png" width="182" alt="Nota de voz con la tecla derecha">

**Encendido y reinicio**

El botón de encendido actúa sobre el circuito de alimentación. RST reinicia el equipo y tiene una función fija. Mantén BOOT pulsado al reiniciar para entrar en el modo de descarga del firmware.

<img src="docs/screens/es/keys-reset-help.png" width="202" alt="Encendido y reinicio">

#### Autorizar la configuración USB

Conecta un ordenador de confianza, desbloquea el MAX y elige `Serie`. Selecciona el puerto en el navegador. En el MAX abre Dispositivo y teclas → Configuración USB. Pulsa `Iniciar` y confirma. La ventana de recepción dura dos minutos y admite una sola configuración.

<img src="docs/screens/es/usb-settings.png" width="196" alt="Configuración USB"> <img src="docs/screens/es/usb-consent.png" width="196" alt="Autorización">

**Revisar y aplicar**

Comprueba en el MAX los valores recibidos. Las claves y contraseñas aparecen ocultas. Pulsa `Aplicar` o cancela. Bloquear el equipo o salir cierra la sesión. Después comprueba la red y los ajustes guardados.

<img src="docs/screens/es/usb-review.png" width="202" alt="Revisar y aplicar">

#### Iluminación y refresco

Ajusta por separado la luz frontal y la del teclado. Si quedan rastros de una imagen anterior, pulsa `Limpiar pantalla` para forzar un refresco completo del panel de tinta electrónica.

<img src="docs/screens/es/display.png" width="196" alt="Pantalla y fuentes"> <img src="docs/screens/es/refresh.png" width="196" alt="Refresco completo">

**Fuentes y legibilidad**

Previsualiza Open Sans, Atkinson, DejaVu Mono y ProgCleanCo. Elige texto compacto, estándar o grande. La barra de estado mantiene su propio tamaño y los botones adaptan las etiquetas al espacio disponible.

<img src="docs/screens/es/fonts.png" width="196" alt="Familias tipográficas"> <img src="docs/screens/es/font-size.png" width="196" alt="Tamaño del texto">

**Fondos incluidos**

Elige el refugio, la antena parabólica o el Cyberdeck. Vuelve a la pantalla de bloqueo para ver cómo se distribuyen la imagen, la hora y la fecha.

<img src="docs/screens/es/wallpapers.png" width="182" alt="Elegir fondo"> <img src="docs/screens/es/wallpaper-dish.png" width="182" alt="Parabólica"> <img src="docs/screens/es/wallpaper-cyberdeck.png" width="182" alt="Cyberdeck">

**Fondo personalizado**

Prepara un BMP monocromo de 240 × 320 píxeles y un bit con [`scripts/lockscreen-wallpaper.py`](scripts/lockscreen-wallpaper.py). Cópialo a `/jacce/lockscreen.bmp` en la microSD y pulsa `Importar de SD`. Cualquiera puede ver la imagen sin el código.

<img src="docs/screens/es/wallpaper-import.png" width="202" alt="Fondo personalizado">

**Acerca de**

Abre **Ajustes → Acerca de**. Bajo **Este dispositivo** verás la versión de jacceOS y el modelo del módem. Desplázate hasta el final de los créditos para comprobar el nivel de batería y si hay una microSD.

<img src="docs/screens/es/about.png" width="202" alt="Acerca de">

#### Reiniciar y apagar

En el menú de energía puedes reiniciar o apagar. Para apagar por completo desconecta la alimentación USB. La pantalla conserva la última imagen sin corriente. Mantén pulsado el botón de encendido para volver a arrancar.

<img src="docs/screens/es/power.png" width="196" alt="Menú de energía"> <img src="docs/screens/es/off.png" width="196" alt="Apagado">

**Reposo**

El reloj deja de actualizarse en pantalla y se apagan las luces. Toca la pantalla o mueve el equipo si activaste esa opción. Volverás a la pantalla de bloqueo. Las radios y los servicios activos pueden seguir consumiendo energía.

<img src="docs/screens/es/sleep.png" width="202" alt="Reposo">

</details>

<details>
<summary><strong>10 · Wi-Fi, LTE y SIM</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#10-wi-fi-lte-y-sim)

[Señal de red](docs/guide.es.md#señal-de-red) · [LTE en los controles rápidos](docs/guide.es.md#lte-en-los-controles-rápidos) · [Conectividad y autonomía](docs/guide.es.md#conectividad-y-autonomía) · [Conexiones](docs/guide.es.md#conexiones) · [Módem y registro de red](docs/guide.es.md#módem-y-registro-de-red) · [Estado de la SIM, PIN y PUK](docs/guide.es.md#estado-de-la-sim-pin-y-puk)

#### Señal de red

**Wi-Fi en la barra de estado.** En Inicio, en la pantalla de bloqueo, en los menús y en las aplicaciones, el icono aparece tachado si el Wi-Fi está apagado y en gris si está encendido sin conexión. Parpadea como el de LTE mientras se conecta. Las barras usan los mismos umbrales que **Ajustes → Conexiones → Wi-Fi**, sin buscar redes de nuevo.

| Barras | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Señal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 o desconocida |

- **Red móvil.** Las barras indican la intensidad de la señal y el distintivo identifica la red actual. El MAX distingue entre búsqueda de red, ausencia de señal y módem apagado. Consulta el [perfil del A7682E](docs/T-Deck-MAX.md).
- **SMS y datos.** Los SMS admiten tildes y mensajes de varias partes. Elige el [perfil de Internet de la SIM](docs/apn-directory.md), controla el consumo y [comparte la conexión LTE por USB](docs/USB-LTE.md).

#### LTE en los controles rápidos

Toca la barra de estado. Cada toque en el botón LTE pasa al modo siguiente. Para elegir uno directamente, abre **Ajustes → Conexiones → Red móvil → Modo LTE**.

| Botón | Servicios en el MAX |
| --- | --- |
| **LTE off** | Módem apagado. |
| **LTE datos** | Solo datos móviles. Puedes leer los SMS guardados. Las llamadas ordinarias salientes y el envío de SMS quedan desactivados. |
| **LTE voz** | Llamadas y SMS sin datos móviles. |
| **LTE v+d** | Llamadas, SMS y datos. Otro toque vuelve a **LTE off**. |

**Solo datos es un ajuste del dispositivo.** La red aún puede entregar llamadas y mensajes. El MAX silencia las llamadas entrantes sin rechazarlas y guarda los SMS recibidos sin avisar. Las llamadas pueden aparecer como perdidas. Para llamar y enviar SMS, elige **LTE voz** o **LTE v+d**. Los controles de emergencia siguen disponibles. Al volver a activar los datos, el MAX recuerda tu elección entre **Bajo demanda** y **Siempre activo**.

#### Conectividad y autonomía

**Inicio y recuperación de la red.** Si el MAX se reinicia con el módem encendido, busca un canal de comandos CMUX ya abierto antes de usar la tecla de encendido del módem. Después de una llamada o de recuperar el módem, una solicitud de datos pendiente puede reanudarse en cuanto quede libre la línea. El firmware nunca vuelve a marcar el número.

**Datos LTE.** Si el módem rechaza repetidamente la negociación de IPv4 con un perfil de doble pila, el MAX puede pasar a IPv4 en el mismo APN de Internet. Antes comprueba la SIM, el registro IMS y las operaciones en curso. El cambio reinicia brevemente la radio y puede interrumpir el servicio. El perfil IMS se mantiene intacto.

**El módem sigue a la escucha con la pantalla bloqueada.** Si el módem está encendido, todos los perfiles energéticos mantienen la UART interna del módem activa. En los modos **LTE voz** y **LTE v+d** puedes recibir llamadas y SMS. Cuando el módem está inactivo, el MAX programa una comprobación adicional de llamadas cada 3 segundos. Tras una sesión LTE vuelve a comprobar las llamadas y los mensajes y puede cerrar el canal de datos sin cerrar el de comandos. La disponibilidad del servicio y de VoLTE depende de la cobertura, la SIM, el operador y el módem.

#### Conexiones

Revisa LoRa, Wi-Fi, Bluetooth, el módem y la SIM desde un solo lugar. En una instalación nueva, Wi-Fi, el módem y los datos móviles están desactivados. Activa los enlaces que necesites.

<img src="docs/screens/es/connections.png" width="202" alt="Conexiones">

**Redes Wi-Fi guardadas**

jacceOS prueba hasta ocho redes en el orden indicado, empezando por la última añadida. Toca una red para cambiar sus ajustes IP u olvidarla. El dispositivo almacena las contraseñas Wi-Fi sin cifrar.

<img src="docs/screens/es/wifi.png" width="196" alt="Estado del Wi-Fi"> <img src="docs/screens/es/wifi-saved.png" width="196" alt="Opciones de red">

**Buscar redes y añadir redes ocultas**

Pulsa `Añadir red` para buscar. Si la red está oculta, abre `Otra red` e introduce el nombre exacto y la contraseña. Deja la contraseña en blanco solo en redes abiertas.

<img src="docs/screens/es/wifi-scan.png" width="196" alt="Buscar redes"> <img src="docs/screens/es/wifi-hidden.png" width="196" alt="Red oculta">

**DHCP e IPv4 fija**

DHCP asigna la dirección y el DNS automáticamente. Para configurarlos a mano, indica una dirección libre, la máscara, la puerta de enlace, el DNS principal y, si quieres, un segundo DNS. Cada red conserva sus propios ajustes.

<img src="docs/screens/es/wifi-ip.png" width="196" alt="Opciones de dirección"> <img src="docs/screens/es/wifi-static.png" width="196" alt="Formulario de IPv4 fija">

#### Módem y registro de red

Comprueba el operador y el estado del módem. Apagar el módem interrumpe las llamadas ordinarias, los SMS y los datos móviles. Para usar llamadas y SMS sin datos, elige `LTE voz`.

<img src="docs/screens/es/mobile.png" width="196" alt="Red móvil"> <img src="docs/screens/es/modem-off.png" width="196" alt="Apagar el módem">

**Datos móviles bajo demanda**

Elige `LTE datos` o `LTE v+d`. En Conexiones → Red móvil → Datos móviles elige `Bajo demanda`. Si la prioridad de red lo permite, las aplicaciones, la sincronización y los mensajes en cola durante 15 segundos pueden activar los datos LTE. La sincronización periódica viene desactivada. Puedes elegir 15 o 30 minutos, una hora o dos.

<img src="docs/screens/es/mobile-data.png" width="202" alt="Datos móviles bajo demanda">

#### Estado de la SIM, PIN y PUK

Actualiza la información de la SIM para consultar la red, el operador y los intentos restantes si están disponibles. Introduce el PIN cuando se solicite. Para desbloquear la SIM, usa el PUK del operador y confirma un PIN nuevo. Los errores repetidos pueden bloquearla de forma permanente.

<img src="docs/screens/es/sim.png" width="182" alt="Estado de la SIM"> <img src="docs/screens/es/sim-pin.png" width="182" alt="PIN de la SIM"> <img src="docs/screens/es/sim-puk.png" width="182" alt="PUK de la SIM">

**Diagnóstico del módem**

Abre Conexiones → Red móvil → Avanzado → Diagnóstico del módem. Revisa el operador, la tecnología de radio, el registro IMS y la conexión de datos. Actualiza las lecturas con el botón de refresco y pulsa `Ir a la sección` para ver los detalles. La imagen muestra datos simulados.

<img src="docs/screens/es/modem.png" width="202" alt="Diagnóstico del módem">

**Servicios USSD**

Introduce el código facilitado por tu operador. Lee la respuesta o cancela la petición en la página de la SIM. La disponibilidad depende de la red y del módem. El MAX no admite aplicaciones SIM Toolkit.

<img src="docs/screens/es/ussd.png" width="196" alt="Consulta USSD"> <img src="docs/screens/es/ussd-reply.png" width="196" alt="Respuesta USSD">

**Uso de datos**

Consulta los bytes PPP recibidos y enviados por LTE. Hay contadores separados para el total, el mes y el uso desde el último reinicio del contador. `Restablecer contador` solo borra este último. El mes requiere una fecha válida. Las cifras excluyen Wi-Fi, voz y SMS y pueden diferir de la factura.

<img src="docs/screens/es/data-totals.png" width="196" alt="Datos enviados y recibidos"> <img src="docs/screens/es/data-reset.png" width="196" alt="Reinicio del contador parcial">

</details>

<details>
<summary><strong>11 · Ajustes de LoRa y Reticulum</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#11-ajustes-de-lora-y-reticulum)

[Gravity y las rutas de Reticulum](docs/guide.es.md#gravity-y-las-rutas-de-reticulum) · [Radio y perfil LoRa](docs/guide.es.md#radio-y-perfil-lora) · [Nodo de transporte TCP](docs/guide.es.md#nodo-de-transporte-tcp) · [Claves de acceso IFAC](docs/guide.es.md#claves-de-acceso-ifac)

#### Gravity y las rutas de Reticulum

Abre **Ajustes → Conexiones → Reticulum → Avanzado → Gravity**. Introduce un número entero de 32 bits con signo para **LoRa**, **TCP por Wi-Fi** y **TCP por LTE**. Pulsa **Guardar**. Los tres valores empiezan en `0`. Déjalos a cero si quieres conservar las preferencias predeterminadas.

En el ejemplo, LoRa tiene el valor `1`, TCP por Wi-Fi `2` y TCP por LTE `-1`. En rutas equivalentes, el MAX prefiere TCP a LoRa cuando usa Wi-Fi y LoRa a TCP cuando usa LTE.

Cuando dos anuncios tienen la misma marca temporal de emisión y la ruta nueva tiene los mismos saltos o menos, un valor de Gravity estrictamente mayor puede dar preferencia a la nueva ruta. Un anuncio más reciente sigue teniendo prioridad. **Prioridad de enlace** determina por separado la conexión IP. Para TCP solo cuenta el enlace activo.

<img src="docs/screens/es/quick-controls.png" width="196" alt="Controles rápidos con voz, SMS y datos"> <img src="docs/screens/es/gravity.png" width="196" alt="Gravity para LoRa y TCP">

#### Radio y perfil LoRa

Puedes mantener la recepción y desactivar la transmisión por separado. Revisa región, frecuencia, ancho de banda, factor de expansión y tasa de codificación. Los nodos requieren parámetros compatibles. La pantalla muestra el perfil del firmware.

<img src="docs/screens/es/lora.png" width="196" alt="Radio LoRa"> <img src="docs/screens/es/lora-profile.png" width="196" alt="Perfil de radio">

**Antena y potencia**

Si usas SMA, conecta una antena adecuada para la banda antes de seleccionarla. Comprueba qué antena, potencia radiada y tiempo de transmisión están permitidos en tu zona. Los valores de las imágenes son ejemplos del simulador.

<img src="docs/screens/es/lora-power.png" width="196" alt="Potencia de transmisión"> <img src="docs/screens/es/lora-antenna.png" width="196" alt="Elección de antena">

**Identidad y anuncios**

Comprueba el nombre y la dirección LXMF. Puedes anunciar el nodo cada 30 minutos o cada una, dos o seis horas. Si desactivas los anuncios periódicos, puedes enviar uno desde el panel del nodo LXMF.

<img src="docs/screens/es/reticulum.png" width="196" alt="Ajustes de Reticulum"> <img src="docs/screens/es/announce.png" width="196" alt="Intervalo de anuncios">

#### Nodo de transporte TCP

En Conexiones → Reticulum → Reticulum por IP introduce el host y el puerto proporcionados por el administrador. Este enlace transporta tráfico de Reticulum. Para entrar en una sala también necesitas elegir un hub RRC. Borra el campo del host para eliminar el nodo TCP.

<img src="docs/screens/es/reticulum-ip.png" width="196" alt="Reticulum por IP"> <img src="docs/screens/es/tcp-node.png" width="196" alt="Transporte TCP">

**Prioridad de enlace**

Da preferencia al Wi-Fi o a LTE y deja el otro como alternativa, o limita el tráfico IP a uno de ellos. Reticulum usa un solo enlace IP a la vez. Gravity permite ajustar la elección entre rutas anunciadas.

<img src="docs/screens/es/uplink.png" width="202" alt="Prioridad de enlace">

**Nodo de propagación**

La selección automática busca un nodo capaz de guardar mensajes LXMF cuando no estás disponible. Comprueba qué nodo ha encontrado y pulsa `Sinc. ahora` para obtener los mensajes sin esperar a la próxima sincronización.

<img src="docs/screens/es/propagation.png" width="202" alt="Nodo de propagación">

#### Claves de acceso IFAC

En `Avanzado`, define por separado el nombre de red y la clave para LoRa y TCP. Deben coincidir con los de los demás nodos de cada interfaz. Deja ambos campos vacíos para desactivar IFAC en esa interfaz.

<img src="docs/screens/es/ifac-lora.png" width="196" alt="IFAC de LoRa"> <img src="docs/screens/es/ifac-tcp.png" width="196" alt="IFAC de TCP">

**Sellos y rotación de claves**

Si exiges sellos, se descartan anuncios y solicitudes de ruta sin un sello válido. Por defecto se exige una clave de tipo ratchet para los mensajes dirigidos a ti, excepto en enlaces ya establecidos. Algunos equipos podrían ser incompatibles.

<img src="docs/screens/es/reticulum-advanced.png" width="196" alt="Opciones avanzadas"> <img src="docs/screens/es/ratchet-help.png" width="196" alt="Ayuda sobre sellos y claves">

</details>

<details>
<summary><strong>12 · Notificaciones, tonos y vibración</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#12-notificaciones-tonos-y-vibración)

[Lectura y notificaciones](docs/guide.es.md#lectura-y-notificaciones) · [Alertas y SOS](docs/guide.es.md#alertas-y-sos) · [Perfiles por evento](docs/guide.es.md#perfiles-por-evento) · [Tonos integrados](docs/guide.es.md#tonos-integrados) · [Patrones de vibración](docs/guide.es.md#patrones-de-vibración)

#### Lectura y notificaciones

<img src="docs/screens/es/lockscreen.png" width="158" alt="Pantalla de bloqueo"> <img src="docs/screens/es/lock-message.png" width="158" alt="Notificación"> <img src="docs/screens/es/unlock.png" width="158" alt="Desbloquear"> <img src="docs/screens/es/lock-opened.png" width="158" alt="Mensaje">

- **Notificaciones en la pantalla de bloqueo.** El fondo queda despejado hasta que llega un aviso. Toca una tarjeta e introduce el PIN para abrir el mensaje. En **Ajustes → Alertas y SOS → Notificaciones → Inicio y bloqueo** puedes ocultar los avisos, mostrar solo el número de mensajes o incluir una vista previa del texto.

Con el MAX desbloqueado, elige **Toca para ver detalles** en un aviso largo del sistema para leer el texto completo. Los avisos de mensajes abren la conversación.

#### Alertas y SOS

Abre Notificaciones para ajustar llamadas, mensajes, salas y avisos del dispositivo. También puedes silenciar el sonido y elegir si aparecen avisos de mensajes. La vibración configurada sigue activa en silencio si la habilitas en Gestión de energía → Sonido y vibración → Vibración.

<img src="docs/screens/es/alerts.png" width="196" alt="Alertas y SOS"> <img src="docs/screens/es/notifications.png" width="196" alt="Ajustes de notificaciones">

**Vistas previas**

En `Inicio y bloqueo` puedes ocultar avisos, mostrar solo cantidades o incluir texto. La tinta electrónica puede conservar la última imagen durante el reposo.

<img src="docs/screens/es/lock-settings.png" width="196" alt="Notificaciones"> <img src="docs/screens/es/lock-options.png" width="196" alt="Vistas previas">

#### Perfiles por evento

Abre un evento y elige silencio, solo sonido, solo vibración o ambos. Pulsa `Probar` para comprobar el resultado.

<img src="docs/screens/es/message-alerts.png" width="196" alt="Llamadas y mensajes"> <img src="docs/screens/es/alert-mode.png" width="196" alt="Modos de aviso">

**SMS, LXMF y Chat BT**

Asigna avisos distintos a los SMS, los mensajes privados de la malla y el chat Bluetooth. Así podrás reconocer el canal por el sonido o el ritmo incluso con la pantalla bloqueada.

<img src="docs/screens/es/alert-sms.png" width="182" alt="Perfil de SMS"> <img src="docs/screens/es/alert-lxmf.png" width="182" alt="Perfil LXMF"> <img src="docs/screens/es/alert-bluetooth.png" width="182" alt="Perfil de Chat BT">

**Perfiles por sala RRC**

Elige un perfil común y personaliza cada sala después de entrar. jacceOS guarda hasta 12 excepciones por dirección de hub y nombre de sala. Para quitar una excepción, restablece el perfil predeterminado del canal.

<img src="docs/screens/es/room-alerts.png" width="196" alt="Excepciones por sala"> <img src="docs/screens/es/alert-rrc.png" width="196" alt="Perfil RRC">

**Llamadas entrantes y perdidas**

Elige un tono de llamada y otro aviso para llamadas perdidas. Mientras suena el teléfono, pulsa una tecla física para silenciarlo sin responder.

<img src="docs/screens/es/alert-call.png" width="196" alt="Llamada entrante"> <img src="docs/screens/es/alert-missed.png" width="196" alt="Llamada perdida">

**Batería y carga**

En los avisos del dispositivo, distingue el nivel bajo de batería del inicio de la carga. Puedes silenciar un evento y asignar una melodía o vibración al otro.

<img src="docs/screens/es/device-alerts.png" width="196" alt="Avisos del dispositivo"> <img src="docs/screens/es/alert-battery.png" width="196" alt="Batería baja">

**Avisos públicos, caídas y errores de envío**

Personaliza la señal de cada aviso. El perfil determina cómo se te avisa. Configura la detección de caídas y los destinatarios por separado en Emergencia.

<img src="docs/screens/es/alert-public.png" width="182" alt="Aviso público"> <img src="docs/screens/es/alert-fall.png" width="182" alt="Posible caída"> <img src="docs/screens/es/alert-failed.png" width="182" alt="Error de envío">

**Avisos de difusión celular**

Cuando el módem recibe un aviso público compatible, jacceOS muestra el texto y su identificador incluso con la pantalla bloqueada. Las llamadas tienen prioridad. Marca el aviso como leído para cerrarlo. La recepción no está garantizada.

<img src="docs/screens/es/cell-broadcast.png" width="202" alt="Avisos de difusión celular">

#### Tonos integrados

Elige entre once melodías. Los nombres indican los eventos predeterminados, pero puedes asignar cualquier melodía a cualquier perfil.

<img src="docs/screens/es/ringtones.png" width="182" alt="Tonos de mensajes"> <img src="docs/screens/es/ringtones-calls.png" width="182" alt="Tonos de llamada"> <img src="docs/screens/es/ringtones-device.png" width="182" alt="Tonos del dispositivo">

**Avisos WAV desde microSD**

Coloca los archivos en `/jacce/ringtones/` y elige `WAV de microSD` en el perfil. Usa PCM de 16 bits en formato little-endian, mono o estéreo, a 8 o 16 kHz. El aviso reproduce hasta ocho segundos. Si el archivo falta o no es válido, suena la melodía integrada.

<img src="docs/screens/es/call-alerts.png" width="196" alt="Perfiles de llamada"> <img src="docs/screens/es/alert-charging.png" width="196" alt="Selector de WAV">

**Componer una melodía**

Ajusta el tempo en BPM. Usa `1–7` para las notas, `0` para un silencio, `8/9` para la duración, `*` para la octava, `#` para el sostenido y `.` para el puntillo. Puedes deshacer el último paso, escuchar y guardar hasta 24 eventos en ocho segundos.

<img src="docs/screens/es/melody.png" width="196" alt="Editor de melodías"> <img src="docs/screens/es/melody-help.png" width="196" alt="Controles del compositor">

#### Patrones de vibración

Elige uno de los once patrones para acompañar al sonido o úsalo solo. Puedes cambiar el ritmo sin alterar el tono.

<img src="docs/screens/es/vibrations.png" width="182" alt="Vibración de mensajes"> <img src="docs/screens/es/vibrations-calls.png" width="182" alt="Vibración de llamadas"> <img src="docs/screens/es/vibrations-device.png" width="182" alt="Vibración de avisos">

**Crear una vibración**

Alterna pulsos y pausas de 60 a 1500 milisegundos. Por ejemplo, `250,100,250` produce dos pulsos cortos. Prueba y guarda una secuencia de hasta 24 intervalos en ocho segundos.

<img src="docs/screens/es/vibration.png" width="202" alt="Crear una vibración">

</details>

<details>
<summary><strong>13 · Bloqueo, privacidad y emergencias</strong></summary>

[Abrir este capítulo en la guía](docs/guide.es.md#13-bloqueo-privacidad-y-emergencias)

[Bloqueo automático](docs/guide.es.md#bloqueo-automático) · [Silencio de radio](docs/guide.es.md#silencio-de-radio) · [Límites de SOS](docs/guide.es.md#límites-de-sos) · [Detección de caídas](docs/guide.es.md#detección-de-caídas)

#### Bloqueo automático

En Seguridad y privacidad → Bloqueo de pantalla elige 30 segundos, un minuto o cinco minutos. Para bloquear de inmediato usa el botón de bloqueo o BOOT con su función predeterminada.

<img src="docs/screens/es/security.png" width="196" alt="Menú de seguridad"> <img src="docs/screens/es/lock-timeout.png" width="196" alt="Espera de bloqueo">

**Cambiar el código**

Introduce el código actual, elige uno nuevo y repítelo para confirmar. El código del dispositivo es independiente del PIN de la SIM.

<img src="docs/screens/es/screen-lock.png" width="196" alt="Bloqueo de pantalla"> <img src="docs/screens/es/change-code.png" width="196" alt="Cambiar el código">

**Protección de datos**

El bloqueo restringe el acceso a la interfaz. jacceOS cifra con AES-GCM las nuevas entradas del registro telefónico en la microSD. Esta protección no cubre la memoria flash, otros archivos ni el acceso físico por USB o JTAG.

<img src="docs/screens/es/lock-now.png" width="196" alt="Bloquear ahora"> <img src="docs/screens/es/screen-lock-help.png" width="196" alt="Límites del bloqueo">

#### Silencio de radio

Bloquea nuevas transmisiones LoRa, apaga el Wi-Fi y solicita apagar el módem. Una transmisión LoRa ya iniciada puede terminar. Una llamada de emergencia confirmada puede reactivar temporalmente el módem.

<img src="docs/screens/es/privacy.png" width="196" alt="Privacidad"> <img src="docs/screens/es/privacy-help.png" width="196" alt="Ayuda sobre silencio de radio">

**Micrófono de notas de voz**

Puedes impedir nuevas grabaciones mediante este ajuste de software. El micrófono sigue conectado físicamente. El módem gestiona por separado el micrófono de las llamadas.

<img src="docs/screens/es/microphone-help.png" width="202" alt="Micrófono de notas de voz">

#### Límites de SOS

> **Ten a mano un teléfono que funcione. Nunca llames al 112 para hacer pruebas.** Las funciones de emergencia aún no se han validado de extremo a extremo en el dispositivo físico. La red, la alimentación, la cobertura o el estado del módem pueden impedir una llamada o la entrega de un aviso.
>
> La detección de caídas puede enviar avisos a los contactos que elijas. **Nunca llama automáticamente al 112.**

<img src="docs/screens/es/emergency.png" width="196" alt="Ajustes de emergencia"> <img src="docs/screens/es/emergency-help.png" width="196" alt="Ayuda de SOS">

**Contacto de emergencia**

Elige un número de Contactos o introduce entre 6 y 15 cifras con un `+` inicial opcional. Se usará en el deslizador SOS y, si lo activas, para enviar SMS por caída. El número se oculta en la pantalla de bloqueo.

<img src="docs/screens/es/emergency-contact.png" width="196" alt="Elegir contacto"> <img src="docs/screens/es/emergency-number.png" width="196" alt="Número de emergencia">

**Destinatario LXMF**

Elige un contacto de la malla o escribe los 32 dígitos hexadecimales del destino. Puede ser una persona distinta del contacto telefónico. Comprueba ambos destinatarios antes de activar los avisos.

<img src="docs/screens/es/emergency-peer.png" width="196" alt="Elegir contacto de la malla"> <img src="docs/screens/es/emergency-destination.png" width="196" alt="Destino LXMF">

**Panel de emergencia**

Pulsa BOOT cinco veces seguidas, incluso con la pantalla bloqueada. Abrir el panel por sí solo no inicia llamadas. Hay controles separados para llamar al contacto SOS, solicitar el 112 o apagar el equipo. Desliza hasta el final para confirmar.

<img src="docs/screens/es/sos.png" width="202" alt="Panel de emergencia">

**Llamada de emergencia**

Usa el 112 solo ante una emergencia real. La llamada usa el módem móvil. Puedes ajustar el volumen y colgar. Una vez establecida la llamada, también puedes silenciar el micrófono. Las imágenes son una simulación. Si el dispositivo falla, utiliza otro teléfono de inmediato.

<img src="docs/screens/es/sos-confirm.png" width="196" alt="Confirmación simulada"> <img src="docs/screens/es/emergency-call.png" width="196" alt="Llamada de emergencia simulada">

#### Detección de caídas

Configura al menos un destinatario y selecciona SMS, LXMF o ambos. El sensor busca una disminución de la aceleración seguida de un impacto y un periodo de inmovilidad. Puede pasar por alto una caída o activarse si se cae el MAX. No es un dispositivo médico.

<img src="docs/screens/es/fall-alerts.png" width="202" alt="Detección de caídas">

**Cancelar una falsa alarma**

Tienes diez segundos para cancelar con el deslizador. Después, jacceOS intenta avisar a los destinatarios respetando el silencio de radio. La última posición GPS y su hora UTC pueden estar desactualizadas o faltar. **La detección de caídas nunca llama automáticamente al 112.**

<img src="docs/screens/es/fall-countdown.png" width="202" alt="Cancelar una falsa alarma">

</details>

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

[Versión 0.5c](https://github.com/shapeless-kNt/jacce/releases/tag/0.5c) · [Todas las versiones](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS) · [Código fuente LGPL](release/jacce-0.5c-library-sources.tar.xz)

| Imagen | Dirección | Uso |
| --- | --- | --- |
| [Aplicación](release/jacce-0.5c-T-Deck-MAX-app.bin) | `0x10000` | Actualización con un cargador de arranque compatible, [las mismas particiones](partitions/jacce-16mb.csv) y la partición `app0` activa y estable. |
| [Firmware completo](release/jacce-0.5c-T-Deck-MAX-full.bin) | `0x0` | Primera instalación. Sobrescribe los ajustes de NVS y la aplicación. |

<details>
<summary>Actualizar solo la aplicación desde el terminal</summary>

Descomprime el [paquete completo del proyecto](https://github.com/shapeless-kNt/jacce/releases/download/0.5c/jacce-0.5c.zip). Usa el script y la imagen de la aplicación del mismo paquete.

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

La imagen completa queda en `../jacce-build/jacce-0.5c-T-Deck-MAX-full.bin` y la aplicación en `../jacce-build/build/jacce.bin`. Puedes reutilizar la carpeta de dependencias con una carpeta de compilación nueva. El [núcleo del protocolo](protocol/) incluye la biblioteca Xtensa y su código fuente. Para volver a compilarlo con las [herramientas indicadas](protocol/prebuilt/jacce-xtensa-esp32s3/PROVENANCE.txt), ejecuta `bash scripts/fetch-core-sources.sh` y luego `bash protocol/build-xtensa-jacce.sh` con las dependencias de Cargo en caché.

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
