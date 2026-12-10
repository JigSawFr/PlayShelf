<!-- translated from docs/downloads.md, sha256 1874ac2b9451 -->
# Descargas

La página de un juego en el *Catálogo* agrega sus paquetes a las **Descargas**: su juego base, sus actualizaciones y su contenido adicional, cada uno un paquete. Se instalan uno tras otro. Cada paquete se instala a medida que llega, leído desde el servidor por rangos firmados (las solicitudes `Range` del cliente Lantern): no se escribe nada antes en la tarjeta SD, así que no ocupa más espacio que su instalación. Un paquete descargado por adelantado (vea abajo) se lee desde su archivo en la tarjeta SD, que el cliente verificó con el tamaño y el SHA-256 del servidor al escribirlo, y que se elimina una vez instalado el paquete.

## La cola

Cada juego muestra sus paquetes, con su progreso, su velocidad y el tiempo restante; las **Descargas** de la barra lateral muestran cuántos quedan y dónde están, desde cualquier pestaña.

- Ⓐ en un juego o un paquete: **Pausar** o **Reanudar** el paquete, **Reintentar**, o **Quitar** (lo que ya instaló se elimina).
- Las acciones propias de la cola: **Pausar todo**, **Reanudar todo**, **Quitar los instalados**.
- Un paquete que ya está en la consola no se instala de nuevo.

La cola se guarda en la tarjeta SD (`sd:/config/playshelf/queue.json`). Una descarga interrumpida (PlayShelf cerrado, la consola apagada) queda en pausa en el siguiente inicio, y su instalación continúa desde donde se detuvo una vez reanudada.

## Cuando una descarga se detiene

Una conexión perdida o un servidor que no puede responder por ahora: PlayShelf lo intenta de nuevo por sí solo tres veces, desde donde se detuvo, y luego el paquete dice por qué falló y qué hacer:

| Dice | Qué hacer |
|---|---|
| conexión perdida, servidor no disponible | **Reintentar** cuando el servidor vuelva. Un servidor con dos direcciones: **Usar la otra dirección del servidor**. |
| acceso rechazado | El nombre de usuario o la contraseña: **Editar el servidor**. |
| ya no está en el servidor | El paquete cambió de nombre o de lugar: **Buscarlo en el catálogo** lo encuentra de nuevo. |
| clave del servidor no aceptada | El servidor muestra otra clave: olvide la anterior en su perfil y vuelva a confiar en él. Vea [Certificados](servers.md#certificados). |
| no hay suficiente espacio libre | Libere espacio en la tarjeta SD y luego **Reintentar**. |
| paquete dañado | Un contenido del paquete no es el que debería ser: el archivo en el servidor puede estar dañado. |

Un contenido que no está firmado por Nintendo detiene su paquete: puede haber sido modificado o dañado. **Instalar de todas formas** continúa, bajo su propio riesgo.

## Paquetes NUP

Un servidor puede ofrecer un juego como paquete **NUP**, el formato que leen los launchers de la Switch 2. PlayShelf nunca lo instala: lo **descarga en la carpeta `/Games/` de la tarjeta SD**, y el launcher que usted instaló (N Launcher, NX2 BreRun…) lo ejecuta.

- Active **I have a launcher for NUP packages** en *Preferencias › Descargas*. Hasta entonces un NUP aparece en el Catálogo como *Needs a launcher* y no se descarga nada. Un juego que el servidor ofrece como NUP y como paquete instalable aparece una sola vez, como instalable.
- El archivo se escribe como `/Games/<juego> [<id>][v<versión>].nup.part` y se renombra cuando su SHA-256 coincide con el del servidor: una descarga interrumpida no deja nada que un launcher tome por un juego completo, y continúa donde se quedó.
- Una tarjeta FAT32 no admite archivos de 4 GiB o más: con **Split large NUP packages in parts** activado (por defecto), un paquete mayor se escribe en partes `….nup.001`, `….nup.002`… que los launchers leen juntas. La consola no indica el sistema de archivos de la tarjeta: desactívelo con una tarjeta exFAT para obtener un solo archivo.
- Una versión más reciente del mismo juego sustituye a los archivos antiguos solo cuando está completa y verificada. **Remove from Games** (en la página del juego) borra los archivos, nunca las partidas guardadas del launcher.
- La lista de lo depositado es `sd:/config/playshelf/placed.json`. No se instala nada: el juego no figura en la lista de la consola.

## Ajustes

Bajo la cola, y en [`config.json`](../config.md):

- **Evitar la suspensión durante las descargas**: la consola no entra en suspensión por sí sola mientras hay descargas en curso (activado de forma predeterminada).
- **Compartir homebrews con la red** (desactivado de forma predeterminada): vea [Servidores › Homebrew](servers.md#homebrew).
- **Conexiones por descarga**, de 1 a 8 (4 de forma predeterminada): cuántas solicitudes hace a la vez *Instalar desde una URL* (*Información › Ayuda y diagnóstico*), cada una para un fragmento de 4 MB del paquete. Los paquetes de un servidor de biblioteca se descargan por una sola conexión, reanudada donde se detuvo.
- **Descargar por adelantado**: mientras un paquete se instala, el siguiente o los dos siguientes se descargan en la tarjeta SD, cuando tiene espacio para ellos y su instalación; su instalación comienza entonces desde el archivo. Cada uno ocupa su tamaño dos veces en la tarjeta SD hasta que se instala (desactivado de forma predeterminada).
- **I have a launcher for NUP packages** (desactivado por defecto) y **Split large NUP packages in parts** (activado por defecto): véase *Paquetes NUP* más arriba.

## Antes de la primera instalación

Los juegos instalados así necesitan sys-patch o sigpatches para arrancar. Cuando PlayShelf no encuentra ninguno en la consola, lo dice antes de instalar y pregunta si desea continuar.

Volver al [README](../../README.md).
