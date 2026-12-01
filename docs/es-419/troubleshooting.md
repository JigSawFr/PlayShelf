<!-- translated from docs/troubleshooting.md, sha256 edf5576b6ee2 -->
# Solución de problemas

Qué hacer cuando no se puede leer un catálogo, no se encuentra un servidor, falla una descarga o un juego instalado no inicia, y cómo enviar un informe.

## No se puede leer el catálogo

*No se pudo leer el catálogo*, con el motivo:

- **esta consola no está emparejada con el servidor**: empareje de nuevo, desde la pregunta que hace PlayShelf o desde el perfil del servidor. Vea [Emparejamiento](servers.md#emparejamiento).
- **rechazada (la clave del servidor no es la fijada)**: el servidor se reinstaló o recibió otro certificado. Olvide el emparejamiento en el perfil del servidor y empareje de nuevo, después de comparar la nueva clave. Vea [Certificados](servers.md#certificados).
- **otro servidor distinto del que se emparejó**: la dirección ahora responde con otro servidor; revísela, o empareje de nuevo.
- **el servidor no habla Lantern**: la dirección no es la de un servidor Lantern. Un servidor de otro tipo necesita un [puente](https://github.com/JigSawFr/lantern-bridge).

**Volver a leer**, bajo el catálogo, lo lee del servidor una vez más.

## No se encontró ningún servidor en la red

*Buscar en esta red* lista los servidores que responden a una solicitud de descubrimiento en el puerto UDP 47115 (los servidores Lantern lo hacen). Si no se encuentra nada:

- el servidor está apagado, o en otra red distinta de la de la consola (un Wi-Fi de invitados, una subred diferente);
- un firewall en la computadora del servidor bloquea el puerto UDP 47115;
- el servidor no responde al descubrimiento: agréguelo a mano con *Agregar un servidor* y su dirección `https://`.

## Falla una descarga

El paquete dice por qué, con lo que hay que hacer: vea [Cuando una descarga se detiene](downloads.md#cuando-una-descarga-se-detiene).

## Un juego instalado no inicia

- Faltan sys-patch o sigpatches, o son más antiguos que el firmware de la consola: actualícelos.
- Una actualización o un contenido adicional necesita un firmware más reciente que el de la consola.
- Falta el juego base: una actualización o un contenido adicional solos no inician. La página del juego instala lo que falta.

## Faltan nombres o íconos

Un juego conocido solo por el nombre de su archivo toma su nombre y su ícono de la base de datos de títulos: *Preferencias › Base de datos de títulos › Descargar*, y luego **Actualizar ahora** de vez en cuando. Una fuente que falla lo dice bajo *Fuentes*, con el motivo. Un ícono que sigue faltando viene de Nlib API cuando la consola está en línea y *Íconos y fichas de juego desde Nlib API* está activado; un juego que esta no conoce se vuelve a pedir solo cuando PlayShelf se reinicia.

## Enviar un informe

*Información › Ayuda y diagnóstico*:

- **Exportar un informe de diagnóstico** guarda uno en la tarjeta SD, para adjuntarlo a un [reporte de error](https://github.com/JigSawFr/PlayShelf/issues/new). Nunca contiene el número de serie de la consola.
- **Enviar un informe…** lo pone en un gist secreto de su cuenta de GitHub y muestra su enlace con un código QR.
- Sin red ni cuenta alguna, el informe puede salir de la consola en forma de fotografías: en modo desarrollador, *Ver el informe de diagnóstico*, y luego **R** lo muestra como códigos QR (cuatro por página, sin el inicio del registro si fueran demasiados). Fotografíe todos los códigos, en cualquier orden, y ejecute `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (requiere `pip install zxing-cpp pillow zstandard`) para reconstruir el informe; adjunte el archivo que escribe al reporte de error.

Un fallo se guarda como un archivo de fallo, que el siguiente inicio indica y ofrece enviar.

Volver al [README](../../README.md).
