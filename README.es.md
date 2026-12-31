[English](README.md) · [Italiano](README.it.md) · [**Español**](README.es.md) &nbsp; · &nbsp; [Primeros pasos](#primeros-pasos) · [Compilación](#compilación) · [Guía ilustrada](#guía-ilustrada) · [Firmware](release/) · [Notas de la versión](release/NOTES.md#español)

![jacceOS para T-Deck MAX · shapeless-kNt/jacce](docs/jacceos-0.5e.svg)

[![Instala y configura jacce por USB](web/configure-es.svg)](https://shapeless-knt.github.io/jacce/#es)

**jacce** es un fork de [Bothy](https://github.com/Metro-Olografix/bothy), el proyecto de Michelangelo para comunicarse por radio con un dispositivo de bolsillo. A partir de su trabajo nace **jacceOS**, con el objetivo de ofrecer al **T-Deck MAX** un sistema operativo completo e independiente. El teléfono, la mensajería por radio y los mapas sin conexión comparten una pantalla de tinta electrónica, un teclado físico y controles táctiles.

Las herramientas integradas permiten trabajar sin ordenador. Durante una excursión puedes consultar tu posición GNSS en un mapa guardado en la microSD, grabar una nota de voz y enviar tus coordenadas por radio a un compañero. De vuelta al campamento puedes escuchar la nota, organizar los archivos y crear una copia de seguridad cifrada desde el MAX.

Sin cobertura móvil, dos dispositivos enlazados por LoRa pueden intercambiar mensajes privados LXMF a través de [Reticulum](https://reticulum.network/). Para conversar en grupo en una sala RRC hace falta un nodo central accesible. Donde hay cobertura, una SIM compatible permite hacer llamadas, enviar SMS y usar datos móviles. El tráfico de Reticulum también puede viajar por TCP mediante Wi-Fi o datos móviles.

El proyecto tiene sus raíces en los Abruzos, en Italia. [Metro Olografix](https://olografix.org/), una asociación de cultura hacker fundada en Pescara en 1994, puso en marcha [Abruzzo Off-Grid](https://olografix.org/progetti/abruzzo-off-grid/) para que las comunidades sigan en contacto cuando fallan las redes convencionales. En esta red Michelangelo desarrolló Bothy.

El nombre une dos tradiciones de montaña. Un *bothy* es un refugio sencillo de las Tierras Altas de Escocia. En Scanno, en los Apeninos, *iaccë* significa *stazzo*, el lugar donde los pastores pasaban la noche con sus rebaños. [La historia de jacce](docs/guide.es.md#de-pescara-a-los-apeninos)

| Inicio | Chat RRC | Mapa GPS | Notas de voz |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/es/home.png" width="172" alt="Inicio"> | <img src="docs/screens/es/ux-room.png" width="172" alt="Chat RRC"> | <img src="docs/screens/es/gps-map.png" width="172" alt="Mapa GPS"> | <img src="docs/screens/es/voice-controls.png" width="172" alt="Notas de voz"> |

| Teclado en llamada | Selección de red | Controles rápidos | Copia en microSD |
| :---: | :---: | :---: | :---: |
| <img src="docs/screens/es/dtmf.png" width="172" alt="Teclado en llamada"> | <img src="docs/screens/es/operator-scan.png" width="172" alt="Selección de red"> | <img src="docs/screens/es/quick-controls.png" width="172" alt="Controles rápidos"> | <img src="docs/screens/es/backup-menu.png" width="172" alt="Copia en microSD"> |

*Pantallas del simulador con datos de ejemplo. Selecciona una imagen para ampliarla.*

> [!CAUTION]
> **En una emergencia, no dependas únicamente de jacceOS para pedir ayuda.** Ten a mano un teléfono que funcione. Las llamadas de emergencia, incluido el 112, y los avisos SOS aún no se han probado de principio a fin en un dispositivo físico. El modo Almacenamiento suspende la telefonía. **Nunca llames a los números de emergencia para hacer pruebas.**

## Primeros pasos

En un ordenador de confianza, abre la [página USB](https://shapeless-knt.github.io/jacce/#es) con un navegador compatible con Web Serial. Comprueba que la [placa](src/boards/tdeckmax/config/BoardConfig.h) tenga un módem A7682E y 16 MiB de memoria flash. Mantén la batería conectada, usa un cable USB de datos y, cuando se solicite, desbloquea el MAX y elige **Serie**.

- **Instalar o actualizar.** Elige **Actualización de la aplicación** para conservar los datos en un MAX compatible. **La instalación completa borra toda la memoria interna, incluidas las claves.** Crea antes la [copia en microSD](docs/guide.es.md#copia-en-microsd). Sigue las instrucciones para guardar y verificar la copia privada de la memoria flash y mantén el cable conectado hasta la comprobación final.
- **Configurar.** Rellena los campos que quieras cambiar y conéctate. En el MAX abre **Ajustes → Conexiones → USB** y pulsa **Iniciar** en **Configurar desde el ordenador**. Envía los ajustes desde el navegador, revísalos en el MAX y toca **Aplicar**.

[Instalación paso a paso](docs/guide.es.md#instalar-o-actualizar-desde-el-navegador) · [Configuración USB](docs/guide.es.md#configurar-el-max-desde-el-navegador) · [Todas las versiones](https://github.com/shapeless-kNt/jacce/releases) · [SHA-256](release/SHA256SUMS)

## Compilación

Usa un entorno x86-64 compatible con el [script de compilación](scripts/setup-idf.py), Python 3.12 o posterior con `venv` y `pip`, un compilador de C/C++, Git, Bash, curl y coreutils. Desde la raíz del proyecto, elige una carpeta de destino nueva fuera del árbol de código fuente.

```bash
bash scripts/fetch-bhi260ap.sh
python3 scripts/setup-idf.py --deps ../jacce-deps --build ../jacce-build --jobs 4
```

La aplicación se genera en `../jacce-build/build/jacce.bin` y la imagen completa en `../jacce-build/`. Consulta también el [código del protocolo](protocol/), el [script de actualización](scripts/update-app.py) y el [simulador](sim/).

## Guía ilustrada

[Abre la guía ilustrada](docs/guide.es.md) o ve directamente a [Ajustes](docs/guide.es.md#buscar-un-ajuste), [Tareas](docs/guide.es.md#gestor-de-tareas), [RSS](docs/guide.es.md#rss-y-atom) o [Copia y restauración](docs/guide.es.md#copia-en-microsd).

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

Referencias técnicas en italiano · [Hardware](docs/T-Deck-MAX.md) · [Energía](docs/energy.md) · [APN](docs/apn-directory.md) · [Conexión compartida por USB](docs/USB-LTE.md) · [Mantenimiento del módem](docs/baseband-cli.md) · [Formato de la copia](docs/backup-format.md)

## Grabación de llamadas · Aviso legal

jacceOS permite grabar llamadas exclusivamente con fines lícitos. Las leyes varían según la jurisdicción y pueden exigir el consentimiento previo de todos los participantes.

Antes de grabar una conversación, comprueba la legislación aplicable y obtén todos los consentimientos necesarios.

La grabación está desactivada de forma predeterminada. Las grabaciones se guardan en el dispositivo y nunca se envían a los desarrolladores.

jacceOS no está diseñado para la interceptación no autorizada, la vigilancia encubierta ni el seguimiento ilícito de terceros.

Eres responsable del uso, la conservación, la protección y la divulgación de las grabaciones.

> Un reinicio puede dejar audio temporal sin cifrar en el módem. Quien tenga acceso a la microSD puede leer los archivos exportados.

## Uso de la radio y protección de datos

Comprueba las frecuencias, potencias y tiempos de transmisión permitidos en tu zona. Conecta la antena adecuada antes de transmitir. Protege las copias de la memoria flash y los archivos exportados. Guarda el código de cada copia cifrada por separado del archivo.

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
