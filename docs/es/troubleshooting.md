<!-- translated from docs/troubleshooting.md, sha256 edf5576b6ee2 -->
# Solución de problemas

Qué hacer cuando no se puede leer un catálogo, no se encuentra un servidor, falla una descarga o un juego instalado no arranca, y cómo enviar un informe.

## No se puede leer el catálogo

*No se ha podido leer el catálogo*, con el motivo:

- **esta consola no está emparejada con el servidor**: empareja de nuevo, desde la pregunta que hace PlayShelf o desde el perfil del servidor. Consulta [Emparejamiento](servers.md#emparejamiento).
- **rechazado (la clave del servidor no es la anclada)**: el servidor se reinstaló o recibió otro certificado. Olvida el emparejamiento en el perfil del servidor y empareja de nuevo, tras comparar la nueva clave. Consulta [Certificados](servers.md#certificados).
- **otro servidor distinto del que se emparejó**: la dirección responde ahora con otro servidor; compruébalo, o empareja de nuevo.
- **el servidor no habla Lantern**: la dirección no es la de un servidor Lantern. Un servidor de otro tipo necesita un [puente](https://github.com/JigSawFr/lantern-bridge).

**Volver a leer**, bajo el catálogo, lo lee otra vez desde el servidor.

## No se encuentra ningún servidor en la red

*Buscar en esta red* enumera los servidores que responden a una solicitud de descubrimiento en el puerto UDP 47115 (los servidores Lantern lo hacen). Si no se encuentra nada:

- el servidor está apagado, o en otra red distinta de la de la consola (un Wi-Fi de invitados, una subred diferente);
- un cortafuegos en el ordenador del servidor bloquea el puerto UDP 47115;
- el servidor no responde al descubrimiento: añádelo a mano con *Añadir un servidor* y su dirección `https://`.

## Falla una descarga

El paquete dice por qué, con lo que hay que hacer: consulta [Cuando se detiene una descarga](downloads.md#cuando-se-detiene-una-descarga).

## Un juego instalado no arranca

- Faltan sys-patch o sigpatches, o son más antiguos que el firmware de la consola: actualízalos.
- Una actualización o un contenido adicional necesita un firmware más reciente que el de la consola.
- Falta el juego base: una actualización o un contenido adicional solos no arrancan. La página del juego instala lo que falta.

## Faltan nombres o iconos

Un juego conocido solo por el nombre de su archivo toma su nombre y su icono de la base de datos de títulos: *Preferencias › Base de datos de títulos › Descargar*, y después **Actualizar ahora** de vez en cuando. Una fuente que falla lo dice bajo *Fuentes*, con el motivo. Un icono que sigue faltando viene de Nlib API cuando la consola está conectada y *Iconos y fichas de juego desde Nlib API* está activado; un juego que no conoce solo se vuelve a pedir cuando PlayShelf se reinicia.

## Enviar un informe

*Acerca de › Ayuda y diagnóstico*:

- **Exportar un informe de diagnóstico** guarda uno en la tarjeta SD, para adjuntarlo a un [informe de error](https://github.com/JigSawFr/PlayShelf/issues/new). Nunca contiene el número de serie de la consola.
- **Enviar un informe…** lo pone en un gist secreto de tu cuenta de GitHub y muestra su enlace con un código QR.
- Sin ninguna red ni cuenta, el informe puede salir de la consola en forma de fotografías: en modo desarrollador, *Ver el informe de diagnóstico* y después **R** lo muestra como códigos QR (cuatro por página, sin el principio del registro si fueran demasiados). Fotografía todos los códigos, en cualquier orden, y ejecuta `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (necesita `pip install zxing-cpp pillow zstandard`) para recomponer el informe; adjunta el archivo que escribe al informe de error.

Un fallo se guarda como un archivo de fallo, que el siguiente inicio indica y ofrece enviar.

Volver al [README](../../README.md).
