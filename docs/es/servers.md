<!-- translated from docs/servers.md, sha256 55d7c49b8798 -->
# Servidores de biblioteca

PlayShelf instala desde un servidor de biblioteca que gestionas tú, en un ordenador o un NAS, y que hable [Lantern](https://lantern.boreale.dev): lee el catálogo del servidor y después descarga de él los paquetes, cada uno comprobado con el tamaño y el SHA-256 que el servidor anunció. Se pueden guardar hasta 16 servidores, cada uno con su propia dirección.

Lantern es el único protocolo que habla PlayShelf. Un servidor que hable otro (AeroFoil, Ownfoil, un índice JSON, el de Tinfoil) necesita un puente que lo sirva como Lantern: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

PlayShelf no envía a ningún servidor ningún identificador de la consola.

## Añadir un servidor

**Añadir un servidor**, en *Inicio* y en el *Catálogo* mientras todavía no hay ningún servidor, y después desde la píldora **Servidor** del *Catálogo*:

- **Nombre**: tal como lo muestra el Catálogo.
- **En esta red** y **Por Internet**: las direcciones `https://` del servidor, al menos una de ellas. Solo `https://`: el catálogo y los paquetes deben llegar por una conexión verificada.
- **Dirección usada**: **Automática** usa la dirección de la red cuando el servidor responde allí y, si no, la de Internet; o siempre una de ellas.
- **Emparejamiento**: si esta consola está emparejada con el servidor. **Guardar** empareja un servidor nuevo en el acto.

**Buscar en esta red** envía una solicitud de descubrimiento por la red de la consola (puerto UDP 47115) y enumera los servidores Lantern que responden, para añadir uno con su dirección ya rellenada.

## Emparejamiento

Un servidor deja entrar a una consola cuando una persona lo ha aceptado en el lado del servidor:

1. PlayShelf le pide un código al servidor y lo muestra, con un código QR.
2. En la página del servidor (la dirección mostrada), introduce el código, o escanea el código QR con un teléfono, e inicia sesión allí para dejar entrar a esta consola.
3. PlayShelf recibe el aviso y guarda lo que le dio el servidor: un token, ligado a una clave que esta consola creó solo para este servidor. Cada solicitud se firma con esa clave, así que una copia del token por sí sola no abre nada.

El token y la clave se guardan en `sd:/config/playshelf/lantern.json`, sellados para esta consola (cifrados y autenticados con claves derivadas de las de la propia consola): una copia de la tarjeta SD no abre nada en otro sitio. *Olvidar el emparejamiento*, en el perfil del servidor, o eliminar el servidor, los borra; la lista de dispositivos del propio servidor te corresponde ordenarla a ti, en su lado.

## Qué ofrece un servidor

El catálogo son las secciones del servidor y sus juegos, con sus tamaños y versiones, y su mensaje del día. Cuando el servidor guarda fichas de títulos, PlayShelf pide las de los primeros 300 juegos: su editora, su fecha, sus géneros y su icono completan lo que Nlib API no conoce (un juego del que no tiene página, o sin red), y el icono aparece en *Descargas*. Un servidor ofrece más o menos que eso, y PlayShelf muestra lo que ofrece. Una vez leído su catálogo, su píldora **Servidor** en el *Catálogo* tiene hasta tres líneas más, y la ficha de un juego hasta dos (en el *Catálogo*, y en la *Biblioteca* para un juego de ese servidor):

- **Cheats**: los cheats del servidor, por juego y por build. **Instalar** escribe el archivo de una build donde Atmosphère lo busca, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Instalar todas las builds** las escribe todas, y Atmosphère carga la que coincide con la versión del juego. Se pueden mostrar los códigos de una build y quitar un archivo.
- **Save backups**: las partidas guardadas de un usuario (se elige primero cuando la consola tiene varios) y las copias que de ellas tiene el servidor. **Hacer ahora una copia de esta partida** envía la partida guardada del juego, con una nota para distinguirla; **Volver a poner en esta consola** sustituye la partida guardada por una copia. La que sustituye se guarda antes en la tarjeta SD, en `sd:/config/playshelf/saves/<title id>/`, y se vuelve a poner si algo sale mal. Un juego debe haberse jugado una vez en la consola para tener una partida guardada en la que poner otra.
- **Requests**: los juegos que le pediste al servidor y cómo está cada uno; **Pedir un juego** encuentra uno por su nombre en las bases de datos de títulos, o por su title id.

Lo que una persona puede hacer depende de los permisos (scopes) que el servidor dio a esta consola al emparejarse.

## Homebrew

El *Catálogo* enumera el homebrew que un servidor ofrece para la consola (SPEC § 8) cuando su píldora *Mostrar* dice *Homebrew*: su nombre, versión y autor, y si la consola lo tiene o tiene una actualización. La *Biblioteca* muestra, con la misma píldora, el homebrew que tiene la consola, e *Inicio* recibe un mosaico con cuántos tienen una actualización (también contados en la insignia de Inicio). **Instalar** descarga el paquete entero, comprueba su tamaño y su SHA-256 con lo que el servidor anunció, y después lo escribe donde indica el perfil de Switch: un único `.nro` en `sd:/switch/<id>/<id>.nro`, un overlay en `sd:/switch/.overlays/`, un archivo comprimido descomprimido en su propia carpeta. Cada archivo de un archivo comprimido se comprueba con el manifiesto del paquete antes de mover ninguno a su sitio. Un paquete que escribe fuera de sus propias carpetas (bajo `sd:/atmosphere/`, por ejemplo) muestra primero cada ruta y solo se instala si lo aceptas. Una **actualización** de un solo archivo reutiliza lo que ya contiene la copia de la tarjeta SD: cuando el paquete ofrece un índice de fragmentos (SPEC § 22), solo se descargan los fragmentos que difieren, cada uno comprobado, y el archivo entero se comprueba al final (un servidor sin índice, o un índice que no coincide, da el archivo entero como antes). Cuando el servidor ofrece pares (SPEC § 19), la consola pregunta primero, como máximo una vez por minuto, a las demás consolas emparejadas de la red si alguna ya tiene el paquete: lo que da un par se comprueba fragmento a fragmento y en conjunto como cualquier descarga, con una autorización que nombra solo este archivo y nada de las credenciales del servidor, y un par que no lo tiene o falla se pasa por alto (más abajo, el caso inverso). Cuando termina la instalación, el mensaje dice de dónde vino el paquete: el par que lo dio, o lo poco que tuvo que descargar una actualización. Una **actualización** también elimina los archivos que la nueva versión ya no incluye; **Quitar** borra lo que escribió el homebrew y las carpetas que dejó vacías. Un **port** (un motor reconstruido para ejecutar un juego, SPEC § 8.6) necesita archivos de tu propia copia del juego: el menú del port tiene **Comprobar los datos del juego**, que busca cada archivo requerido donde indica la entrada (bajo `sd:/switch/<port>/`, por ejemplo), lo lee y dice cuáles faltan, cada uno con dónde encontrarlo en tu copia, o si un archivo solo se encontró y no se verificó. Nunca se descarga nada del juego. Una entrada cuya carpeta de datos queda fuera de los lugares que el perfil de Switch permite para los ports no se enumera. Lo instalado se guarda en `sd:/config/playshelf/homebrew.json`. Con *Descargas › Compartir homebrews con la red* activado (está desactivado hasta que lo actives), esta consola también da los archivos de homebrew que instaló enteros desde un servidor a las demás consolas emparejadas de la misma red privada (SPEC § 19.4): responde a sus búsquedas de pares y solo sirve un archivo a una solicitud que lleve una autorización de corta duración del servidor que nombra, para ese archivo únicamente, y solo a direcciones de tu propia red, una descarga cada vez. Nunca sirve una partida guardada, una clave, un juego ni un ajuste. Lo que tiene aparece en `sd:/config/playshelf/peers.json`.

## Descargas

Un paquete se instala a medida que llega: el instalador le pide al servidor los rangos que necesita, cada uno una solicitud firmada del cliente del SDK, de modo que la instalación continúa mientras el paquete se descarga y no ocupa más espacio que él mismo. El instalador comprueba el contenido a medida que lo lee; el SHA-256 del archivo entero solo se comprueba para un paquete descargado por adelantado, que el cliente escribe en la tarjeta SD (una descarga interrumpida se reanuda donde se detuvo, tras calcular de nuevo el hash del archivo) y que se instala desde ese archivo una vez completo.

## Certificados

Cada conexión es HTTPS con su certificado verificado; ningún ajuste desactiva la comprobación.

- Un servidor con un certificado de una autoridad conocida (Let's Encrypt, por ejemplo) es de confianza tal cual.
- Un servidor **en tu red** con un certificado propio: el emparejamiento muestra la huella de su clave, junto al código. Compárala con la que muestra el servidor; una vez emparejado, el servidor es de confianza solo con esa clave (anclada).
- Si se reinstala, o recibe un certificado nuevo, el servidor muestra otra clave: PlayShelf la rechaza. Olvida el emparejamiento en el perfil del servidor y empareja de nuevo, tras comparar la nueva clave.

## Dónde se guardan los servidores

`sd:/config/playshelf/servers.json`: el nombre, las direcciones y el `uid` de cada servidor. Sus credenciales están en `lantern.json`, por ese `uid`.

Volver al [README](../../README.md).
