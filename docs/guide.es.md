[Italiano](guide.it.md) · [English](guide.en.md) · [**Español**](guide.es.md) &nbsp; · &nbsp; [← jacceOS](../README.es.md)

# Guía ilustrada · jacceOS 0.5e

> [!CAUTION]
> **En una emergencia, no dependas únicamente de jacceOS para pedir ayuda.** Ten a mano un teléfono que funcione. Las llamadas de emergencia, incluido el 112, y los avisos SOS aún no se han probado de principio a fin en un dispositivo físico. El modo Almacenamiento suspende la telefonía. **Nunca llames a los números de emergencia para hacer pruebas.**

Las imágenes proceden del simulador y muestran datos de ejemplo. Selecciona una imagen para ampliarla. Algunas etiquetas se han traducido para la guía y pueden variar ligeramente respecto a la versión instalada.

[Instalación](#instalar-o-actualizar-desde-el-navegador) · [Configuración USB](#configurar-el-max-desde-el-navegador) · [Archivos](#transferir-archivos-por-usb) · [RRC](#conectarse-al-chat-rrc) · [Perfiles de energía](#perfiles-de-energía) · [Tareas](#gestor-de-tareas) · [RSS](#rss-y-atom) · [Módem](#software-del-módem) · [Copia de seguridad](#copia-en-microsd)

## Índice

1. [Primer desbloqueo, Inicio y teclados](#1-primer-desbloqueo-inicio-y-teclados)
2. [Teléfono, contactos y SMS](#2-teléfono-contactos-y-sms)
3. [Mensajes privados y nodo LXMF](#3-mensajes-privados-y-nodo-lxmf)
4. [Salas RRC y chat de proximidad](#4-salas-rrc-y-chat-de-proximidad)
5. [Utilidades, alarmas y agenda](#5-utilidades-alarmas-y-agenda)
6. [Mapas, noticias, música y lectura](#6-mapas-noticias-música-y-lectura)
7. [Archivos, movimiento, PING, TRACEROUTE y SSH](#7-archivos-movimiento-ping-traceroute-y-ssh)
8. [Juegos y puntuaciones](#8-juegos-y-puntuaciones)
9. [Ajustes, USB y autonomía](#9-ajustes-usb-y-autonomía)
10. [Wi-Fi, LTE y SIM](#10-wi-fi-lte-y-sim)
11. [Ajustes de LoRa y Reticulum](#11-ajustes-de-lora-y-reticulum)
12. [Notificaciones, tonos y vibración](#12-notificaciones-tonos-y-vibración)
13. [Bloqueo, privacidad y emergencias](#13-bloqueo-privacidad-y-emergencias)

[Origen del proyecto](#de-pescara-a-los-apeninos) · [De un bothy a un jacce](#de-un-bothy-a-un-jacce)

## 1. Primer desbloqueo, Inicio y teclados

[Ayuda e idiomas](#ayuda-e-idiomas) · [Inicio de jacceOS](#inicio-de-jacceos) · [Inicio y accesos rápidos](#inicio-y-accesos-rápidos) · [Gestor de tareas](#gestor-de-tareas) · [Teclado físico y táctil](#teclado-físico-y-táctil) · [Emergency](#emergency)

### Ayuda e idiomas

Elige español, italiano o inglés en **Ajustes → Dispositivo → General → Idioma**. Toca **Buscar** en la primera pantalla de Ajustes para localizar una opción. Pulsa **?** para consultar la ayuda de la pantalla actual. El [configurador USB](https://shapeless-knt.github.io/jacce/#es) también ofrece los tres idiomas.

### Inicio de jacceOS

Enciende el MAX y espera a que aparezca la pantalla de bloqueo. La primera vez deberás crear un código personal. Lo necesitarás para llegar a Inicio después de cada reinicio.

<img src="screens/es/boot.png" width="202" alt="Inicio de jacceOS">

**Crear un código**

Elige un PIN de seis cifras o una contraseña de 6 a 64 caracteres ASCII imprimibles. Debe contener al menos dos caracteres distintos y no puede empezar ni terminar con un espacio. No hay PIN de fábrica.

<img src="screens/es/enroll.png" width="202" alt="Crear un código">

**Pantalla de bloqueo**

Apoya el dedo en el botón con la flecha a la izquierda. Arrástralo hacia la derecha al menos tres cuartos de la barra y suelta el dedo. Empieza a introducir el PIN en 5 segundos. El teclado se cierra tras 20 segundos de inactividad. Con el campo vacío, pulsa **Retroceso** para volver al instante a la pantalla de bloqueo. Pulsa BOOT una vez en esa pantalla para activar el reposo.

<img src="screens/es/lockscreen.png" width="182" alt="Pantalla de bloqueo"> <img src="screens/es/lock-sliding.png" width="182" alt="Desliza para desbloquear"> <img src="screens/es/lock-pin.png" width="182" alt="Desbloquear con PIN">

**De la notificación al chat**

Si eliges ver solo el número de avisos, se ocultan el nombre y el mensaje. La vista previa muestra una línea del SMS o del mensaje LXMF. Toca la tarjeta, arrastra la flecha hacia la derecha e introduce el PIN para abrirlo.

<img src="screens/es/lock-count.png" width="196" alt="Solo cantidades"> <img src="screens/es/lock-lxmf.png" width="196" alt="Vista previa de LXMF">

**Desbloqueo**

El botón inferior alterna entre el teclado numérico y el completo. También puedes usar las teclas físicas.

<img src="screens/es/unlock-keyboard.png" width="196" alt="Contraseña"> <img src="screens/es/unlock.png" width="196" alt="Teclado para el PIN"> <img src="screens/es/emergency-pad.png" width="196" alt="Teclado de emergencia vacío">

**Comprobación del código**

El primer desbloqueo tras reiniciar puede tardar unos segundos. Cada intento fallido aumenta la espera hasta un máximo de cinco minutos. El contador de fallos se conserva al reiniciar.

<img src="screens/es/unlock-check.png" width="202" alt="Comprobación del código">

### Emergency

En la pantalla del PIN toca **Emergency**. Se abre un teclado 3×4 vacío, sin contactos ni historial. Como en [Teléfono](#llamadas-con-altavoz), las letras ayudan a localizar las cifras. La última fila contiene `*`, `0` y `#`. Mantén pulsado `0` para introducir `+`.

Solo puedes llamar a los números autorizados. Introduce únicamente cifras, sin `*`, `#` ni `+`. Pulsa la tecla a la derecha del número para borrar el último carácter o mantenla pulsada para borrar todo. Pulsa el botón de llamada para iniciar el intento o **Cancelar** para salir.

El teclado reconoce **112** y **911**. Si el módem confirma que no hay SIM, también acepta **000, 08, 110, 999, 118 y 119**, según [3GPP TS 22.101 §10.1.1](https://www.etsi.org/deliver/etsi_TS/122100_122199/122101/19.03.00_60/ts_122101v190300p.pdf#page=31). Si se confirma que el código de país de la red actual es **222**, también acepta **113, 115 y 118**. La lista puede omitir números locales o del operador. La conexión no está garantizada.

### Inicio y accesos rápidos

Desbloquea el dispositivo y toca **Abrir apps** en la pantalla de inicio. En **Aplicaciones**, toca un icono o pulsa la letra del recuadro. Usa `M` para Mensajes, `U` para Utilidades y `S` para Ajustes. La flecha superior izquierda vuelve al nivel anterior.

<img src="screens/es/home.png" width="196" alt="Inicio y accesos rápidos"> <img src="screens/es/apps.png" width="196" alt="Aplicaciones y atajos">

**Controles rápidos**

Toca la barra de estado para gestionar el módem, Wi-Fi, LoRa, GNSS, BLE, sonido, luz del teclado e inversión de la pantalla. El primer botón abre los servicios móviles y, con el módem encendido, la tecnología de radio. Ajusta la reproducción entre 0 y 100 % y la luz frontal entre 0 y 3. El volumen de las llamadas se ajusta por separado. La barra también muestra el estado de la microSD.

<img src="screens/es/quick-controls.png" width="202" alt="Controles rápidos">

**Invertir la pantalla**

Pulsa `Invertir` para intercambiar el blanco y el negro en la pantalla de tinta electrónica. El cambio también afecta al arranque, al teclado del PIN y a los juegos.

<img src="screens/es/inverted.png" width="202" alt="Invertir la pantalla">

### Gestor de tareas

Con el MAX desbloqueado, toca la barra de estado y elige **Tareas**. Primero aparecen las aplicaciones en primer plano y en ejecución, seguidas de las que conservan datos en memoria. Toca el nombre para volver a la aplicación. Usa las flechas para cambiar de página y el botón central para actualizar los valores.

Para liberar memoria, guarda los cambios, toca **×** junto a la aplicación y confirma con **Cerrar**. Al cerrar una aplicación puedes perder la conexión. Si ves **En uso**, termina primero la grabación, la copia u otra operación protegida en la propia aplicación. Si el gestor se ha abierto automáticamente, espera unos segundos tras cerrar una aplicación y vuelve a intentar la operación inicial.

Cada par de cifras indica, en KiB, la memoria libre y el mayor bloque libre. **RAM** es la memoria interna, **PSRAM** la externa y **UI** el área gráfica, que se contabiliza aparte. Una aplicación puede necesitar un único bloque contiguo. Los valores por aplicación son estimaciones. Algunas reservas solo se pueden reutilizar para la misma función.

### Teclado físico y táctil

El teclado en pantalla mantiene visible el campo activo. En el físico, usa `Shift` para las mayúsculas y `SYM` o `Alt` para los símbolos impresos. Puedes pulsar la tecla una vez o mantenerla presionada. Con `SYM + MIC` escribes un cero.

<img src="screens/es/keyboard.png" width="196" alt="Teclado táctil"> <img src="screens/es/keyboard-shift.png" width="196" alt="Mayúsculas">

**Números, puntuación y símbolos**

Pulsa `123` para ver cifras y signos de puntuación. Las páginas de símbolos incluyen corchetes, monedas y fracciones. Las flechas desplazan el cursor sin cerrar el teclado.

<img src="screens/es/keyboard-numbers.png" width="182" alt="Cifras y signos"> <img src="screens/es/keyboard-symbols.png" width="182" alt="Símbolos"> <img src="screens/es/keyboard-more.png" width="182" alt="Más símbolos">

**Letras acentuadas**

Las páginas de acentos también incluyen mayúsculas. Cuando acabes de escribir, oculta el teclado para revisar el formulario antes de guardarlo.

<img src="screens/es/keyboard-accents.png" width="196" alt="Acentos"> <img src="screens/es/keyboard-capitals.png" width="196" alt="Mayúsculas acentuadas">

[↑ Índice](#índice) · [Italiano](guide.it.md#1-primo-accesso-home-e-tastiere) · [English](guide.en.md#1-first-unlock-home-and-keyboards)

## 2. Teléfono, contactos y SMS

[Historial de SMS](#historial-de-sms) · [Llamadas con altavoz](#llamadas-con-altavoz) · [Tonos DTMF](#tonos-dtmf) · [Grabación de llamadas](#grabación-de-llamadas) · [Agenda compartida](#agenda-compartida) · [Escribir un SMS](#escribir-un-sms)

### Historial de SMS

Abre **Mensajes → SMS** y elige una conversación. El MAX busca los SMS recibidos y enviados en la memoria interna y en la microSD, incluso en las páginas más antiguas. Para los SMS nuevos, recuerda cuáles has leído incluso después de reiniciar. Los antiguos sin estado de lectura aparecen como leídos. Necesitas los archivos originales y sus claves para leerlos. No se pueden recuperar los SMS eliminados o que nunca se guardaron.

### Llamadas con altavoz

En **Teléfono**, el teclado tiene 3 columnas y 4 filas. Las letras de `2 ABC` a `9 WXYZ` sirven de referencia. Al pulsar una de estas teclas solo se introduce la cifra. La última fila contiene `*`, `0` y `#`. Mantén pulsado `0` para introducir el `+` del prefijo internacional. Pulsa la tecla a la derecha del número para borrar un carácter o mantenla pulsada para borrar todo.

Introduce el número con el prefijo internacional y pulsa `Llamar`. Para las llamadas ordinarias, elige `Voz y SMS` o `Voz, SMS y datos`. Necesitas una SIM compatible y estar registrado en la red del operador.

<img src="screens/es/phone.png" width="202" alt="Llamadas con altavoz"> <img src="screens/es/phone-add.png" width="184" alt="Añadir número">

Con el campo vacío, **Contactos** abre la agenda. Al marcar, **Añadir** permite guardar el número y **Editar** abre el contacto reconocido. El marcador reconoce +39 y 0039 en números italianos. **Recientes** muestra los nombres actuales de la agenda.

**Llamadas recientes**

Abre `Recientes` para ver llamadas entrantes, salientes y perdidas. Cada entrada indica la hora o el día y la duración, cuando está disponible. Tócala para recuperar el número en el teclado de marcación.

<img src="screens/es/recent-calls.png" width="202" alt="Llamadas recientes">

**Responder y usar el buzón**

Si el número está guardado, aparece el nombre del contacto. Puedes contestar, rechazar o elegir el buzón de voz. Esta última opción rechaza la llamada y depende del desvío por línea ocupada de tu operador.

<img src="screens/es/incoming-call.png" width="202" alt="Responder y usar el buzón">

**Durante una llamada**

Comprueba el contacto o número y el tiempo transcurrido. Puedes silenciar el micrófono, ajustar el volumen del altavoz y colgar.

<img src="screens/es/active-call.png" width="202" alt="Durante una llamada">

### Tonos DTMF

Durante la llamada, toca **Teclas** para responder a los menús de voz. Las teclas del teclado de 3×4 ocupan las mismas posiciones que en **Teléfono** y **Emergency**. Toca una cifra, `*` o `#` para enviar el tono correspondiente. Aunque mantengas pulsado `0`, solo se envía el cero.

Toca **Ocultar teclas** o pulsa **Esc** o **Atrás** para volver a los controles de audio y grabación. Mientras grabas, **REC** sigue visible. **Colgar** finaliza la llamada incluso con el teclado abierto.

<img src="screens/es/dtmf.png" width="202" alt="Tonos DTMF">

### Grabación de llamadas

La grabación está desactivada al instalar. Configura un PIN, inserta una microSD y abre **Ajustes → Conexiones → Red móvil → Teléfono → Grabación de llamadas**. Lee el aviso. Comprueba los permisos necesarios para cada llamada, aunque ya tengas una autorización guardada. El tono local no acredita el consentimiento.

Elige **Manual** o **Automática** con filtros por dirección, números desconocidos o contactos. Revisa la confirmación por llamada y la exclusión de emergencias. Elige AMR para ahorrar espacio o WAV para PCM. Con la llamada conectada, **R** inicia o detiene y **P** pausa. Al reanudar se crea otro segmento. Comprueba **REC** y abre **Teléfono → Recientes → Grabaciones** para escuchar. También puedes abrir **Grabaciones** en **Conexiones → Red móvil → Teléfono** de Ajustes.

<img src="screens/es/call-legal.png" width="184" alt="Aviso"> <img src="screens/es/call-recording.png" width="184" alt="Grabación en curso">

> [!WARNING]
> El MAX solicita ambas voces al módem en modo 3. Compruébalas en una llamada de prueba autorizada. El archivo de la microSD usa AES-256-GCM. Un reinicio puede dejar audio temporal sin cifrar en el módem. Las exportaciones tampoco están cifradas.

### Agenda compartida

Pulsa `Añadir` e introduce el nombre y al menos un dato de contacto. Puedes guardar un teléfono, una dirección LXMF de 32 dígitos hexadecimales o ambos en la misma ficha.

<img src="screens/es/contacts.png" width="196" alt="Agenda"> <img src="screens/es/new-contact.png" width="196" alt="Añadir un contacto">

**Ficha del contacto**

Los botones junto a cada dirección permiten llamar, enviar un SMS o abrir una conversación LXMF. Pulsa `Editar` para corregir el nombre, el teléfono o el destino de la red de malla.

<img src="screens/es/contact.png" width="202" alt="Ficha del contacto">

**Elegir el canal**

En Mensajes, `X` abre los SMS y `R` abre el menú LoRa con LXMF y RRC. Para dispositivos cercanos tienes Chat BT y ESP-NOW. Los requisitos y la confirmación de entrega dependen del canal.

<img src="screens/es/messaging.png" width="202" alt="Elegir el canal">

### Escribir un SMS

Elige una conversación para continuar desde el último mensaje o pulsa `Nuevo`. Escribe el teléfono o elige un contacto. Tu operador puede leer los SMS ordinarios.

<img src="screens/es/sms.png" width="196" alt="Bandeja de SMS"> <img src="screens/es/sms-new.png" width="196" alt="Nuevo SMS">

**Longitud y coste de los SMS**

El contador tiene en cuenta la codificación GSM-7 o UCS-2. Algunos caracteres reducen la capacidad de cada segmento. jacceOS pide confirmación antes de enviar un SMS dividido y admite hasta ocho segmentos por envío.

<img src="screens/es/sms-thread.png" width="202" alt="Longitud y coste de los SMS">

**Del mensaje a la agenda**

Abre la información del remitente para comprobar el número. Puedes llamar, abrir su ficha o guardarlo como contacto nuevo.

<img src="screens/es/sms-info.png" width="196" alt="Datos del remitente"> <img src="screens/es/sms-add.png" width="196" alt="Guardar remitente">

[↑ Índice](#índice) · [Italiano](guide.it.md#2-telefono-contatti-e-sms) · [English](guide.en.md#2-phone-contacts-and-sms)

## 3. Mensajes privados y nodo LXMF

**Mensajes → LoRa**

Desde aquí accedes a mensajes directos, salas RRC y al panel del nodo. Reticulum funciona por LoRa sin SIM ni Internet o con una conexión IP configurada. Hace falta una ruta hasta el destino.

<img src="screens/es/lora-messages.png" width="202" alt="Mensajes → LoRa"> <img src="screens/es/ux-lora.png" width="202" alt="Conversaciones LoRa">

**Nombre LXMF**

Escribe el nombre que figurará en tus anuncios LXMF o deja el campo vacío para usar el del dispositivo. Comprueba la dirección completa del contacto por un medio de confianza.

<img src="screens/es/lxmf-name.png" width="202" alt="Nombre LXMF">

### Mensajes directos LXMF

Cada conversación muestra el remitente, la hora, una vista previa y los mensajes sin leer. Abre **Nodo LXMF** para consultar el estado de la red y pulsa **Anunciar** para publicar tu destino por las interfaces activas.

<img src="screens/es/lxmf.png" width="202" alt="Mensajes directos LXMF">

**Elegir destinatario**

Pulsa `Nuevo` para ver tus contactos y los nodos detectados. Las direcciones abreviadas distinguen nombres iguales. Los saltos indican cuántos enlaces recorre la ruta.

<img src="screens/es/lxmf-new.png" width="196" alt="Nuevo mensaje LXMF"> <img src="screens/es/lxmf-heard.png" width="196" alt="Destinos detectados">

**Conversación y entrega**

Escribe y pulsa la flecha para enviar. Cada burbuja muestra la hora y los datos disponibles sobre transporte o entrega. Si se pierde la conexión, los mensajes en cola esperan a que haya una ruta.

<img src="screens/es/lxmf-thread.png" width="202" alt="Conversación y entrega">

**Notas de voz LXMF**

Con el icono de audio junto al texto o la tecla `MIC` puedes grabar hasta 15 segundos. jacceOS comprime el audio con Codec2. Envía o descarta la grabación. Toca una nota recibida para escucharla. Cada nota viaja como mensaje.

<img src="screens/es/keyboard-chat.png" width="196" alt="Botón de grabación"> <img src="screens/es/lxmf-voice.png" width="196" alt="Nota lista para enviar">

**Dirección y privacidad**

Consulta la dirección LXMF completa en la ficha y guárdala en Contactos. Reticulum cifra el contenido de extremo a extremo. Un nodo de propagación disponible puede conservar el mensaje cifrado si el destinatario está desconectado.

<img src="screens/es/lxmf-info.png" width="196" alt="Datos del destino LXMF"> <img src="screens/es/lxmf-add.png" width="196" alt="Guardar contacto de la malla">

### Panel del nodo

Consulta el último anuncio, las interfaces y la sincronización con el nodo de propagación. Puedes anunciarte, solicitar una sincronización y consultar el número de nodos detectados y rutas conocidas.

<img src="screens/es/lxmf-node.png" width="202" alt="Panel del nodo">

**Nodos detectados**

Consulta la antigüedad y los saltos de cada anuncio. Si hay datos, verás la potencia recibida en dBm y la relación señal-ruido. PN identifica un nodo de propagación. Toca un destino para inspeccionarlo o guardarlo.

<img src="screens/es/lxmf-peers.png" width="202" alt="Nodos detectados">

**Interfaces de red**

Comprueba la frecuencia, el ancho de banda y el estado de la radio. Revisa Wi-Fi, LTE y el nodo TCP para saber si Reticulum dispone también de una ruta IP.

<img src="screens/es/interfaces.png" width="202" alt="Interfaces de red">

[↑ Índice](#índice) · [Italiano](guide.it.md#3-messaggi-privati-e-nodo-lxmf) · [English](guide.en.md#3-private-messages-and-the-lxmf-node)

## 4. Salas RRC y chat de proximidad

[Conectarse al Chat RRC](#conectarse-al-chat-rrc) · [Comandos y respuestas del hub](#comandos-y-respuestas-del-hub) · [Retomar la lectura](#retomar-la-lectura) · [Buscar un hub RRC](#buscar-un-hub-rrc) · [BLE](#ble) · [Entrar en ESP-NOW](#entrar-en-esp-now)

### Conectarse al Chat RRC

1. Abre **Mensajes → LoRa → Chat RRC**. Elige un hub anunciado o introduce el destino del servicio RRC de 32 dígitos hexadecimales que te facilite el administrador. Para usar TCP, configura también el host y el puerto en **Ajustes → Conexiones → Reticulum → Transporte IP**.
2. Entra en las salas que quieras seguir. Por defecto, el MAX busca el servicio guardado primero por Wi-Fi, después por LTE y por último por LoRa. Respeta las radios habilitadas, la prioridad IP elegida, la desactivación de datos móviles y el silencio de radio.
3. Tras un reinicio o un corte, el MAX intenta restablecer la conexión y vuelve a entrar en las salas guardadas en cuanto es posible. El perfil energético influye en la espera entre intentos. Para entregar mensajes hacen falta una ruta y un servicio accesible.

**Salir** elimina una sala de la recuperación automática. **Desconectar** la suspende para toda la sesión. Una sesión RRC por TCP puede mantener activos los datos LTE con la pantalla bloqueada incluso en modo **Bajo demanda**.

### Comandos y respuestas del hub

En **Mensajes → LoRa → Chat RRC**, abre una sala y elige **Más → Comandos**, o escribe `/help` y pulsa Intro. Elige `/who` para preguntar al hub quién está en la sala.

<img src="screens/es/commands-menu.png" width="196" alt="Menú de comandos de la sala RRC"> <img src="screens/es/commands-who.png" width="196" alt="Respuesta del hub a la consulta /who">

En **Más → Respuestas del hub** puedes recorrer todas las partes de la respuesta y leer los posibles errores. El hub puede reservar `/who` para los operadores. **Miembros conocidos** muestra a las personas que el MAX ha visto en la sala. Puede que ya hayan salido.

### Retomar la lectura

En **Mensajes → LoRa** verás por separado cuántos mensajes tienes sin leer en **LXMF directo** y en **Chat RRC**. Abre **Chat RRC** y elige una sala con un número junto al nombre. La marca **Sin leer** señala dónde retomar la lectura.

<img src="screens/es/lora-messages.png" width="182" alt="Menú LoRa con los contadores de LXMF y RRC"> <img src="screens/es/ux-rooms.png" width="182" alt="Lista de salas con mensajes sin leer"> <img src="screens/es/ux-room.png" width="182" alt="Historial de la sala con la marca Sin leer">

Toca el apodo subrayado para ver los datos disponibles. Solo puedes añadir al remitente si tiene una dirección LXMF válida. La hora se muestra en HH:MM. Los mensajes de otros días también muestran DD/MM/AA.

El MAX abre los mensajes guardados en la memoria interna incluso mientras se reconecta. El contador baja a medida que ves los mensajes en la pantalla desbloqueada. Si te saltas una página, sus mensajes siguen pendientes de lectura. La flecha hacia abajo te lleva al último mensaje y marca como leídos todos los anteriores de esa sala. Las respuestas de registro quedan en **Más → Respuestas del hub**. Al reconectar no aparecen avisos de historial local en el chat.

Pulsa **Mensajes anteriores** arriba o **Mensajes posteriores** abajo para cambiar de página. Si aparece **Historial no disponible**, pulsa **Reintentar**. El historial muestra los mensajes que el MAX ha recibido y guardado. Pueden faltar los que se enviaron durante una interrupción.

En **SMS** y **LXMF directo** puedes pasar de página con los mismos controles. Para leer un mensaje LXMF largo, pulsa **Mensaje completo** y después **Parte siguiente** o **Parte anterior**.

### Buscar un hub RRC

Elige un hub anunciado en la malla. La lista muestra el transporte, los saltos y los hubs guardados. Toca uno para conectarte, guardarlo u olvidarlo.

<img src="screens/es/rrc-usb.png" width="202" alt="Buscar un hub RRC">

**Conectar por dirección**

Si el hub no aparece, pide a su responsable el destino del servicio RRC de 32 dígitos hexadecimales. El host y el puerto de transporte TCP se configuran aparte en Reticulum por IP.

<img src="screens/es/rrc-usb-address.png" width="202" alt="Conectar por dirección">

**Alias y conexión**

Elige el nombre que verán los demás en la sala. El panel del hub permite cambiar de destino o desconectarte. Si te desconectas, sales de todas las salas hasta que vuelvas a conectar.

<img src="screens/es/rrc-hub.png" width="196" alt="Elegir hub"> <img src="screens/es/rrc-nickname.png" width="196" alt="Alias RRC">

**Directorio de salas**

Tras conectarte, actualiza la lista de todas las salas para consultar el directorio del hub. Tus salas muestran las conversaciones y el número de mensajes sin leer. Los participantes y quien gestiona el hub pueden leer lo que publicas.

<img src="screens/es/rrc-rooms.png" width="196" alt="Directorio"> <img src="screens/es/rrc-connected.png" width="196" alt="Hub RRC conectado">

**Entrar, escribir y salir**

Puedes entrar por nombre sin consultar el directorio. Si el nombre es nuevo, el hub podría crear una sala. Respeta el límite de bytes. Salir conserva el historial local. Si lo borras, las copias de los demás permanecen intactas.

<img src="screens/es/rrc-join.png" width="196" alt="Entrar por nombre"> <img src="screens/es/rrc-chat.png" width="196" alt="Conversación en la sala #rrc">

### BLE

En **Conexiones** encontrarás el interruptor BLE y el acceso a **Chat BT**. Esta radio permite intercambiar datos. No permite conectar auriculares ni micrófonos.

<img src="screens/es/bluetooth.png" width="202" alt="BLE">

**Chat BT**

Elige un nombre, busca un MAX cercano y compara los códigos de seis cifras. Acepta el emparejamiento solo si coinciden. Al salir de la aplicación o bloquear el MAX se detiene la búsqueda. Una conexión segura ya establecida puede seguir activa en segundo plano. Entre eventos de radio, la CPU puede entrar en reposo mientras el oscilador de cristal principal sigue funcionando.

<img src="screens/es/bluetooth-chat.png" width="196" alt="Buscar dispositivos"> <img src="screens/es/bluetooth-name.png" width="196" alt="Nombre BLE">

**Emparejar y enviar archivos**

El simulador muestra el emparejamiento, el chat y la selección de archivos. El protocolo conecta dos equipos y admite mensajes de hasta 120 bytes según el enlace y archivos de hasta 4 KiB. La tarjeta usa `/jacce/bt-outbox/` para envíos y `/jacce/bt-inbox/` para archivos aceptados.

<img src="screens/es/bluetooth-pair.png" width="182" alt="Código de emparejamiento"> <img src="screens/es/bluetooth-conversation.png" width="182" alt="Chat simulado"> <img src="screens/es/bluetooth-files.png" width="182" alt="Selector de archivos">

### Entrar en ESP-NOW

Activa el Wi-Fi en equipos compatibles que usen el mismo canal de radio. Elige un nombre e introduce la misma clave aleatoria de 128 bits en los dos equipos con 32 dígitos hexadecimales. La sala funciona sin Internet.

<img src="screens/es/esp-now.png" width="182" alt="Activar Wi-Fi"> <img src="screens/es/esp-now-name.png" width="182" alt="Nombre en ESP-NOW"> <img src="screens/es/esp-now-key.png" width="182" alt="Clave de la sala">

**Sala ESP-NOW**

Los mensajes admiten hasta 160 bytes. Cualquiera que conozca la clave puede escribir con cualquier nombre. Se guardan en memoria hasta 12 líneas y se borran al salir. No hay reenvío entre nodos ni acuse de recibo.

<img src="screens/es/esp-now-chat.png" width="202" alt="Sala ESP-NOW">

### BitchX · IRC   /   BitchR · RRC

Abre **BitchX** para IRC. Usa `/server +irc.example.org 6697 fox` para activar TLS. Sustituye el servidor y el apodo por los tuyos y entra con `/join #radio`. Consulta los comandos con `/help`.

Para RRC abre **BitchR** y elige un hub y una sala. Vuelve al hub con `/window 1` y revisa los mensajes pendientes con `/queue`.

| BitchX · IRC | Comando IRC | BitchR · RRC | Sala RRC |
| :---: | :---: | :---: | :---: |
| <img src="screens/es/bitchx.png" width="174" alt="BitchX · IRC"> | <img src="screens/es/bitchx-input.png" width="174" alt="Comando IRC"> | <img src="screens/es/bitchr.png" width="174" alt="BitchR · RRC"> | <img src="screens/es/bitchr-chat.png" width="174" alt="Sala RRC"> |


**Al cambiar de aplicación** · Las sesiones conectadas de BitchX y BitchR pueden seguir recibiendo mensajes. Desconéctate del servidor al terminar. Sal de la sala ESP-NOW para dejar de recibir sus mensajes.

[↑ Índice](#índice) · [Italiano](guide.it.md#4-stanze-rrc-e-chat-di-prossimità) · [English](guide.en.md#4-rrc-rooms-and-nearby-chat)

## 5. Utilidades, alarmas y agenda

[Ocho alarmas independientes](#ocho-alarmas-independientes) · [Calendario](#calendario) · [Notas de texto](#notas-de-texto)

**Utilidades**

Pulsa **U** en Inicio para abrir Utilidades, con Archivos y Podómetro. RSS está en Multimedia.

<img src="screens/es/utilities.png" width="202" alt="Utilidades">

### Ocho alarmas independientes

Antes de guardar una alarma, comprueba la fecha, la hora local y la zona horaria. Ajusta hora y minuto, elige una vez o a diario y selecciona una melodía. Toca una alarma guardada para modificarla, desactivarla o borrarla.

<img src="screens/es/alarms.png" width="196" alt="Lista de alarmas"> <img src="screens/es/alarm.png" width="196" alt="Configurar alarma">

**Sonido de alarma desde microSD**

En `Tono` → `Archivo de audio`, elige un MP3 o WAV PCM compatible de la microSD. Selecciona un tono de reserva por si falta la tarjeta o falla la reproducción.

<img src="screens/es/alarm-file.png" width="182" alt="Sin tarjeta"> <img src="screens/es/alarm-audio.png" width="182" alt="Elegir sonido"> <img src="screens/es/alarm-custom.png" width="182" alt="Melodía de reserva">

**Posponer o detener**

Pospón la alarma nueve minutos o detenla. Incluso en reposo o con la pantalla bloqueada, puede interrumpir la reproducción, la grabación y SSH, anular el silencio y subir el volumen temporalmente al 75 % como mínimo. Durante una llamada vibra si la vibración está activa. No suena con el equipo apagado. Prueba antes la alarma en tu MAX.

<img src="screens/es/alarm-ringing.png" width="202" alt="Posponer o detener">

**Calculadora científica**

Escribe expresiones con paréntesis y potencias. Pulsa `SCI` para usar raíces, logaritmos, constantes y trigonometría. Alterna entre grados y radianes con `DEG` y `RAD`. En grados, `sin(30)+2^3` da 8,5.

<img src="screens/es/calculator.png" width="196" alt="Calculadora"> <img src="screens/es/calculator-expression.png" width="196" alt="Expresión científica">

### Calendario

La semana empieza el lunes. Usa las flechas para cambiar de mes y `-1 año` o `+1 año` para cambiar de año. Toca el nombre del mes para elegir mes y año, o `Hoy` para volver a la fecha actual.

<img src="screens/es/calendar.png" width="196" alt="Vista mensual"> <img src="screens/es/calendar-jump.png" width="196" alt="Ir a una fecha">

**Vincular un evento a una tarea**

Toca una fecha para guardar un evento local de hasta 96 caracteres. Se admite uno por día. Marca `Mostrar también en Tareas` para añadirlo a la lista con su fecha. Al completarlo se actualiza el mismo evento.

<img src="screens/es/calendar-event.png" width="196" alt="Casilla para tareas"> <img src="screens/es/calendar-tasks.png" width="196" alt="Tarea vinculada">

**Tareas sin fecha**

En Tareas, toca `Nuevo` para añadir una tarea sin fecha límite. Puedes guardar hasta 64 tareas de 120 caracteres cada una. Marca la casilla para completarla. Toca el texto para editarla o pulsa `Eliminar` en la pantalla de edición.

<img src="screens/es/task-editor.png" width="196" alt="Crear una tarea"> <img src="screens/es/task-list.png" width="196" alt="Tarea independiente">

### Notas de texto

Guarda hasta 64 notas locales de 120 caracteres cada una. Toca una nota para editarla. Abre `Notas de voz` al principio de la lista para grabar o escuchar un audio.

<img src="screens/es/notes.png" width="196" alt="Lista de notas"> <img src="screens/es/note-editor.png" width="196" alt="Editor">

**Grabaciones locales**

En Notas → Notas de voz elige la memoria interna, la microSD o el cambio automático entre ambas. Permite el acceso al micrófono y pulsa Grabar. La radio y el reproductor se detienen. La grabación sigue en segundo plano. Pulsa Detener para guardarla en `/Voice/`. Las notas con U25 usan AU con G.711 µ-law mono a 8 kHz, unos 480 kB por minuto. HW indica compresión I²S y SW la alternativa por software.

En Notas o en **Ajustes → Dispositivo → Micrófono y notas de voz** selecciona **U25** para notas comprimidas o **U22** para notas WAV cortas con el módem encendido. U22 usa espacio temporal sin cifrar en el módem. Comprueba el tiempo estimado para cada destino.

Abre una nota AU o una grabación WAV anterior para reproducir, pausar, detener o saltar 10 o 60 segundos en ambos sentidos. Para eliminar una grabación, pulsa Eliminar, marca la casilla de confirmación y pulsa OK. La eliminación es irreversible. Las grabaciones locales están separadas de los mensajes LXMF.

<img src="screens/es/voice-notes.png" width="196" alt="Grabadora"> <img src="screens/es/voice-notes-sd.png" width="196" alt="Tarjeta necesaria">

<img src="screens/es/voice-controls.png" width="184" alt="Controles de audio"> <img src="screens/es/voice-delete.png" width="184" alt="Confirmar eliminación">

[↑ Índice](#índice) · [Italiano](guide.it.md#5-utilità-sveglie-e-agenda) · [English](guide.en.md#5-utilities-alarms-and-planner)

## 6. Mapas, noticias, música y lectura

[Mapas sin conexión](#mapas-sin-conexión) · [RSS y Atom](#rss-y-atom) · [Multimedia](#multimedia) · [Biblioteca](#biblioteca)

**Posición local**

En Utilidades → Navegación activa `GNSS` y luego `GPS local` para esta sesión. Verás la latitud y la longitud cuando el receptor obtenga una posición válida. Puedes consultar los mapas de la microSD sin señal de satélite.

<img src="screens/es/navigation.png" width="196" alt="Activar GPS"> <img src="screens/es/gps.png" width="196" alt="Coordenadas">

### Mapas sin conexión

Abre un mapa monocromo PBM P4 de hasta 224 × 240 píxeles. Para marcar la posición usa una proyección equirrectangular con el norte arriba. Junto a `map.pbm` coloca `map.pbm.bounds` con los límites oeste, sur, este y norte en grados decimales separados por espacios.

<img src="screens/es/map.png" width="196" alt="Mapa PBM"> <img src="screens/es/gps-map.png" width="196" alt="Posición simulada">

### RSS y Atom

1. Abre **Multimedia → RSS → Añadir favorito**. Introduce la URL directa de la fuente RSS o Atom, que suele ser distinta de la dirección del sitio web, y toca **Guardar favorito**.
2. Toca la dirección para abrir la fuente. Si aún no está en memoria, el MAX la descarga por Wi-Fi o datos móviles. Toca un titular para leer el resumen y el enlace. Elige **Actualizar** para obtener la última versión o **Reintentar** si falla la descarga.
3. Para recibir actualizaciones automáticas, toca la fila **RSS** debajo del favorito y elige un intervalo de 1 a 1440 minutos. Con **No** solo se actualiza manualmente. **Ahorro máximo** suspende las actualizaciones en segundo plano. Para borrar una dirección, elige **Eliminar favorito**. Si el Wi-Fi y los datos móviles están desactivados, las actualizaciones programadas en segundo plano esperan a que actives uno de los dos servicios.

Puedes guardar hasta 16 favoritos y leer hasta 32 entradas por fuente, incluso mientras escuchas la radio. El lector conserva hasta tres fuentes en memoria. Al cerrar RSS desde [Tareas](#gestor-de-tareas), liberas la memoria de las fuentes y suspendes las actualizaciones hasta volver a abrirlo. Se conservan los favoritos y los intervalos.

<img src="screens/es/rss.png" width="196" alt="Lector RSS y Atom"> <img src="screens/es/rss-add.png" width="196" alt="Añadir fuente">

### Multimedia

Pulsa **E** en Inicio y después **P** para el reproductor, **S** para la radio web, **L** para la biblioteca o **R** para RSS. La radio y la actualización de noticias requieren conexión IP.

<img src="screens/es/media.png" width="202" alt="Multimedia">

**Reproductor local**

Explora las carpetas, abre una pista y pulsa el botón de reproducción. Admite MP3 y WAV PCM de 16 bits, en mono o estéreo, de 8 a 48 kHz. Detén la reproducción en la misma pantalla. También puedes abrir archivos AU µ-law y AMR-NB. La reproducción continúa al cambiar de aplicación.

<img src="screens/es/player.png" width="196" alt="Elegir pista"> <img src="screens/es/playback.png" width="196" alt="Reproducción local">

**Radio por Internet**

Guarda una URL HTTP o HTTPS directa de una emisión MP3. Si el enlace abre la web de la emisora, busca la dirección de la emisión de audio. No se admiten redirecciones, listas de reproducción, AAC ni HLS. La radio sigue en segundo plano. Si pierde la conexión, reintenta cada 3 segundos durante un máximo de 15 minutos. Detener también cancela los reintentos.

<img src="screens/es/radio.png" width="196" alt="Radio por Internet"> <img src="screens/es/radio-add.png" width="196" alt="Añadir emisora">

**Emisoras y títulos**

Guarda hasta 16 emisoras favoritas. Cuando hay metadatos ICY, verás el título, la emisora y la tasa de bits. El contador indica los bytes recibidos durante la sesión.

<img src="screens/es/radio-favorites.png" width="196" alt="Emisoras guardadas"> <img src="screens/es/radio-playing.png" width="196" alt="Metadatos y tráfico">

### Biblioteca

Lee texto, código fuente Markdown, CSV, registros e imágenes PBM. Explora ZIP y EPUB y lee como texto los archivos TXT, HTML o XHTML de hasta 8 KiB. Prepara las páginas de los PDF en el ordenador con [`scripts/prepare-document.py`](../scripts/prepare-document.py).

<img src="screens/es/library.png" width="196" alt="Biblioteca"> <img src="screens/es/reader.png" width="196" alt="Lector de texto">

[↑ Índice](#índice) · [Italiano](guide.it.md#6-mappe-feed-musica-e-lettura) · [English](guide.en.md#6-maps-feeds-music-and-reading)

## 7. Archivos, movimiento, PING, TRACEROUTE y SSH

[Herramientas y radio por Internet](#herramientas-y-radio-por-internet) · [PING](#ping) · [Explorar las unidades del MAX](#explorar-las-unidades-del-max) · [Podómetro](#podómetro) · [Conexión SSH-2](#conexión-ssh-2)

### Herramientas y radio por Internet

- **PING** envía cinco solicitudes ICMP a un equipo. Muestra las respuestas, la pérdida de paquetes y los tiempos mínimo, medio y máximo de ida y vuelta.
- **TRACEROUTE** sigue la ruta hasta un destino IPv4. Muestra la dirección y el tiempo de respuesta de cada router que conteste, hasta un máximo de 30 saltos.
- Abre **Multimedia → Radio web** para escuchar una emisora. Para añadir una, consulta [Multimedia](#multimedia).

Abre **Herramientas** y pulsa **P** para PING o **T** para TRACEROUTE. Ambas aplicaciones usan la conexión Wi-Fi o LTE activa.

<img src="screens/es/tools.png" width="158" alt="Herramientas"> <img src="screens/es/ping.png" width="158" alt="PING"> <img src="screens/es/traceroute.png" width="158" alt="TRACEROUTE"> <img src="screens/es/stream-icy.png" width="158" alt="Radio por Internet">

### PING

PING y TRACEROUTE repiten la prueba hasta que los detengas. En los perfiles **Equilibrado** y **Eco rápido** siguen en segundo plano. Con **Ahorro máximo** se detienen al salir de la aplicación. Una sesión SSH puede seguir abierta al cambiar de aplicación. Ciérrala cuando termines.

Introduce un host o una dirección IPv4 y pulsa `Iniciar`. Cada fila indica el tiempo de ida y vuelta en milisegundos. RX/TX compara las respuestas recibidas con las peticiones enviadas.

<img src="screens/es/ping.png" width="202" alt="PING">

**TRACEROUTE**

Indica el destino e inicia el rastreo. Un asterisco marca un salto que no respondió a tiempo. Los siguientes aún pueden responder. El signo de exclamación indica un destino inalcanzable.

<img src="screens/es/traceroute.png" width="202" alt="TRACEROUTE">

### Explorar las unidades del MAX

Abre **Utilidades → Archivos**. Toca Interna, Módem o microSD para desplegar el árbol y vuelve a tocar para cerrarlo. Las carpetas aparecen antes que los archivos en cada página. Las rutas internas empiezan por `int:/` y las de la tarjeta por `/`.

<img src="screens/es/files-drives.png" width="184" alt="Unidades"> <img src="screens/es/files.png" width="184" alt="Árbol de carpetas">

**Nueva carpeta**

Ve al directorio donde quieras crearla, pulsa `Nueva carpeta` y escribe un nombre. Organiza grabaciones, documentos y mapas sin extraer la tarjeta.

<img src="screens/es/new-folder.png" width="202" alt="Nueva carpeta">

**Toque breve y pulsación larga**

Toca un archivo para abrirlo. Mantén pulsado un archivo o carpeta para ver propiedades y acciones. Si no hay visor, aparece el panel con **Abrir** desactivado. Un guion indica una fecha no disponible. Solo puedes borrar carpetas vacías. La carpeta del sistema `/jacce/` permanece oculta.

<img src="screens/es/file-actions.png" width="196" alt="Acciones del archivo"> <img src="screens/es/file-preview.png" width="196" alt="Vista previa">

**Extraer un archivo**

Toca un ZIP y elige una entrada para extraer. Indica una ruta libre. Se admiten entradas de hasta 8 KiB sin compresión o con Deflate. No se admiten ZIP64 ni archivos cifrados. Los EPUB se abren en Biblioteca.

<img src="screens/es/archive.png" width="202" alt="Extraer un archivo">

**Renombrar, mover y copiar**

**Renombrar** solo cambia el nombre. **Copiar como** acepta una ruta completa. Para varios archivos, pulsa **Seleccionar**, márcalos y elige **Copiar** o **Cortar**. Abre el destino y pulsa **Pegar**. Revisa la lista y confirma. La copia continúa al salir. Los nombres existentes bloquean la transferencia. Entre unidades, el MAX verifica cada copia antes de borrar el original.

<img src="screens/es/rename.png" width="196" alt="Ruta al renombrar"> <img src="screens/es/copy.png" width="196" alt="Ruta de la copia">

<img src="screens/es/files-multi.png" width="184" alt="Selección"> <img src="screens/es/files-folder.png" width="184" alt="Destino"> <img src="screens/es/files-paste.png" width="184" alt="Confirmación">

> [!WARNING]
> **Módem** requiere el PIN. Para abrir un archivo compatible debes autorizar una copia sin cifrar en `/Modem/` de la microSD. Cualquier persona con la tarjeta puede leerla. Borrar archivos de sistema del módem puede desactivar funciones.

### Podómetro

Elige una meta de 1000 a 20 000 pasos. Puedes pausar y reanudar el conteo sin perder el total. En `Avanzado` puedes poner el contador a cero.

<img src="screens/es/steps.png" width="202" alt="Podómetro">

**Activación por movimiento**

La activación por movimiento funciona aunque el podómetro esté en pausa. Puedes ajustarla en **Ajustes → Dispositivo → Movimiento**. Para activar las alertas de caída, abre **Ajustes → Notificaciones → Emergencia y SOS**, configura un destinatario de SMS o LXMF y confirma la activación del detector.

<img src="screens/es/motion.png" width="202" alt="Activación por movimiento">

### Conexión SSH-2

Introduce el servidor, el usuario y la contraseña. Para cambiar el puerto 22, abre `Avanzado`. Verifica la huella SHA256 de la clave del servidor con una fuente de confianza antes de introducirla. Si la huella no coincide, MAX se detiene antes de enviar la contraseña. Consulta al administrador del servidor antes de volver a intentarlo.

<img src="screens/es/ssh.png" width="196" alt="Datos de conexión"> <img src="screens/es/ssh-fingerprint.png" width="196" alt="Huella del servidor">

**Terminal por líneas**

Envía una línea cada vez y lee el resultado. `Interrumpir` equivale a Ctrl+C. La sesión puede terminar al salir, bloquear el MAX, recibir una llamada o sonar una alarma. El cliente usa autenticación por contraseña y carece de SFTP y aplicaciones gráficas de terminal.

<img src="screens/es/ssh-terminal.png" width="202" alt="Terminal por líneas">

[↑ Índice](#índice) · [Italiano](guide.it.md#7-file-movimento-ping-traceroute-e-ssh) · [English](guide.en.md#7-files-motion-ping-traceroute-and-ssh)

## 8. Juegos y puntuaciones

### Menú de juegos

Abre Juegos y elige un título. Durante la partida, `B` activa o desactiva la música y `M` los efectos. La barra espaciadora pausa y reanuda el juego.

<img src="screens/es/games.png" width="202" alt="Menú de juegos">

**Trail**

Usa `W A S D` para recoger señales. Cada señal alarga el rastro y deja menos espacio para girar. Evita los bordes y tu propio rastro.

<img src="screens/es/trail.png" width="202" alt="Trail">

**Rebound**

Lanza la pelota con `W` o Intro. Mueve la pala con `A` y `D` para dirigir la pelota hacia los objetivos. Vigila las vidas restantes y pulsa `S` para pausar.

<img src="screens/es/rebound.png" width="202" alt="Rebound">

**Stack**

Desplaza la pieza con `A D` y gírala con `P L`. Pulsa `S` para bajar un paso o `W` para dejarla caer. Con `O` o `H` la reservas. Completa filas para liberar espacio.

<img src="screens/es/stack.png" width="202" alt="Stack">

### Pausa y salida

La tecla táctil izquierda pausa el juego y pide confirmación para salir. Pulsa una tecla para reanudar. Si confirmas, pierdes la partida actual.

<img src="screens/es/pause.png" width="202" alt="Pausa y salida">

**Récords locales**

Cada juego guarda las diez mejores puntuaciones. Si entras en la clasificación, escribe tres letras o cifras antes de empezar otra partida.

<img src="screens/es/trail-scores.png" width="196" alt="Récords de Trail"> <img src="screens/es/stack-scores.png" width="196" alt="Récords de Stack">

[↑ Índice](#índice) · [Italiano](guide.it.md#8-giochi-e-classifiche) · [English](guide.en.md#8-games-and-scores)

## 9. Ajustes, USB y autonomía

[Buscar un ajuste](#buscar-un-ajuste) · [Perfiles de energía](#perfiles-de-energía) · [Elegir el modo USB](#elegir-el-modo-usb) · [Instalar o actualizar desde el navegador](#instalar-o-actualizar-desde-el-navegador) · [Configurar el MAX desde el navegador](#configurar-el-max-desde-el-navegador) · [Transferir archivos por USB](#transferir-archivos-por-usb) · [Zona horaria y GNSS](#zona-horaria-y-gnss) · [Respuesta de las teclas](#respuesta-de-las-teclas) · [Autorizar la configuración USB](#autorizar-la-configuración-usb) · [Iluminación y refresco](#iluminación-y-refresco) · [Reiniciar y apagar](#reiniciar-y-apagar)

### Buscar un ajuste

Pulsa `S` en la pantalla de aplicaciones para abrir **Ajustes**. Las cuatro secciones, **Buscar** y **?** caben en la primera pantalla. Entra en cada sección y desplázate para ver más opciones. La flecha superior izquierda te devuelve al nivel anterior.

- **Dispositivo** reúne el idioma, el reloj, la pantalla, las teclas, el movimiento y el micrófono. Aquí puedes cambiar el PIN, crear una copia de seguridad o apagar el MAX.
- **Conexiones** gestiona las radios, la SIM y las llamadas, la prioridad de Internet, el GNSS y los modos USB.
- **Notificaciones** permite elegir sonidos, vibraciones y vistas previas en la pantalla de bloqueo. Aquí también se configuran los contactos SOS.
- **Energía** muestra el estado de la batería, la autonomía y el consumo. Aquí puedes elegir el perfil energético.

Toca **Buscar** y escribe, por ejemplo, `PIN`, `LoRa` o `USB`. Toca un resultado para abrir la página correspondiente. Pulsa **?** para consultar la ayuda.

<img src="screens/es/settings.png" width="196" alt="Menú de ajustes"> <img src="screens/es/settings-search.png" width="196" alt="Búsqueda">

| Dispositivo | Conexiones |
| :---: | :---: |
| <img src="screens/es/settings-device.png" width="196" alt="Dispositivo"> | <img src="screens/es/settings-connections.png" width="196" alt="Conexiones"> |
| **Notificaciones** | **Energía** |
| <img src="screens/es/settings-notifications.png" width="196" alt="Notificaciones"> | <img src="screens/es/settings-energy.png" width="196" alt="Energía"> |

### Perfiles de energía

Abre **Ajustes → Energía → Perfil energético**. **Equilibrado** es el perfil predeterminado. Elige **Eco rápido** para realizar comprobaciones más frecuentes o **Ahorro máximo** para reducir la actividad en segundo plano. Los tres perfiles mantienen las radios que has seleccionado.

| Perfil | Apagado de luces por inactividad | Frecuencia mínima de CPU solicitada en reposo | Espera de recepción sin tráfico SSH / IRC |
| --- | ---: | ---: | ---: |
| Eco rápido | 45 s | 40 MHz | 30 / 50 ms |
| Equilibrado | 30 s | 20 MHz | 125 / 125 ms |
| Ahorro máximo | 15 s | 10 MHz | 250 / 250 ms |

Los valores de CPU corresponden al MAX alimentado por batería, bloqueado o en reposo, sin sesiones de datos móviles ni transferencias en curso. El MAX selecciona automáticamente una frecuencia compatible y puede subir hasta 240 MHz. Durante la apertura, el uso o el cierre de una conexión de datos móviles, solo **Ahorro máximo** solicita un mínimo de 40 MHz en las pausas. Las transferencias activas mantienen sus tiempos habituales.

La pantalla **Energía** muestra la carga restante y las estimaciones de autonomía. Para estimar la duración en reposo, deja el MAX bloqueado al menos 10 minutos con las mismas radios activas. En **Autonomía** verás la corriente y el consumo en reposo. Ajusta el intervalo de comprobación del módem en **Ahorro de energía**. Activa **Registro de energía** en la microSD para [comparar el consumo en tu MAX](energy.md) (en italiano). Desactívalo al terminar. En **Diagnóstico** encontrarás las mediciones detalladas.

En **Utilidades → Podómetro**, toca **Detener conteo** para conservar el total actual. Para apagar el sensor por completo desactiva también la activación por movimiento en **Dispositivo → Movimiento** y la detección de caídas en **Notificaciones → Emergencia y SOS**. Así se desactivan las alertas automáticas de caída.

<img src="screens/es/energy.png" width="158" alt="Energía"> <img src="screens/es/energy-profiles.png" width="158" alt="Perfil energético"> <img src="screens/es/steps-stopped.png" width="158" alt="Podómetro detenido"> <img src="screens/es/energy-help.png" width="158" alt="Ayuda">

### Elegir el modo USB

<img src="screens/es/usb-choice.png" width="196" alt="Solo carga, Serie y Almacenamiento"> <img src="screens/es/usb-settings.png" width="196" alt="Modo predeterminado, espera y acceso a archivos">

El MAX muestra el selector cuando detecta alimentación en el puerto USB, incluso al conectar un cargador de pared. Puedes dejar el MAX bloqueado para cargarlo. Para transferir datos, usa un ordenador de confianza y un cable de datos.

En **Ajustes → Conexiones → USB** puedes ajustar el comportamiento del MAX al conectarlo. Usa **Modo actual** para volver a abrir el selector.

- En **Modo predeterminado**, lee el aviso de seguridad y confirma si quieres que el MAX active **Serie** o **Almacenamiento** por defecto. Con el MAX desbloqueado, el ordenador podría acceder automáticamente al puerto o a los archivos al terminar la cuenta atrás.
- **Tiempo de selección** tiene un valor inicial de 10 segundos. Elige entre 1 y 120 segundos o indica **0** para mantener abierto el selector sin cuenta atrás ni selección automática.
- En **Acceso a archivos** puedes exigir el código de desbloqueo o una contraseña USB independiente para **Almacenamiento**, o desactivar esta comprobación adicional. Si la activas, se aplica incluso al terminar la cuenta atrás. Para cambiar la protección necesitas el código de desbloqueo. Usa de 6 a 64 caracteres ASCII imprimibles para la contraseña independiente, con al menos dos caracteres distintos y sin espacios al principio ni al final. El control de acceso USB no cifra los archivos.

**Desbloquea el MAX con el PIN para autorizar Serie o Almacenamiento.** También se aplica al terminar la cuenta atrás. El bloqueo cierra la configuración desde el navegador. Si ya has autorizado **Serie**, el puerto sigue disponible con el MAX bloqueado y puede reactivarse tras un reinicio de software o USB con la misma conexión. El MAX arranca bloqueado. Espera a que el ordenador vuelva a detectar el puerto y ábrelo de nuevo en el programa.

Usa solo un ordenador de confianza. Desconectar el cable, apagar el ordenador o suspender el puerto USB durante un periodo prolongado puede cerrar la sesión aunque el MAX siga cargándose. Elige **Solo carga** para revocar el acceso de inmediato. **Almacenamiento** y la [conexión compartida por USB](USB-LTE.md) requieren el uso exclusivo del puerto. El [mantenimiento del módem](#software-del-módem) requiere una autorización aparte en el MAX desbloqueado.

<img src="screens/es/baseband-usb.png" width="196" alt="Confirmación del mantenimiento del módem por USB">

El cargador de arranque de la ROM del dispositivo funciona independientemente de jacceOS. Al reiniciar, el ordenador puede detectar brevemente un puerto USB. Para iniciar el cargador de arranque, mantén pulsado **BOOT**, pulsa y suelta **RESET** y suelta **BOOT**.

### Instalar o actualizar desde el navegador

La [página USB](https://shapeless-knt.github.io/jacce/#es) siempre se abre en **Instalar o actualizar**. Para cambiar solo los ajustes, pulsa [**Configurar**](#configurar-el-max-desde-el-navegador). Usa un ordenador de confianza y un navegador compatible con Web Serial. Comprueba en la propia placa que sea un **MAX con módem A7682E**. La conexión USB solo identifica el chip.

| Operación | Cuándo elegirla |
| --- | --- |
| **Actualización de la aplicación** | Para conservar ajustes, claves y archivos. Requiere una aplicación jacceOS reconocida y la partición `app0` activa y estable. |
| **Instalación completa** | Para inicializar un MAX vacío o empezar de cero. **Borra los 16 MiB de memoria flash interna.** Sin las claves originales, los archivos cifrados de la tarjeta podrían quedar ilegibles. |

**¿Ya tienes la edición anterior de la 0.5e?** Crea una copia de seguridad y elige **Actualización de la aplicación**. El instalador reconoce la imagen anterior y escribe solo la aplicación. También puedes usar [`scripts/update-app.py`](../scripts/update-app.py) con `--port` y el puerto serie del MAX. Ejecútalo primero sin `--write` para comprobar el dispositivo y guardar una copia privada de la memoria flash. Añade `--write` para instalar la actualización. Ambos métodos conservan los ajustes, las claves y los archivos.

**Si el MAX no tiene menú de copias de seguridad**, guarda aparte los archivos de la tarjeta y elige primero **Actualización de la aplicación**, si es compatible. Crea la copia desde la nueva versión antes de una instalación completa. Si no puedes actualizar solo la aplicación y quieres conservar los datos, detente antes de borrar la memoria flash.

**Antes de una instalación completa**

La opción **Crear una copia en microSD antes de instalar** está activada por defecto. Completa estos pasos **antes de pulsar Conectar y comprobar**.

1. En el MAX, abre **Ajustes → Dispositivo → [Copia y restauración](#copia-en-microsd) → Crear copia**. Introduce el código solo en el MAX, pulsa **Siguiente → Reiniciar** y deja la tarjeta insertada. Cuando vuelva la pantalla de bloqueo, desbloquea el dispositivo y comprueba que en la página de la copia aparezca **Copia guardada en /jacce.txt.**
2. Elige [**Almacenamiento**](#transferir-archivos-por-usb). En el navegador, usa **Selecciona jacce.txt** para abrir `/jacce.txt` en la raíz de **jacce microSD**, o selecciona una copia local del mismo archivo. Guarda un duplicado aparte. La página comprueba en el ordenador la estructura del archivo cifrado sin pedirte el PIN ni enviar el archivo. El MAX autentica el contenido al restaurarlo.
3. Si has usado Almacenamiento, expulsa de forma segura todas las unidades del MAX desde el ordenador. Espera al reinicio y desbloquea el dispositivo. Crear la copia cierra la sesión serie aunque el cable siga conectado. Vuelve a elegir **Serie** en **Conexiones → USB → Modo actual**. Ahora marca la casilla del navegador para confirmar que es la copia más reciente de **este MAX** y que has vuelto al modo Serie.

Si no tienes datos que conservar, por ejemplo en un MAX vacío, desactiva **Crear una copia en microSD antes de instalar** y confirma **Continuar sin copia en microSD** solo si aceptas perder los datos y las claves. La copia privada de la memoria flash sigue siendo obligatoria.

**Conexión y escritura**

1. Mantén la batería conectada, cierra los monitores serie y conecta un solo MAX con un cable de datos. Si aparece el selector USB, desbloquea el MAX y elige **Serie**. Confirma el modelo, pulsa **Conectar y comprobar** y selecciona el puerto USB Serial/JTAG del MAX. La comprobación reinicia el dispositivo y suspende las llamadas y los mensajes.
2. Antes de cada escritura, pulsa **Guardar y verificar la copia de la flash · 16 MiB** para guardar en el ordenador los 16 MiB de memoria flash en un archivo `.bin`. Puede contener claves y contraseñas. Si el navegador lo descarga, vuelve a seleccionarlo para compararlo en el ordenador. Este archivo no incluye la microSD.
3. Revisa la operación elegida. Para actualizar, pulsa **Actualizar solo la aplicación**. La instalación completa requiere dos confirmaciones. Pulsa **Lo entiendo, continuar**, escribe `MAX` y pulsa **Borrar toda la memoria flash e instalar** solo si quieres eliminar todos los datos internos.
4. Mantén el cable conectado hasta terminar la verificación. La página comprueba la huella SHA-256 antes de la escritura y vuelve a leer los datos escritos. Tras el reinicio, comprueba la versión en **Ajustes → Dispositivo → General → Acerca de**. Para recuperar los datos después de una instalación completa, crea un código local y elige [**Restaurar copia**](#copia-en-microsd) en el MAX.

### Configurar el MAX desde el navegador

1. Elige **Configurar**. Rellena solo las secciones que quieras cambiar, incluso antes de conectar el dispositivo. **Comprobar ajustes** revisa el formato en el ordenador. El navegador no lee los ajustes guardados en el MAX.
2. Puedes añadir una red Wi-Fi por envío y configurar los servicios LTE, el perfil de energía, los sensores, la pantalla, las teclas y los avisos. En **Reticulum y chat RRC** indica el host y el puerto TCP, los datos IFAC si hacen falta y el destino RRC de 32 dígitos hexadecimales. **Eliminar** borra el IFAC solo de la interfaz elegida. En **LoRa** encontrarás los ajustes de radio y su propio IFAC.
3. Desbloquea el MAX y elige **Serie**. Inicia la conexión en el navegador y selecciona el puerto. En el MAX, abre **Ajustes → Conexiones → USB**. En **Configurar desde el ordenador**, pulsa **Iniciar → Sí**.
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

<img src="screens/es/drive-single.png" width="196" alt="Solo memoria interna"> <img src="screens/es/drive-double.png" width="196" alt="Memoria interna y microSD">

**Para terminar la transferencia**, espera a que finalice la escritura y expulsa de forma segura **todas** las unidades del MAX desde el ordenador. Si hay dos unidades, puedes expulsar una y seguir usando la otra. Cuando el MAX confirma al ordenador la expulsión de la última unidad, se reinicia en **Solo carga**. Puedes dejar el cable conectado. El selector USB permanece cerrado durante esta conexión aunque hayas elegido **Almacenamiento** como opción predeterminada. Para volver a abrirlo, ve a **Conexiones → USB → Modo actual**.

Algunos ordenadores completan la expulsión sin enviar el comando al MAX. Si la pantalla de **Almacenamiento** sigue abierta, desconecta el USB **solo cuando** el ordenador confirme que puedes retirar todas las unidades con seguridad.

[Detalles de almacenamiento](T-Deck-MAX.md#file-e-modalità-usb).

**Idioma**

En **Dispositivo → General → Idioma** elige español, italiano o inglés. El cambio se aplica al instante y queda guardado. El buscador de ajustes reconoce las etiquetas del idioma seleccionado.

<img src="screens/es/language.png" width="196" alt="Elegir idioma"> <img src="screens/es/language-help.png" width="196" alt="Ayuda sobre el idioma de los menús">

**Nombre y accesos rápidos**

En **Dispositivo → General → Acerca de → Nombre del dispositivo** elige un nombre de hasta 16 caracteres. LXMF, RRC, Chat BT y ESP-NOW lo usan si no defines otro en la aplicación. En **Dispositivo → Teclado y botones** puedes ocultar las letras de acceso rápido de los iconos.

<img src="screens/es/device.png" width="196" alt="General"> <img src="screens/es/device-name.png" width="196" alt="Nombre del dispositivo">

### Zona horaria y GNSS

En **Dispositivo → General → Fecha y hora** elige la zona horaria local para el calendario y las alarmas. Activa GNSS para ajustar el reloj mediante los satélites. Si el MAX se queda sin alimentación, comprueba la hora antes de programar una alarma.

<img src="screens/es/clock.png" width="196" alt="Fecha y hora"> <img src="screens/es/time-zone.png" width="196" alt="Zona horaria">

**Ajuste manual de la hora**

Sin red ni señal de satélite, introduce año, mes, día, hora y minuto en formato local de 24 horas. Si están activos, GNSS y NTP pueden corregir el reloj.

<img src="screens/es/clock-entry.png" width="202" alt="Ajuste manual de la hora">

**Hora de red**

Activa NTP automático, comprueba la sincronización y elige un servidor por nombre o IPv4. Puedes restablecer `pool.ntp.org`. Se usa la conexión IP activa sin iniciar LTE solo para ajustar el reloj. NTP funciona sin autenticación.

<img src="screens/es/ntp.png" width="196" alt="Hora de red"> <img src="screens/es/ntp-server.png" width="196" alt="Servidor NTP">

### Respuesta de las teclas

Abre **Notificaciones → Sonidos y vibración** para configurar por separado la vibración y el sonido de las teclas y los controles. Los perfiles de notificación son independientes. En **Dispositivo → Teclado y botones**, pulsa `Restaurar valores` para recuperar las funciones originales de los botones.

<img src="screens/es/keys.png" width="196" alt="Teclas"> <img src="screens/es/keys-reset.png" width="196" alt="Restaurar valores">

**Botón lateral BOOT**

Con el MAX desbloqueado, una pulsación puede bloquearlo, volver a Inicio o no hacer nada. En la pantalla de bloqueo pulsa BOOT una vez para activar el reposo y otra para despertar el MAX. Si el teclado del PIN está abierto, BOOT lo cierra. Cinco pulsaciones rápidas siempre abren el panel de emergencia.

<img src="screens/es/side-key.png" width="196" alt="Asignar botón lateral"> <img src="screens/es/keys-help.png" width="196" alt="Uso de BOOT">

**Tres teclas táctiles**

Personaliza el corazón, el círculo y la tecla Intro. Puedes volver, ir a Inicio, ejecutar la acción principal, cambiar de página, abrir LXMF, consultar el nodo, sincronizar, bloquear o grabar una nota. Elige `Ninguna` para desactivar una tecla.

<img src="screens/es/left-key.png" width="182" alt="Tecla izquierda"> <img src="screens/es/center-key-lxmf.png" width="182" alt="Tecla central"> <img src="screens/es/right-key-voice.png" width="182" alt="Nota de voz con la tecla derecha">

**Encendido y reinicio**

El botón de encendido actúa sobre el circuito de alimentación. RST reinicia el equipo y tiene una función fija. Mantén BOOT pulsado al reiniciar para entrar en el modo de descarga del firmware.

<img src="screens/es/keys-reset-help.png" width="202" alt="Encendido y reinicio">

### Autorizar la configuración USB

Conecta un ordenador de confianza, desbloquea el MAX y elige `Serie`. Selecciona el puerto en el navegador. En el MAX abre Conexiones → USB → Configurar desde el ordenador. Pulsa `Iniciar` y confirma. La ventana de recepción dura dos minutos y admite una sola configuración.

<img src="screens/es/usb-settings.png" width="196" alt="Configuración USB"> <img src="screens/es/usb-consent.png" width="196" alt="Autorización">

**Revisar y aplicar**

Comprueba en el MAX los valores recibidos. Las claves y contraseñas aparecen ocultas. Pulsa `Aplicar` o cancela. Bloquear el equipo o salir cierra la sesión. Después comprueba la red y los ajustes guardados.

<img src="screens/es/usb-review.png" width="202" alt="Revisar y aplicar">

### Iluminación y refresco

Ajusta la luz frontal en **Dispositivo → Pantalla y texto**. Para el teclado, abre **Dispositivo → Teclado y botones → Luz del teclado**. Si quedan rastros de una imagen anterior, pulsa `Limpiar pantalla` para forzar un refresco completo del panel de tinta electrónica.

<img src="screens/es/display.png" width="196" alt="Pantalla y fuentes"> <img src="screens/es/refresh.png" width="196" alt="Refresco completo">

**Fuentes y legibilidad**

Previsualiza Open Sans, Atkinson, DejaVu Mono y ProgCleanCo. Elige texto compacto, estándar o grande. La barra de estado mantiene su propio tamaño y los botones adaptan las etiquetas al espacio disponible.

<img src="screens/es/fonts.png" width="196" alt="Familias tipográficas"> <img src="screens/es/font-size.png" width="196" alt="Tamaño del texto">

**Fondos incluidos**

Elige el refugio, la antena parabólica o el Cyberdeck. Vuelve a la pantalla de bloqueo para ver cómo se distribuyen la imagen, la hora y la fecha.

<img src="screens/es/wallpapers.png" width="182" alt="Elegir fondo"> <img src="screens/es/wallpaper-dish.png" width="182" alt="Parabólica"> <img src="screens/es/wallpaper-cyberdeck.png" width="182" alt="Cyberdeck">

**Fondo personalizado**

Prepara un BMP monocromo de 240 × 320 píxeles y un bit con [`scripts/lockscreen-wallpaper.py`](../scripts/lockscreen-wallpaper.py). Cópialo a `/jacce/lockscreen.bmp` en la microSD y pulsa `Importar de SD`. Cualquiera puede ver la imagen sin el código.

<img src="screens/es/wallpaper-import.png" width="202" alt="Fondo personalizado">

**Acerca de**

En **Ajustes → Dispositivo → General → Acerca de** verás la versión de jacceOS y el modelo del módem. Desplázate hasta el final de los créditos para comprobar el nivel de batería y si hay una microSD.

<img src="screens/es/about.png" width="202" alt="Acerca de">

### Reiniciar y apagar

En **Ajustes → Dispositivo → Reinicio y apagado** puedes reiniciar o apagar. Para apagar por completo desconecta la alimentación USB. La pantalla conserva la última imagen sin corriente. Mantén pulsado el botón de encendido para volver a arrancar.

<img src="screens/es/power.png" width="196" alt="Menú de energía"> <img src="screens/es/off.png" width="196" alt="Apagado">

**Reposo**

Cuando el MAX funciona con batería, si la búsqueda de red continúa tras el periodo de inactividad del [perfil energético](#perfiles-de-energía), el símbolo deja de parpadear en la pantalla de bloqueo. La intensidad de la señal y la tecnología de red siguen actualizándose. El reloj y las notificaciones se actualizan en sus respectivas zonas.

Pulsa BOOT una vez en la pantalla de bloqueo. El reloj deja de actualizarse en pantalla y se apagan las luces. Toca la pantalla o mueve el equipo si activaste esa opción. Volverás a la pantalla de bloqueo. Las radios y los servicios activos pueden seguir consumiendo energía.

<img src="screens/es/sleep.png" width="202" alt="Reposo">

[↑ Índice](#índice) · [Italiano](guide.it.md#9-impostazioni-usb-e-autonomia) · [English](guide.en.md#9-settings-usb-and-battery-life)

## 10. Wi-Fi, LTE y SIM

[Señal de red](#señal-de-red) · [LTE en los controles rápidos](#lte-en-los-controles-rápidos) · [Conectividad y autonomía](#conectividad-y-autonomía) · [Conexiones](#conexiones) · [Módem y registro de red](#módem-y-registro-de-red) · [Estado de la SIM, PIN y PUK](#estado-de-la-sim-pin-y-puk) · [APN y datos](#apn-y-datos) · [Software del módem](#software-del-módem) · [Consola AT](#consola-at)

### Señal de red

**Wi-Fi en la barra de estado.** En Inicio, en la pantalla de bloqueo, en los menús y en las aplicaciones, el icono aparece tachado si el Wi-Fi está apagado y en gris si está encendido sin conexión. Parpadea como el de LTE mientras se conecta. Las barras usan los mismos umbrales que **Ajustes → Conexiones → Wi-Fi**, sin buscar redes de nuevo.

| Barras | 4 | 3 | 2 | 1 | 0 |
| --- | --- | --- | --- | --- | --- |
| Señal (dBm) | ≥ −55 | −65…−56 | −75…−66 | −85…−76 | < −85 o desconocida |

- **Red móvil.** Las barras indican la intensidad de la señal y el distintivo identifica la red actual. El MAX distingue entre búsqueda de red, ausencia de señal y módem apagado. Consulta el [perfil del módem](T-Deck-MAX.md).
- **SMS y datos.** Los SMS admiten tildes y mensajes de varias partes. Elige el [perfil de Internet de la SIM](apn-directory.md), controla el consumo y [comparte la conexión LTE por USB](USB-LTE.md).

### LTE en los controles rápidos

Toca la barra de estado y después el primer botón de la esquina superior izquierda. Elige los servicios o, con el módem encendido, abre **Tecnología de red** para cambiar la preferencia. También puedes elegir los servicios en **Ajustes → Conexiones → Red móvil → Servicios móviles**.

| Opción | Servicios en el MAX |
| --- | --- |
| **Apagado** | Módem apagado. |
| **Solo datos** | Solo datos móviles. Puedes leer los SMS guardados. Las llamadas ordinarias salientes y el envío de SMS quedan desactivados. |
| **Voz y SMS** | Llamadas y SMS sin datos móviles. |
| **Voz, SMS y datos** | Llamadas, SMS y datos. |

**Solo datos es un ajuste del dispositivo.** La red aún puede entregar llamadas y mensajes. El MAX silencia las llamadas entrantes sin rechazarlas y guarda los SMS recibidos sin avisar. Las llamadas pueden aparecer como perdidas. Para llamar y enviar SMS, elige **Voz y SMS** o **Voz, SMS y datos**. Los controles de emergencia siguen disponibles. Al volver a activar los datos, el MAX recuerda tu elección entre **Bajo demanda** y **Siempre activo**.

### Conectividad y autonomía

**Inicio y recuperación de la red.** Si el MAX se reinicia con el módem encendido, busca un canal de comandos CMUX ya abierto antes de usar la tecla de encendido del módem. Después de una llamada o de recuperar el módem, una solicitud de datos pendiente puede reanudarse en cuanto quede libre la línea. El firmware nunca vuelve a marcar el número.

**Datos LTE.** Si el módem rechaza repetidamente la negociación de IPv4 con un perfil de doble pila, el MAX puede pasar a IPv4 en el mismo APN de Internet. Antes comprueba la SIM, el registro IMS y las operaciones en curso. El cambio reinicia brevemente la radio y puede interrumpir el servicio. El perfil IMS se mantiene intacto.

**Recibir llamadas con la pantalla bloqueada.** Elige **Voz y SMS** o **Voz, SMS y datos**. El módem puede avisar de llamadas y mensajes mientras la CPU está en reposo. En **Energía → Ahorro de energía → Intervalo de control del módem** elige el límite para la comprobación de respaldo. En reposo el intervalo también depende del perfil energético. Si la señal de activación es intermitente, elige **3 s** para realizar comprobaciones frecuentes. En ese caso, con intervalos largos podrías perder llamadas breves. El servicio y VoLTE dependen de la cobertura, la SIM, el operador y el módem.

### Conexiones

Abre **Ajustes → Conexiones** para activar Wi-Fi, BLE, LoRa y GNSS. En **Red móvil** encontrarás el módem y la SIM. En una instalación nueva, el Wi-Fi, el módem y los datos móviles están desactivados. Activa las conexiones que necesites y elige cuál deben usar primero las aplicaciones en **Prioridad de Internet**.

<img src="screens/es/connections.png" width="202" alt="Conexiones">

**Redes Wi-Fi guardadas**

jacceOS prueba hasta ocho redes en el orden indicado, empezando por la última añadida. Toca una red para cambiar sus ajustes IP u olvidarla. El dispositivo almacena las contraseñas Wi-Fi sin cifrar.

<img src="screens/es/wifi.png" width="196" alt="Estado del Wi-Fi"> <img src="screens/es/wifi-saved.png" width="196" alt="Opciones de red">

**Buscar redes y añadir redes ocultas**

Pulsa `Añadir red` para buscar. Si la red está oculta, abre `Otra red` e introduce el nombre exacto y la contraseña. Deja la contraseña en blanco solo en redes abiertas.

<img src="screens/es/wifi-scan.png" width="196" alt="Buscar redes"> <img src="screens/es/wifi-hidden.png" width="196" alt="Red oculta">

**DHCP e IPv4 fija**

DHCP asigna la dirección y el DNS automáticamente. Para configurarlos a mano, indica una dirección libre, la máscara, la puerta de enlace, el DNS principal y, si quieres, un segundo DNS. Cada red conserva sus propios ajustes.

<img src="screens/es/wifi-ip.png" width="196" alt="Opciones de dirección"> <img src="screens/es/wifi-static.png" width="196" alt="Formulario de IPv4 fija">

### Módem y registro de red

En **Ajustes → Conexiones → Red móvil** comprueba la red actual y la señal. Si el módem está apagado, elige un servicio en **Servicios móviles**. Para cambiar de red usa una SIM desbloqueada y espera a que terminen las llamadas y otras operaciones del módem.

**Tecnología de red** determina qué redes puede usar el módem. Elige **Automático** para permitir 4G LTE y 2G GSM, **Solo LTE 4G** para limitar la conexión a celdas LTE o **Solo GSM 2G** para usar celdas GSM. Toca **Aplicar** para confirmar. En modo solo LTE, las llamadas requieren VoLTE. La red GSM negocia GPRS o EDGE para los datos. No se seleccionan por separado. Las opciones disponibles dependen del módem.

La marca indica la preferencia confirmada por el módem. **Red actual** y la sigla en la esquina superior izquierda de las barras indican la tecnología detectada. **2G** significa GSM, **G** GPRS, **E** EDGE y **4G** LTE. La sigla desaparece si se pierde el registro o si los datos del módem no coinciden durante un cambio de red. Para comprobar el acceso a Internet, consulta **Enlace de datos** en **Diagnóstico** y actualiza una fuente mediante datos móviles con el Wi-Fi apagado.

**Disponibilidad de 2G.** Necesitas cobertura GSM, acceso autorizado para la SIM y, para los datos, el servicio de paquetes del operador. La confirmación de la preferencia no garantiza el registro. Si el módem deja de responder tras elegir 2G, el MAX puede intentar recuperar el servicio en modo **Automático**. Comprueba la red actual antes de contar con el servicio.

**Selección de red** determina qué operador usar. Es independiente de la tecnología de radio.

1. Para que el módem y la SIM elijan, toca **Automático** y confirma.
2. Para elegir a mano, toca **Buscar redes**. El módem comprueba su estado, se desconecta temporalmente e intenta recuperar la selección anterior al terminar. **Puede tardar varios minutos y retrasar llamadas, incluso SOS.** Inicia la búsqueda cuando puedas quedarte sin servicio.
3. Comprueba el nombre, el código numérico y la tecnología de cada red. Un mismo operador puede aparecer varias veces. Toca una red que se pueda seleccionar, confirma y espera el resultado. La SIM debe tener permiso para acceder a la red y la itinerancia puede generar cargos.
4. La selección manual queda asociada a la SIM. Si sales de la zona de cobertura, vuelve a **Automático**. Si sigues sin señal, comprueba también **Tecnología de red**.

Para elegir una red GSM concreta sin limitar las tecnologías permitidas, mantén **Tecnología de red → Automático**. En **Selección de red → Buscar redes**, elige la fila **GSM** o **EDGE** de tu operador y toca **Aplicar**. Una fila disponible indica que el MAX ha detectado la red. Espera al registro antes de usar los datos. Para volver a dejar la elección al módem, elige **Automático** también en **Selección de red**.

Si el módem se apaga de forma inesperada, **Reiniciar módem** permite reintentar sin cambiar los ajustes de voz y datos. Si hay una alerta de tensión, revisa antes la batería y la alimentación. Si el módem sigue encendido, espera a que la alimentación sea estable antes de apagarlo y encenderlo de nuevo en **Servicios móviles**.

Consulta **Teléfono → Voz e IMS** para comprobar la disponibilidad de VoLTE. **Datos móviles** incluye los [ajustes de APN y conexión](#apn-y-datos) y el **Uso de datos**.

Las redes de las imágenes son ejemplos del simulador.

<img src="screens/es/radio-technology.png" width="196" alt="Tecnología de red"> <img src="screens/es/operator-scan.png" width="196" alt="Selección de red"> <img src="screens/es/quick-gsm.png" width="196" alt="Controles rápidos GSM">

Si el módem deja de responder durante el registro, abre **Red móvil → Tecnología de red** o **Selección de red → Recuperación de red**. Elige **Automático** o **Solo LTE 4G** y confirma. El módem guarda esta selección. El teléfono comprueba la SIM, aplica la selección en cuanto responde el módem y vuelve a leerla. Confirmar el modo no garantiza la cobertura. Si la búsqueda termina bien pero falla la reconexión, la lista sigue visible con un aviso hasta que cambie la sesión o la SIM.

<img src="screens/es/recover-network.png" width="196" alt="Recuperación de la red móvil">

<img src="screens/es/mobile.png" width="196" alt="Red móvil"> <img src="screens/es/modem-off.png" width="196" alt="Apagar el módem">

### APN y datos

1. Abre **Ajustes → Conexiones → Red móvil → Datos móviles → Punto de acceso** para consultar el perfil. Antes de cambiarlo, elige **Servicios móviles → Voz y SMS**, termina las llamadas y espera a que se desconecten los datos. Mantén el módem encendido y la SIM desbloqueada.
2. Elige **Revisar APN** para la comprobación automática o **APN manual** para introducir el APN de Internet del operador. Usa hasta 62 caracteres entre letras, cifras, puntos y guiones. Omite las contraseñas y los perfiles IMS y MMS. Guarda y confirma. La radio puede reiniciarse.
3. Comprueba el valor leído del módem y vuelve a activar los servicios de datos que necesites. **IPv4 para PPP** limita el perfil a IPv4 y puede interrumpir IPv6 y VoLTE. Usa **Revisar APN** para restablecer IPv4 e IPv6 en el perfil guardado.

**Datos móviles bajo demanda**

Elige **Solo datos** o **Voz, SMS y datos**. En **Ajustes → Conexiones → Red móvil → Datos móviles → Conexión** selecciona **Bajo demanda**. Si la prioridad de Internet lo permite, las aplicaciones, la sincronización y los mensajes en cola durante 15 segundos pueden activar los datos móviles. La **Sincronización periódica** viene desactivada. Puedes elegir 15 o 30 minutos, una hora o dos. Para mantener la conexión, elige **Siempre activo**, que consume más batería.

<img src="screens/es/mobile-data.png" width="202" alt="Datos móviles bajo demanda">

### Estado de la SIM, PIN y PUK

Abre **Ajustes → Conexiones → Red móvil → SIM**. Actualiza la información de la SIM para consultar la red, el operador y los intentos restantes si están disponibles. Introduce el PIN cuando se solicite. Para desbloquear la SIM, usa el PUK del operador y confirma un PIN nuevo. Los errores repetidos pueden bloquearla de forma permanente.

<img src="screens/es/sim.png" width="182" alt="Estado de la SIM"> <img src="screens/es/sim-pin.png" width="182" alt="PIN de la SIM"> <img src="screens/es/sim-puk.png" width="182" alt="PUK de la SIM">

**Diagnóstico del módem**

Abre **Ajustes → Conexiones → Red móvil → Diagnóstico**. Consulta el operador, la tecnología en uso, el enlace de datos, el APN y la disponibilidad de VoLTE. Para más detalles, elige **Red y señal**, **Registro**, **SMS** o **Eventos recientes**. Actualiza las lecturas si hace falta.

<img src="screens/es/modem.png" width="202" alt="Diagnóstico del módem">

### Software del módem

Abre **Ajustes → Conexiones → Red móvil → Módem** para consultar el modelo y la revisión. Toca **Funciones compatibles** para ver qué comandos ha reconocido el módem. **+** significa disponible, **−** no disponible y **?** sin comprobar. Que el módem reconozca un comando GSM o IMS no garantiza el servicio de red.

Actualizar jacceOS conserva el software del módem. Para modificarlo necesitas un paquete diferencial LFOTA oficial, llamado *delta*, para la variante de hardware y las revisiones exactas de origen y destino. Volver a una versión anterior o cambiar de rama requiere un delta específico y la autorización del fabricante. Una imagen completa MADL requiere el puerto USB nativo del módem. Nunca la uses como delta.

1. Termina las llamadas, las operaciones de la SIM y la conexión compartida. Elige **Servicios móviles → Voz y SMS**, espera a que se desconecten los datos y conecta el USB con la batería al 60 % como mínimo. Durante el mantenimiento se suspenden todas las llamadas, incluidas las de emergencia. Ten otro teléfono a mano.
2. Abre **Módem → Firmware** y elige un método de transferencia.
   - **Desde la microSD**, prepara `/lfota.bin` y `/jacce/lfota.txt` con la [utilidad de mantenimiento](baseband-cli.md) y elige **Verificar delta de microSD**. Si el manifiesto indica una dirección HTTPS, también puedes comprobar la fecha, la hora y la conexión y elegir **Descargar delta**. Comprueba **Versión verificada** antes de elegir **Instalar delta → Iniciar**.
   - **Por el puerto serie**, elige **Serie**, cierra los demás programas que usan el puerto y toca **Banda base USB → Iniciar**. Ejecuta `scripts/jacce-baseband.py` con `--port` y el nombre del puerto. Añade `--offline` para consultar solo la revisión y la compatibilidad con LFOTA. Para transferir un paquete, sigue las [instrucciones del catálogo](baseband-cli.md#con-il-computer). Autoriza cada sesión nueva en el MAX.
3. Antes de escribir, compara la operación, las revisiones y el SHA-256 de la pantalla con los datos del proveedor recibidos por un canal independiente. Si todo coincide, mantén pulsado **BOOT** durante 3 segundos antes de que transcurran 90 segundos. En caso de duda, deja que caduque la solicitud. Mantén conectados la alimentación, el cable y la tarjeta hasta la comprobación final de la revisión.

### Consola AT

Abre **Ajustes → Conexiones → Red móvil → Módem → Consola AT**. **Lista de comandos** ofrece 30 consultas en cinco grupos. También puedes escribir o editar una línea de hasta 160 caracteres ASCII. Usa mayúsculas para el nombre del comando. Prueba `AT+CSQ` para consultar la señal o `AT+CGPADDR=1` para la dirección IP del primer contexto. Toca **Enviar** y lee la respuesta. La compatibilidad depende de la versión del módem.

<img src="screens/es/at-console.png" width="196" alt="Comando AT"> <img src="screens/es/at-groups.png" width="196" alt="Categorías AT"> <img src="screens/es/at-reply.png" width="196" alt="Respuesta del módem">

Los comandos que pueden modificar el módem piden confirmación. Pueden interrumpir el servicio o cambiar parámetros persistentes que la copia de jacce no gestiona. Evita introducir credenciales y protege las respuestas que contengan datos personales. No encadenes comandos. Usa los menús específicos de red, SIM, SMS y llamadas. La consola restringe los comandos interactivos y los que interfieren con la comunicación del módem.

**Servicios USSD**

Introduce el código facilitado por tu operador. Lee la respuesta o cancela la petición en la página de la SIM. La disponibilidad depende de la red y del módem. El MAX no admite aplicaciones SIM Toolkit.

<img src="screens/es/ussd.png" width="196" alt="Consulta USSD"> <img src="screens/es/ussd-reply.png" width="196" alt="Respuesta USSD">

**Uso de datos**

Abre **Red móvil → Datos móviles → Uso de datos**. Consulta los bytes PPP recibidos y enviados por la red móvil. Hay contadores separados para el total, el mes y el uso desde el último reinicio del contador. `Restablecer contador` solo borra este último. El mes requiere una fecha válida. Las cifras excluyen Wi-Fi, voz y SMS y pueden diferir de la factura.

<img src="screens/es/data-totals.png" width="196" alt="Datos enviados y recibidos"> <img src="screens/es/data-reset.png" width="196" alt="Reinicio del contador parcial">

**Compartir por USB**

Con los datos móviles activos y el cable USB conectado, termina las llamadas y las operaciones del módem. En **Ajustes → Conexiones → USB → Compartir por USB**, elige **RNDIS** o **ECM** según admita tu ordenador y confirma. Compartir la conexión interrumpe el puerto serie USB y puede generar cargos por datos. Para finalizar, vuelve a la misma opción y confirma el reinicio.

[↑ Índice](#índice) · [Italiano](guide.it.md#10-wi-fi-lte-e-sim) · [English](guide.en.md#10-wi-fi-lte-and-sim)

## 11. Ajustes de LoRa y Reticulum

[Gravity y las rutas de Reticulum](#gravity-y-las-rutas-de-reticulum) · [Radio y perfil LoRa](#radio-y-perfil-lora) · [Nodo de transporte TCP](#nodo-de-transporte-tcp) · [Claves de acceso IFAC](#claves-de-acceso-ifac)

### Gravity y las rutas de Reticulum

Abre **Ajustes → Conexiones → Reticulum → Enrutamiento**. Introduce un número entero de 32 bits con signo para **LoRa**, **TCP por Wi-Fi** y **TCP por LTE**. Pulsa **Guardar**. Los tres valores empiezan en `0`. Déjalos a cero si quieres conservar las preferencias predeterminadas.

En el ejemplo, LoRa tiene el valor `1`, TCP por Wi-Fi `2` y TCP por LTE `-1`. En rutas equivalentes, el MAX prefiere TCP a LoRa cuando usa Wi-Fi y LoRa a TCP cuando usa LTE.

Cuando dos anuncios tienen la misma marca temporal de emisión y la ruta nueva tiene los mismos saltos o menos, un valor de Gravity estrictamente mayor puede dar preferencia a la nueva ruta. Un anuncio más reciente sigue teniendo prioridad. **Conexiones → Prioridad de Internet** determina por separado la conexión IP. Para TCP solo cuenta el enlace activo.

<img src="screens/es/quick-controls.png" width="196" alt="Controles rápidos con voz, SMS y datos"> <img src="screens/es/gravity.png" width="196" alt="Gravity para LoRa y TCP">

### Radio y perfil LoRa

Abre **Ajustes → Conexiones → LoRa**. Puedes mantener la recepción y desactivar la transmisión por separado. Revisa región, frecuencia, ancho de banda, factor de expansión y tasa de codificación. Los nodos requieren parámetros compatibles. La pantalla muestra el perfil del firmware.

<img src="screens/es/lora.png" width="196" alt="Radio LoRa"> <img src="screens/es/lora-profile.png" width="196" alt="Perfil de radio">

**Antena y potencia**

En **Conexiones → LoRa** están **Potencia TX** y **Antena**. Si usas SMA, conecta una antena adecuada para la banda antes de seleccionarla. Comprueba qué antena, potencia radiada y tiempo de transmisión están permitidos en tu zona. Los valores de las imágenes son ejemplos del simulador.

<img src="screens/es/lora-power.png" width="196" alt="Potencia de transmisión"> <img src="screens/es/lora-antenna.png" width="196" alt="Elección de antena">

**Identidad y anuncios**

Abre **Conexiones → Reticulum**. Comprueba el nombre y la dirección LXMF. En **Anuncios** puedes anunciar el nodo cada 30 minutos o cada una, dos o seis horas. Si desactivas los anuncios periódicos, puedes enviar uno desde el panel del nodo LXMF.

<img src="screens/es/reticulum.png" width="196" alt="Ajustes de Reticulum"> <img src="screens/es/announce.png" width="196" alt="Intervalo de anuncios">

### Nodo de transporte TCP

En Ajustes → Conexiones → Reticulum → Transporte IP introduce el host y el puerto proporcionados por el administrador. Este enlace transporta tráfico de Reticulum. Para entrar en una sala también necesitas elegir un hub RRC. Borra el campo del host para eliminar el nodo TCP.

<img src="screens/es/reticulum-ip.png" width="196" alt="Reticulum por IP"> <img src="screens/es/tcp-node.png" width="196" alt="Transporte TCP">

**Prioridad de Internet**

Abre **Ajustes → Conexiones → Prioridad de Internet**. Consulta la conexión activa y elige si prefieres el Wi-Fi o la red móvil. También puedes limitar el acceso a una de las dos. La elección se aplica a todas las aplicaciones. Activa cada conexión por separado. Reticulum usa un solo enlace IP a la vez.

<img src="screens/es/uplink.png" width="202" alt="Prioridad de Internet">

**Nodo de propagación**

Abre **Reticulum → Nodo de propagación**. La selección automática busca un nodo capaz de guardar mensajes LXMF cuando no estás disponible. Comprueba qué nodo ha encontrado y pulsa `Sinc. ahora` para obtener los mensajes sin esperar a la próxima sincronización.

<img src="screens/es/propagation.png" width="202" alt="Nodo de propagación">

### Claves de acceso IFAC

En **Conexiones → Reticulum → Seguridad**, define por separado el nombre de red y la clave para LoRa y TCP. Deben coincidir con los de los demás nodos de cada interfaz. Deja ambos campos vacíos para desactivar IFAC en esa interfaz.

<img src="screens/es/ifac-lora.png" width="196" alt="IFAC de LoRa"> <img src="screens/es/ifac-tcp.png" width="196" alt="IFAC de TCP">

**Sellos y rotación de claves**

Si exiges sellos, se descartan anuncios y solicitudes de ruta sin un sello válido. Por defecto se exige una clave de tipo ratchet para los mensajes dirigidos a ti, excepto en enlaces ya establecidos. Algunos equipos podrían ser incompatibles.

<img src="screens/es/reticulum-advanced.png" width="196" alt="Seguridad"> <img src="screens/es/ratchet-help.png" width="196" alt="Ayuda sobre sellos y claves">

[↑ Índice](#índice) · [Italiano](guide.it.md#11-lora-e-impostazioni-reticulum) · [English](guide.en.md#11-lora-and-reticulum-settings)

## 12. Notificaciones, tonos y vibración

[Lectura y notificaciones](#lectura-y-notificaciones) · [Alertas y SOS](#alertas-y-sos) · [Perfiles por evento](#perfiles-por-evento) · [Tonos integrados](#tonos-integrados) · [Patrones de vibración](#patrones-de-vibración)

### Lectura y notificaciones

<img src="screens/es/lockscreen.png" width="158" alt="Pantalla de bloqueo"> <img src="screens/es/lock-message.png" width="158" alt="Notificación"> <img src="screens/es/unlock.png" width="158" alt="Desbloquear"> <img src="screens/es/lock-opened.png" width="158" alt="Mensaje">

- **Notificaciones en la pantalla de bloqueo.** El fondo queda despejado hasta que llega un aviso. Toca la tarjeta, arrastra la flecha hacia la derecha e introduce el PIN para abrir el mensaje. En **Ajustes → Notificaciones → Avisos y vistas previas** puedes ocultar los avisos, mostrar solo el número de mensajes o incluir una vista previa del texto.

Con el MAX desbloqueado, elige **Toca para ver detalles** en un aviso largo del sistema para leer el texto completo. Los avisos de mensajes abren la conversación.

### Alertas y SOS

Abre **Ajustes → Notificaciones**. En **Sonidos y vibración** ajusta el sonido y la vibración generales y la respuesta de las teclas. Al silenciar el sonido, los avisos pueden seguir vibrando si activas la vibración tanto aquí como en el perfil del evento.

<img src="screens/es/alerts.png" width="196" alt="Notificaciones"> <img src="screens/es/notifications.png" width="196" alt="Ajustes de notificaciones">

**Vistas previas**

En **Avisos y vistas previas** decide si quieres ver avisos de mensajes. En la pantalla de bloqueo puedes ocultar las notificaciones, mostrar solo cantidades o incluir una línea de texto. La tinta electrónica puede conservar la última imagen durante el reposo.

<img src="screens/es/lock-settings.png" width="196" alt="Notificaciones"> <img src="screens/es/lock-options.png" width="196" alt="Vistas previas">

### Perfiles por evento

Abre un evento y elige silencio, solo sonido, solo vibración o ambos. Pulsa `Probar` para comprobar el resultado.

<img src="screens/es/message-alerts.png" width="196" alt="Llamadas y mensajes"> <img src="screens/es/alert-mode.png" width="196" alt="Modos de aviso">

**SMS, LXMF y Chat BT**

Abre **Notificaciones → Mensajes**. Asigna avisos distintos a los SMS, los mensajes privados de la malla y el Chat BT. Así podrás reconocer el canal por el sonido o el ritmo incluso con la pantalla bloqueada.

<img src="screens/es/alert-sms.png" width="182" alt="Perfil de SMS"> <img src="screens/es/alert-lxmf.png" width="182" alt="Perfil LXMF"> <img src="screens/es/alert-bluetooth.png" width="182" alt="Perfil de Chat BT">

**Perfiles por sala RRC**

Abre **Notificaciones → Canales RRC**. Elige un perfil común y personaliza cada sala después de entrar. jacceOS guarda hasta 12 excepciones por dirección de hub y nombre de sala. Para quitar una excepción, restablece el perfil predeterminado del canal.

<img src="screens/es/room-alerts.png" width="196" alt="Excepciones por sala"> <img src="screens/es/alert-rrc.png" width="196" alt="Perfil RRC">

**Llamadas entrantes y perdidas**

Abre **Notificaciones → Llamadas**. Elige un tono de llamada y otro aviso para llamadas perdidas. Mientras suena el teléfono, pulsa una tecla física para silenciarlo sin responder.

<img src="screens/es/alert-call.png" width="196" alt="Llamada entrante"> <img src="screens/es/alert-missed.png" width="196" alt="Llamada perdida">

**Batería y carga**

En **Notificaciones → Avisos del sistema**, distingue el nivel bajo de batería del inicio de la carga. Puedes silenciar un evento y asignar una melodía o vibración al otro.

<img src="screens/es/device-alerts.png" width="196" alt="Avisos del dispositivo"> <img src="screens/es/alert-battery.png" width="196" alt="Batería baja">

**Avisos públicos, caídas y errores de envío**

Personaliza los avisos de alertas públicas o posibles caídas en **Avisos del sistema**. Para los mensajes que no se entregan, abre **Mensajes → Envío fallido**. Configura la detección de caídas y los destinatarios por separado en **Emergencia y SOS**.

<img src="screens/es/alert-public.png" width="182" alt="Aviso público"> <img src="screens/es/alert-fall.png" width="182" alt="Posible caída"> <img src="screens/es/alert-failed.png" width="182" alt="Error de envío">

**Avisos de difusión celular**

Cuando el módem recibe un aviso público compatible, jacceOS muestra el texto y su identificador incluso con la pantalla bloqueada. Las llamadas tienen prioridad. Marca el aviso como leído para cerrarlo. La recepción no está garantizada.

<img src="screens/es/cell-broadcast.png" width="202" alt="Avisos de difusión celular">

### Tonos integrados

Elige entre once melodías. Los nombres indican los eventos predeterminados, pero puedes asignar cualquier melodía a cualquier perfil.

<img src="screens/es/ringtones.png" width="182" alt="Tonos de mensajes"> <img src="screens/es/ringtones-calls.png" width="182" alt="Tonos de llamada"> <img src="screens/es/ringtones-device.png" width="182" alt="Tonos del dispositivo">

**Avisos WAV desde microSD**

Coloca los archivos en `/jacce/ringtones/` y elige `WAV de microSD` en el perfil. Usa PCM de 16 bits en formato little-endian, mono o estéreo, a 8 o 16 kHz. El aviso reproduce hasta ocho segundos. Si el archivo falta o no es válido, suena la melodía integrada.

<img src="screens/es/call-alerts.png" width="196" alt="Perfiles de llamada"> <img src="screens/es/alert-charging.png" width="196" alt="Selector de WAV">

**Componer una melodía**

Ajusta el tempo en BPM. Usa `1–7` para las notas, `0` para un silencio, `8/9` para la duración, `*` para la octava, `#` para el sostenido y `.` para el puntillo. Puedes deshacer el último paso, escuchar y guardar hasta 24 eventos en ocho segundos.

<img src="screens/es/melody.png" width="196" alt="Editor de melodías"> <img src="screens/es/melody-help.png" width="196" alt="Controles del compositor">

### Patrones de vibración

Elige uno de los once patrones para acompañar al sonido o úsalo solo. Puedes cambiar el ritmo sin alterar el tono.

<img src="screens/es/vibrations.png" width="182" alt="Vibración de mensajes"> <img src="screens/es/vibrations-calls.png" width="182" alt="Vibración de llamadas"> <img src="screens/es/vibrations-device.png" width="182" alt="Vibración de avisos">

**Crear una vibración**

Alterna pulsos y pausas de 60 a 1500 milisegundos. Por ejemplo, `250,100,250` produce dos pulsos cortos. Prueba y guarda una secuencia de hasta 24 intervalos en ocho segundos.

<img src="screens/es/vibration.png" width="202" alt="Crear una vibración">

[↑ Índice](#índice) · [Italiano](guide.it.md#12-notifiche-suonerie-e-vibrazioni) · [English](guide.en.md#12-notifications-ringtones-and-vibration)

## 13. Bloqueo, privacidad y emergencias

[Copia en microSD](#copia-en-microsd) · [Cambio de generación](#cambio-de-generación) · [Bloqueo automático](#bloqueo-automático) · [Silencio de radio](#silencio-de-radio) · [Límites de SOS](#límites-de-sos) · [Detección de caídas](#detección-de-caídas)

### Copia en microSD

Inserta una microSD con permiso de escritura antes del arranque. Conecta la alimentación y comprueba que la batería tenga al menos un 20 % de carga y 3,5 V. Guarda los cambios y termina las llamadas, grabaciones, sesiones de chat y transferencias. Abre **Ajustes → Dispositivo → Copia y restauración**. Permanece en esa página durante la lectura. El reinicio de mantenimiento suspende la telefonía y las radios. Mantén la alimentación conectada y la tarjeta insertada hasta que vuelva la pantalla de bloqueo.

<img src="screens/es/backup-menu.png" width="196" alt="Copia en microSD"> <img src="screens/es/backup-restore.png" width="196" alt="Código actual y código de la copia"> <img src="screens/es/backup-confirm.png" width="196" alt="Confirmar la restauración">

1. Elige **Crear copia**, introduce tu código de desbloqueo, pulsa **Siguiente** y confirma el reinicio. El archivo verificado sustituye a `/jacce.txt` en la raíz de la tarjeta. Conserva el código original aunque lo cambies después.
2. Elige **Restaurar copia** e introduce el código actual y el de la copia, aunque coincidan. En un MAX nuevo, crea primero el código local. Comprueba la tarjeta antes de confirmar. Se perderán los cambios posteriores a la copia.
3. Desbloquea el MAX con **el código de la copia**. Vuelve a esta página para consultar el resultado. Si se interrumpe la restauración, vuelve a insertar la misma tarjeta, conecta la alimentación y espera a que termine.

La versión 0.5e guarda los ajustes y los datos en un único archivo de texto cifrado **JBK5**, `/jacce.txt`. Conserva una segunda copia en un lugar seguro y transfiere el archivo sin editarlo ni convertir los finales de línea. Solo si falta el archivo, el MAX busca `/jacce.jbk` en los formatos JBK1 a JBK4. La restauración también recupera las reglas de grabación automática de llamadas autorizadas y activas en la copia.

**APN y volumen de llamada.** Con la SIM original insertada, jacce los lee automáticamente tras la confirmación. No hace falta llamar ni volver a introducir el APN. Si el módem estaba apagado, se enciende temporalmente y puede conectarse a la red. El silencio de radio lo mantiene apagado y solo permite usar los valores ya verificados. Puedes cancelar durante la lectura. El perfil de la SIM también guarda la tecnología de radio y la selección automática o manual de red. Una copia anterior no puede recuperar ajustes que nunca registró.

La restauración sustituye los ajustes, identidades, claves, mensajes, datos internos y las carpetas completas `/jacce`, `/Voice` y `/.jacce051`. Antes de confirmar, guarda en otra tarjeta lo que quieras conservar. Quedan fuera el sistema operativo, el firmware del módem, los datos exclusivos de la SIM, los parámetros AT ajenos a los perfiles gestionados y los archivos personales externos a las carpetas de jacce. [Contenido y espacio necesario](backup.md).

### Cambio de generación

1. Crea una copia actualizada con la versión 0.5e y comprueba el resultado en la página de la copia. Guarda la tarjeta original. Para el primer arranque, prepara otra microSD con solo `/jacce.txt` y espacio libre suficiente para reconstruir los datos.
2. Para pasar de un espacio de aplicación de 4 MiB a uno de 8 MiB, sigue el procedimiento de instalación de la versión de destino. Debe admitir expresamente **JBK5** y los datos de la versión 0.5e. Actualizar solo la aplicación conserva la tabla de particiones existente.
3. Crea un código local si se solicita, restaura la copia y desbloquea el MAX con el código de la copia. Comprueba mensajes, identidades, ajustes de LoRa, alarmas y grabaciones. Evita usar la misma identidad en dos dispositivos a la vez.
4. La página de la copia muestra por separado el resultado local y el estado del módem. Con la SIM original insertada y el módem encendido, espera a que se comprueben el APN, la familia IP y las preferencias de red antes de usar los datos o hacer llamadas. Si hay varios perfiles, inserta las SIM por turnos. Cada perfil queda pendiente hasta que esté presente la SIM correspondiente.

### Bloqueo automático

En **Dispositivo → Seguridad y privacidad → Bloqueo automático** elige 30 segundos, un minuto o cinco minutos. Para bloquear de inmediato usa el botón de bloqueo o BOOT con su función predeterminada.

<img src="screens/es/security.png" width="196" alt="Menú de seguridad"> <img src="screens/es/lock-timeout.png" width="196" alt="Espera de bloqueo">

**Cambiar el código**

Introduce el código actual, elige uno nuevo y repítelo para confirmar. El código del dispositivo es independiente del PIN de la SIM.

<img src="screens/es/screen-lock.png" width="196" alt="Bloqueo de pantalla"> <img src="screens/es/change-code.png" width="196" alt="Cambiar el código">

**Protección de datos**

El bloqueo restringe el acceso a la interfaz. jacceOS cifra con AES-GCM las nuevas entradas del registro telefónico en la microSD. Esta protección no cubre la memoria flash, otros archivos ni el acceso físico por USB o JTAG.

<img src="screens/es/lock-now.png" width="196" alt="Bloquear ahora"> <img src="screens/es/screen-lock-help.png" width="196" alt="Límites del bloqueo">

### Silencio de radio

Activa **Ajustes → Conexiones → Silencio de radio** para bloquear nuevas transmisiones LoRa, apagar el Wi-Fi y solicitar el apagado del módem. Una transmisión LoRa en curso puede terminar. Una llamada de emergencia confirmada puede reactivar temporalmente el módem.

<img src="screens/es/privacy.png" width="196" alt="Silencio de radio"> <img src="screens/es/privacy-help.png" width="196" alt="Ayuda sobre silencio de radio">

**Micrófono de notas de voz**

Abre **Dispositivo → Micrófono y notas de voz**. Puedes impedir nuevas grabaciones mediante este ajuste de software. El micrófono sigue conectado físicamente. El módem gestiona por separado el micrófono de las llamadas.

<img src="screens/es/microphone-help.png" width="202" alt="Micrófono de notas de voz">

### Límites de SOS

> [!CAUTION]
> **Ten a mano un teléfono que funcione. Nunca llames a los números de emergencia para hacer pruebas.** Las funciones de emergencia aún no se han validado de extremo a extremo en el dispositivo físico. La red, la alimentación, la cobertura o el estado del módem pueden impedir una llamada o la entrega de un aviso.
>
> La detección de caídas puede enviar avisos a los contactos que elijas. **Nunca llama automáticamente al 112.**

<img src="screens/es/emergency.png" width="196" alt="Ajustes de emergencia"> <img src="screens/es/emergency-help.png" width="196" alt="Ayuda de SOS">

**Contacto de emergencia**

Abre **Ajustes → Notificaciones → Emergencia y SOS**. Elige un número de Contactos o introduce entre 6 y 15 cifras con un `+` inicial opcional. Se usará en el deslizador SOS y, si lo activas, para enviar SMS por caída. El número se oculta en la pantalla de bloqueo.

<img src="screens/es/emergency-contact.png" width="196" alt="Elegir contacto"> <img src="screens/es/emergency-number.png" width="196" alt="Número de emergencia">

**Destinatario LXMF**

Elige un contacto de la malla o escribe los 32 dígitos hexadecimales del destino. Puede ser una persona distinta del contacto telefónico. Comprueba ambos destinatarios antes de activar los avisos.

<img src="screens/es/emergency-peer.png" width="196" alt="Elegir contacto de la malla"> <img src="screens/es/emergency-destination.png" width="196" alt="Destino LXMF">

**Panel de emergencia**

Pulsa BOOT cinco veces seguidas, incluso con la pantalla bloqueada. Abrir el panel por sí solo no inicia llamadas. Hay controles separados para llamar al contacto SOS, solicitar el 112 o apagar el equipo. Empieza en el cursor izquierdo y levanta el dedo tras recorrer al menos tres cuartos de la barra. Para cancelar, vuelve al centro antes de levantar el dedo.

<img src="screens/es/sos.png" width="202" alt="Panel de emergencia">

**Llamada de emergencia**

Para marcar desde la pantalla del PIN, toca [Emergency](#emergency). La llamada usa el módem móvil. Puedes ajustar el volumen y colgar. Una vez establecida la llamada, también puedes silenciar el micrófono. La imagen es una simulación. Si el dispositivo falla, utiliza otro teléfono de inmediato.

<img src="screens/es/sos-confirm.png" width="196" alt="Número marcado en el simulador"> <img src="screens/es/emergency-call.png" width="196" alt="Llamada de emergencia simulada">

### Detección de caídas

Abre **Notificaciones → Emergencia y SOS**. Configura al menos un destinatario y selecciona SMS, LXMF o ambos. El sensor busca una disminución de la aceleración seguida de un impacto y un periodo de inmovilidad. Puede pasar por alto una caída o activarse si se cae el MAX. No es un dispositivo médico.

<img src="screens/es/fall-alerts.png" width="202" alt="Detección de caídas">

**Cancelar una falsa alarma**

Tienes diez segundos para cancelar con el deslizador. Después, jacceOS intenta avisar a los destinatarios respetando el silencio de radio. La última posición GPS y su hora UTC pueden estar desactualizadas o faltar. **La detección de caídas nunca llama automáticamente al 112.**

<img src="screens/es/fall-countdown.png" width="202" alt="Cancelar una falsa alarma">

[↑ Índice](#índice) · [Italiano](guide.it.md#13-blocco-privacy-ed-emergenze) · [English](guide.en.md#13-locking-privacy-and-emergencies)

## De Pescara a los Apeninos

[Metro Olografix](https://olografix.org/) es una asociación de hackers fundada en Pescara, Italia, en 1994. En aquellos años, para intercambiar mensajes a veces había que llamar por teléfono a un tablón de anuncios electrónico que gestionaba alguien de tu ciudad. Hoy en día, un nodo de radio instalado en una azotea puede poner en contacto a personas que viven en lados opuestos de un valle.

[Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) continúa esa tradición. Su objetivo es que las comunidades puedan mantenerse en contacto donde la cobertura escasea o fallan las redes habituales. La asociación ha probado enlaces LoRa de 868 MHz en los alrededores de Pescara y Chieti, en la costa del Adriático y hacia el interior, en dirección a L’Aquila. Sus redes Meshtastic y [Reticulum](https://reticulum.network/) utilizan protocolos distintos, aunque compartan la misma tecnología de radio.

En esta red Reticulum, Michelangelo desarrolló [Bothy](https://github.com/Metro-Olografix/bothy), el proyecto del que nace jacce. La base técnica procede de [ratspeak-handheld](https://github.com/ratspeak/ratspeak-handheld) y de las implementaciones de referencia de Reticulum y [LXMF](https://github.com/markqvist/LXMF) de Mark Qvist. Con LoRa puedes comunicarte con otro nodo compatible sin un operador de telefonía móvil, siempre que exista una ruta de radio. Por Wi-Fi o LTE puedes conectarte a la misma red mediante TCP. Las conversaciones en grupo requieren un servicio RRC accesible, como [rrcd](https://github.com/Metro-Olografix/rrcd).

## De un bothy a un jacce

En Escocia, un *bothy* es un refugio sencillo de montaña, a menudo una construcción de piedra que en su día usaron pastores o trabajadores de fincas. Hoy, muchos permanecen abiertos para que los caminantes se alojen gratis. La mayoría carece de electricidad y agua corriente. Quien pasa por allí encuentra un techo y deja el lugar preparado para la siguiente persona. Esa costumbre inspiró el nombre de Bothy.

En los pastos de verano de las montañas de los Abruzos, los pastores necesitaban un lugar para reunir a los rebaños por la noche, dormir y elaborar productos lácteos. Un *stazzo* podía incluir un redil y una cabaña construida con piedra de la zona. Estos lugares volvían a cobrar vida cada temporada, al llegar los rebaños desde sus pastos de invierno.

**jacce** toma su nombre de *iaccë*, palabra documentada en el dialecto de Scanno, en la provincia de L’Aquila, con el significado de *stazzo*. Se conserva en los topónimos *Iaccë dë lla Rjéië* e *Iaccë dë lla Sparvèra*. La j del nombre del proyecto representa el sonido inicial de la palabra inglesa *yes*. Un *jacce* puede designar el conjunto de las instalaciones pastoriles, incluido el redil. Lo que comparte con un *bothy* escocés es la idea de un lugar de descanso en la montaña, construido con recursos locales y mantenido gracias al trabajo de quienes pasaron antes.

**Para saber más** · [Mountain Bothies Association](https://www.mountainbothies.org.uk/bothies/faq/) · [Davide Boccia, *Dialetto e toponomastica di Scanno*, entradas 78 y 79](https://www.academia.edu/54703532/Dialetto_e_toponomastica_di_Scanno) · [Edoardo Micati, *Le dimore temporanee*, CAI](https://csc.cai.it/wp-content/uploads/2025/07/le-dimore-temporanee.pdf#page=51)
