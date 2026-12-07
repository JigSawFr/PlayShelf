<!-- translated from docs/servers.md, sha256 55d7c49b8798 -->
# Servidores de biblioteca

PlayShelf instala desde un servidor de biblioteca que usted mismo administra, en una computadora o un NAS, y que hable [Lantern](https://lantern.boreale.dev): lee el catálogo del servidor y luego descarga de él los paquetes, cada uno verificado con el tamaño y el SHA-256 que el servidor anunció. Se pueden conservar hasta 16 servidores, cada uno con su propia dirección.

Lantern es el único protocolo que habla PlayShelf. Un servidor que hable otro (AeroFoil, Ownfoil, un índice JSON, el de Tinfoil) necesita un puente que lo sirva como Lantern: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

PlayShelf no envía a un servidor ningún identificador de la consola.

## Agregar un servidor

**Agregar un servidor**, en *Inicio* y en el *Catálogo* mientras no haya ningún servidor, y luego desde la píldora **Servidor** del *Catálogo*:

- **Nombre**: tal como lo muestra el Catálogo.
- **En esta red** y **Por Internet**: las direcciones `https://` del servidor, al menos una. Solo `https://`: el catálogo y los paquetes deben llegar por una conexión verificada.
- **Dirección usada**: **Automática** usa la dirección de la red cuando el servidor responde allí, y si no la de Internet; o siempre una de ellas.
- **Emparejamiento**: si esta consola está emparejada con el servidor. **Guardar** empareja de inmediato un servidor nuevo.

**Buscar en esta red** envía una solicitud de descubrimiento en la red de la consola (puerto UDP 47115) y lista los servidores Lantern que responden, para agregar uno con su dirección ya completada.

## Emparejamiento

Un servidor deja entrar a una consola una vez que una persona dio su acuerdo en el lado del servidor:

1. PlayShelf le pide un código al servidor y lo muestra, con un código QR.
2. En la página del servidor (la dirección que se muestra), ingrese el código, o escanee el código QR con un celular, e inicie sesión allí para dejar entrar a esta consola.
3. PlayShelf recibe el aviso y conserva lo que el servidor le dio: un token, ligado a una clave que esta consola creó solo para este servidor. Cada solicitud se firma con esa clave, así que una copia del token por sí sola no abre nada.

El token y la clave se guardan en `sd:/config/playshelf/lantern.json`, sellados para esta consola (cifrados y autenticados con claves derivadas de las de la propia consola): una copia de la tarjeta SD no abre nada en otro lugar. *Olvidar el emparejamiento*, en el perfil del servidor, o eliminar el servidor, los borra; la lista de dispositivos del propio servidor le toca a usted ordenarla de su lado.

## Lo que ofrece un servidor

El catálogo son las secciones del servidor y sus juegos, con sus tamaños y versiones, y su mensaje del día. Cuando el servidor guarda fichas de títulos, PlayShelf pide las de los primeros 300 juegos: su editor, su fecha, sus géneros y su ícono completan lo que Nlib API no conoce (un juego del que no tiene página, o sin red), y el ícono aparece en *Descargas*. Un servidor ofrece más o menos que eso, y PlayShelf muestra lo que ofrece. Una vez leído su catálogo, su píldora **Servidor** en el *Catálogo* tiene hasta tres líneas más, y la ficha de un juego hasta dos (en el *Catálogo*, y en la *Biblioteca* para un juego de ese servidor):

- **Trucos**: los trucos (cheats) del servidor, por juego y build. **Instalar** escribe el archivo de una build donde Atmosphère lo busca, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Instalar todas las builds** las escribe todas, y Atmosphère carga la que corresponde a la versión del juego. Se pueden mostrar los códigos de una build y quitar un archivo.
- **Copias de partidas**: las partidas guardadas de un usuario (se elige primero cuando la consola tiene varios) y las copias que el servidor tiene de ellas. **Hacer ahora una copia de esta partida** envía la partida del juego, con una nota para distinguirla; **Volver a poner en esta consola** reemplaza la partida con una copia. La partida que reemplaza se conserva antes en la tarjeta SD, en `sd:/config/playshelf/saves/<title id>/`, y se vuelve a poner si algo sale mal. Un juego debe haberse jugado una vez en la consola para tener una partida donde poner otra.
- **Peticiones**: los juegos que le pidió al servidor y en qué estado está cada uno; **Pedir un juego** encuentra uno por su nombre en las bases de datos de títulos, o por su title id.

Lo que una persona puede hacer depende de los permisos (scopes) que el servidor le dio a esta consola al emparejarse.

## Homebrew

El *Catálogo* lista el homebrew que un servidor ofrece para la consola (SPEC § 8) cuando su píldora *Mostrar* dice *Homebrew*: su nombre, versión y autor, y si la consola lo tiene o tiene una actualización. La *Biblioteca* muestra, con la misma píldora, el homebrew que la consola tiene, e *Inicio* recibe un mosaico con cuántos tienen una actualización (también contados en la insignia de Inicio). **Instalar** descarga el paquete completo, verifica su tamaño y su SHA-256 con lo que el servidor anunció, y luego lo escribe donde dice el perfil de Switch: un único `.nro` en `sd:/switch/<id>/<id>.nro`, un overlay en `sd:/switch/.overlays/`, un archivo comprimido descomprimido en su propia carpeta. Cada archivo de un archivo comprimido se verifica con el manifiesto del paquete antes de que alguno se mueva a su lugar. Un paquete que escribe fuera de sus propias carpetas (bajo `sd:/atmosphere/`, por ejemplo) muestra primero cada ruta e instala solo si usted está de acuerdo. Una **actualización** de un solo archivo reutiliza lo que ya contiene la copia de la tarjeta SD: cuando el paquete ofrece un índice de fragmentos (SPEC § 22), solo se descargan los fragmentos que difieren, cada uno verificado, y el archivo completo se verifica al final (un servidor sin índice, o un índice que no coincide, entrega el archivo completo como antes). Cuando el servidor ofrece pares (SPEC § 19), la consola pregunta primero, una vez por minuto como máximo, a las demás consolas emparejadas de la red si alguna ya tiene el paquete: lo que da un par se verifica fragmento por fragmento y en conjunto como cualquier descarga, con una autorización que nombra este único archivo y nada de las credenciales del servidor, y un par que no lo tiene o falla se omite (vea abajo el caso inverso). Cuando termina la instalación, el mensaje dice de dónde vino el paquete: el par que lo dio, o qué poco tuvo que descargar una actualización. Una **actualización** también quita los archivos que la nueva versión ya no incluye; **Quitar** elimina lo que escribió el homebrew y las carpetas que dejó vacías. Un **port** (un motor reconstruido para ejecutar un juego, SPEC § 8.6) necesita archivos de su propia copia del juego: el menú del port tiene **Comprobar los datos del juego**, que busca cada archivo requerido donde dice la entrada (bajo `sd:/switch/<port>/`, por ejemplo), lo lee e indica cuáles faltan, cada uno con dónde encontrarlo en su copia, o si un archivo solo se encontró y no se verificó. Nunca se descarga nada del juego. Una entrada cuya carpeta de datos queda fuera de los lugares que el perfil de Switch permite para los ports no aparece en la lista. Lo que está instalado se guarda en `sd:/config/playshelf/homebrew.json`. Con *Descargas › Compartir homebrews con la red* activado (está desactivado hasta que usted lo active), esta consola también da los archivos de homebrew que instaló completos desde un servidor a las demás consolas emparejadas de la misma red privada (SPEC § 19.4): responde a sus búsquedas de pares y sirve un archivo solo a una solicitud que lleve una autorización de corta duración del servidor que nombra, para ese único archivo, y solo a direcciones de su propia red, una descarga a la vez. Nunca sirve una partida guardada, una clave, un juego ni un ajuste. Lo que guarda se lista en `sd:/config/playshelf/peers.json`.

## Descargas

Un paquete se instala a medida que llega: el instalador le pide al servidor los rangos que necesita, cada uno una solicitud firmada del cliente del SDK, de modo que la instalación continúa mientras el paquete se descarga y no ocupa más espacio que él mismo. El contenido lo verifica el instalador a medida que lo lee; el SHA-256 del archivo completo solo se verifica para un paquete descargado por adelantado, que el cliente escribe en la tarjeta SD (una descarga interrumpida se reanuda donde se detuvo, con el archivo verificado de nuevo antes) y que se instala desde ese archivo una vez completo.

## Certificados

Cada conexión es HTTPS con su certificado verificado; ningún ajuste desactiva la verificación.

- Un servidor con un certificado de una autoridad conocida (Let's Encrypt, por ejemplo) es de confianza tal como está.
- Un servidor **en su red** con un certificado propio: el emparejamiento muestra la huella de su clave, junto al código. Compárela con la que muestra el servidor; una vez emparejado, el servidor es de confianza solo con esa clave (fijada).
- Si se reinstala o recibe un certificado nuevo, el servidor muestra otra clave: PlayShelf la rechaza. Olvide el emparejamiento en el perfil del servidor y empareje de nuevo, después de comparar la nueva clave.

## Dónde se guardan los servidores

`sd:/config/playshelf/servers.json`: el nombre, las direcciones y el `uid` de cada servidor. Sus credenciales están en `lantern.json`, por ese `uid`.

Volver al [README](../../README.md).
