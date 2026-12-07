<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant y el agente Boréale

PlayShelf puede contarle a [Home Assistant](https://www.home-assistant.io/) lo que está haciendo: las descargas pendientes, la que está en curso, el espacio libre de la tarjeta SD. Lo hace a través del **agente Boréale**, un pequeño programa que se ejecuta en segundo plano en la consola y mantiene una sola conexión con su broker MQTT para todos los homebrews de Boréale (hoy PlayGuard y PlayShelf). Cada homebrew le suma su propia información y sus propias órdenes; el agente publica por sí solo las de la propia consola.

Necesita un broker MQTT (la app Mosquitto de Home Assistant sirve), la [integración Boréale](https://github.com/boreale-labs/boreale-ha) en Home Assistant y Atmosphère en la consola (el agente es un sysmodule).

## Qué aparece en Home Assistant

- **Solo del agente**, sin ningún homebrew abierto: el hardware, la energía, la red y el almacenamiento de la consola, si está en línea y cuándo se vio por última vez, y las notificaciones de los homebrews de Boréale.
- **Con PlayShelf**: *Descargas de PlayShelf pendientes*, *Progreso de la descarga de PlayShelf*, *Última instalación de PlayShelf*, *Espacio libre de la tarjeta SD (PlayShelf)*, *PlayShelf está descargando* y *Problema de descarga de PlayShelf*, y el botón *Pausar las descargas de PlayShelf*. Aparecen mientras PlayShelf está abierto y pasan a no disponibles cuando se cierra. El botón pausa la cola; para reanudar, use la consola.
- **Con PlayGuard**: el control parental, el tiempo de juego, los juegos y las órdenes desde Home Assistant, como dice su propia documentación.

## Configurarlo desde PlayShelf

1. **Preferencias › Enlace con Home Assistant**: active *Conectar con el broker* e indique la dirección y el puerto del broker, *Conexión segura (TLS)* si usa una, y el usuario y la contraseña que espera. Estos ajustes son compartidos: PlayGuard y el agente leen el mismo archivo (`sd:/config/boreale/link.conf`), así que los configura una sola vez.
2. **Preferencias › Agente Boréale**: elija **Instalar**. PlayShelf lleva una copia del agente, la pone en la tarjeta SD, la inicia y comprueba que responde; si el nuevo no responde, se vuelve a poner el anterior. **Iniciar con la consola** lo mantiene en ejecución después de un reinicio.
3. En Home Assistant, agregue la integración Boréale: encuentra sola la consola en el broker.

La misma pantalla ofrece más adelante **Actualizar** cuando PlayShelf lleva un agente más reciente, **Detener ahora** o **Iniciar ahora**, y **Quitar**. Detenerlo o actualizarlo hace que el agente deje el broker limpiamente, de modo que Home Assistant ve la consola pasar a fuera de línea en lugar de esperar un tiempo de espera agotado.

## Publicar el estado de PlayShelf

*Preferencias › Publicar el estado de PlayShelf (agente Boréale)* decide si PlayShelf habla con el agente. Desactivado, se queda en silencio: ni descargas, ni espacio libre, ni botón, y sus entidades pasan a no disponibles. El agente y los demás homebrews no se ven afectados.

## Conviene saber

- Lo que publican el agente y PlayShelf va solo a *su* broker.
- La contraseña del broker se guarda en `link.conf` en la tarjeta SD como texto sin cifrar, como los ajustes de los demás homebrews. Use un usuario que solo pueda acceder a los temas de esta consola, y TLS cuando el broker lo permita.
- El agente lo instala PlayShelf o PlayGuard, el que use primero; ambos administran el mismo.
