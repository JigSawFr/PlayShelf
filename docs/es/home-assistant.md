<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant y el agente Boréale

PlayShelf puede decirle a [Home Assistant](https://www.home-assistant.io/) lo que está haciendo: las descargas que quedan, la que está en curso, el espacio libre de la tarjeta SD. Lo hace a través del **agente Boréale**, un pequeño programa que se ejecuta en segundo plano en la consola y mantiene una sola conexión con tu broker MQTT para todos los homebrews de Boréale (hoy PlayGuard y PlayShelf). Cada homebrew le añade su propia información y sus propias órdenes; el agente publica por sí solo las de la propia consola.

Necesitas un broker MQTT (el complemento Mosquitto de Home Assistant sirve), la [integración Boréale](https://github.com/boreale-labs/boreale-ha) en Home Assistant y Atmosphère en la consola (el agente es un sysmodule).

## Qué aparece en Home Assistant

- **Solo con el agente**, sin ningún homebrew abierto: el hardware, la alimentación, la red y el almacenamiento de la consola, si está conectada y cuándo se vio por última vez, y las notificaciones de los homebrews de Boréale.
- **Con PlayShelf**: *PlayShelf downloads left*, *PlayShelf download progress*, *PlayShelf last installed*, *PlayShelf SD card free space*, *PlayShelf downloading* y *PlayShelf download problem*, y el botón *Pause PlayShelf downloads*. Aparecen mientras PlayShelf está abierto y pasan a no disponibles cuando se cierra. El botón pausa la cola; para reanudar, usa la consola.
- **Con PlayGuard**: el control parental, el tiempo de juego, los juegos y las órdenes desde Home Assistant, como dice su propia documentación.

## Configúralo desde PlayShelf

1. **Preferencias › Enlace con Home Assistant**: activa *Conectar con el broker* e indica la dirección y el puerto del broker, *Conexión segura (TLS)* si la usa, y el usuario y la contraseña que espera. Estos ajustes son compartidos: PlayGuard y el agente leen el mismo archivo (`sd:/config/boreale/link.conf`), así que los configuras una sola vez.
2. **Preferencias › Agente Boréale**: elige **Instalar**. PlayShelf lleva una copia del agente, la pone en la tarjeta SD, la inicia y comprueba que responde; si el nuevo no responde, se vuelve a poner el anterior. **Iniciar con la consola** lo mantiene en marcha tras un reinicio.
3. En Home Assistant, añade la integración Boréale: encuentra sola la consola en el broker.

La misma pantalla ofrece más adelante **Actualizar** cuando PlayShelf lleva un agente más reciente, **Detener ahora** o **Iniciar ahora**, y **Quitar**. Detener o actualizar hace que el agente deje el broker limpiamente, de modo que Home Assistant ve la consola pasar a desconectada en lugar de esperar un tiempo de espera agotado.

## Publicar el estado de PlayShelf

*Preferencias › Publish PlayShelf's state (Boréale agent)* decide si PlayShelf habla con el agente en absoluto. Desactivado, se queda en silencio: ni descargas, ni espacio libre, ni botón, y sus entidades pasan a no disponibles. El agente y los demás homebrews no se ven afectados.

## Conviene saber

- Lo que publican el agente y PlayShelf va solo a *tu* broker.
- La contraseña del broker se guarda en `link.conf` en la tarjeta SD como texto sin cifrar, como los ajustes de los demás homebrews. Usa un usuario que solo pueda acceder a los topics de esta consola, y TLS cuando el broker lo permita.
- El agente lo instala PlayShelf o PlayGuard, el que uses primero; ambos gestionan el mismo.
