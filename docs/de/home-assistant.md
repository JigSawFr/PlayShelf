<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant und der Boréale-Agent

PlayShelf kann [Home Assistant](https://www.home-assistant.io/) sagen, was es gerade tut: die verbleibenden Downloads, den laufenden, den freien Platz der SD-Karte. Es tut das über den **Boréale-Agent**, ein kleines Programm, das im Hintergrund der Konsole läuft und für alle Boréale-Homebrews eine Verbindung zu deinem MQTT-Broker hält (heute PlayGuard und PlayShelf). Jedes Homebrew steuert seine eigenen Informationen und Befehle bei; der Agent veröffentlicht die der Konsole selbst von allein.

Du brauchst einen MQTT-Broker (die Mosquitto-App von Home Assistant genügt), die [Boréale-Integration](https://github.com/boreale-labs/boreale-ha) in Home Assistant und Atmosphère auf der Konsole (der Agent ist ein Sysmodul).

## Was in Home Assistant erscheint

- **Vom Agenten allein**, ohne ein geöffnetes Homebrew: die Hardware, der Strom, das Netzwerk und der Speicher der Konsole, ob sie online ist und wann sie zuletzt gesehen wurde, und die Benachrichtigungen der Boréale-Homebrews.
- **Mit PlayShelf**: *PlayShelf downloads left*, *PlayShelf download progress*, *PlayShelf last installed*, *PlayShelf SD card free space*, *PlayShelf downloading* und *PlayShelf download problem* sowie die Schaltfläche *Pause PlayShelf downloads*. Sie erscheinen, solange PlayShelf geöffnet ist, und werden nicht verfügbar, wenn es sich schließt. Die Schaltfläche pausiert die Warteschlange; zum Fortsetzen nimm die Konsole.
- **Mit PlayGuard**: der Jugendschutz, die Spielzeit, die Spiele und die Befehle von Home Assistant, wie seine eigene Dokumentation es sagt.

## Von PlayShelf aus einrichten

1. **Optionen › Home-Assistant-Verbindung**: Schalte *Mit dem Broker verbinden* ein und gib die Adresse und den Port des Brokers an, *Sichere Verbindung (TLS)*, wenn er eine nutzt, und den Benutzer und das Passwort, die er erwartet. Diese Einstellungen sind geteilt: PlayGuard und der Agent lesen dieselbe Datei (`sd:/config/boreale/link.conf`), sodass du sie nur einmal festlegst.
2. **Optionen › Boréale-Agent**: Wähle **Installieren**. PlayShelf bringt eine Kopie des Agenten mit, legt sie auf die SD-Karte, startet sie und prüft, dass sie antwortet; antwortet der neue nicht, wird der vorherige wieder eingesetzt. **Mit der Konsole starten** hält ihn nach einem Neustart am Laufen.
3. Füge in Home Assistant die Boréale-Integration hinzu: Sie findet die Konsole von allein auf dem Broker.

Derselbe Bildschirm bietet später **Aktualisieren** an, wenn PlayShelf einen neueren Agenten mitbringt, **Jetzt stoppen** oder **Jetzt starten** und **Entfernen**. Beim Stoppen oder Aktualisieren verlässt der Agent den Broker sauber, sodass Home Assistant die Konsole offline gehen sieht, statt auf ein Timeout zu warten.

## Den Status von PlayShelf veröffentlichen

*Optionen › Publish PlayShelf's state (Boréale agent)* entscheidet, ob PlayShelf überhaupt mit dem Agenten spricht. Aus, bleibt es stumm: keine Downloads, kein freier Platz, keine Schaltfläche, und seine Entitäten werden nicht verfügbar. Der Agent und die anderen Homebrews sind nicht betroffen.

## Gut zu wissen

- Was der Agent und PlayShelf veröffentlichen, geht nur an *deinen* Broker.
- Das Passwort des Brokers liegt in `link.conf` auf der SD-Karte im Klartext, wie die Einstellungen der anderen Homebrews. Nimm einen Benutzer, der nur die Topics dieser Konsole erreicht, und TLS, wenn der Broker es erlaubt.
- Der Agent wird von PlayShelf oder von PlayGuard installiert, je nachdem, was du zuerst nutzt; beide verwalten denselben.
