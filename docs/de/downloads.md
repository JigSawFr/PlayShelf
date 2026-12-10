<!-- translated from docs/downloads.md, sha256 1874ac2b9451 -->
# Downloads

Die Seite eines Spiels im *Katalog* fügt seine Pakete den **Downloads** hinzu: sein Basisspiel, seine Updates und seine Zusatzinhalte, jedes ein Paket. Sie werden eines nach dem anderen installiert. Jedes Paket wird installiert, während es ankommt, vom Server über signierte Bereiche gelesen (die `Range`-Anfragen des Lantern-Clients): Nichts wird zuerst auf die SD-Karte geschrieben, sodass es über seine Installation hinaus keinen Platz braucht. Ein im Voraus geladenes Paket (siehe unten) wird aus seiner Datei auf der SD-Karte gelesen, die der Client beim Schreiben gegen Größe und SHA-256 des Servers geprüft hat und die gelöscht wird, sobald das Paket installiert ist.

## Die Warteschlange

Jedes Spiel zeigt seine Pakete, mit ihrem Fortschritt, ihrer Geschwindigkeit und der verbleibenden Zeit; die **Downloads** der Seitenleiste zeigen aus jedem Tab, wie viele übrig sind und wo sie stehen.

- Ⓐ auf einem Spiel oder einem Paket: **Pausieren** oder **Fortsetzen**, **Erneut versuchen** oder **Entfernen** (was bisher installiert wurde, wird gelöscht).
- Die eigenen Aktionen der Warteschlange: **Alle pausieren**, **Alle fortsetzen**, **Installierte entfernen**.
- Ein Paket, das schon auf der Konsole ist, wird nicht noch einmal installiert.

Die Warteschlange wird auf der SD-Karte gespeichert (`sd:/config/playshelf/queue.json`). Ein abgebrochener Download (PlayShelf geschlossen, die Konsole ausgeschaltet) wird beim nächsten Start pausiert, und seine Installation läuft nach dem Fortsetzen dort weiter, wo sie stehen blieb.

## Wenn ein Download stoppt

Eine verlorene Verbindung oder ein Server, der vorerst nicht antworten kann: PlayShelf versucht es dreimal von selbst erneut, von dort, wo es stehen blieb, dann sagt das Paket, warum es fehlgeschlagen ist und was zu tun ist:

| Es heißt | Was zu tun ist |
|---|---|
| Verbindung verloren, Server nicht verfügbar | **Erneut versuchen**, sobald der Server wieder da ist. Ein Server mit zwei Adressen: **Andere Adresse des Servers verwenden**. |
| Zugriff verweigert | Der Benutzername oder das Passwort: **Server bearbeiten**. |
| nicht mehr auf dem Server | Das Paket wurde umbenannt oder verschoben: **Im Katalog suchen** findet es wieder. |
| Serverschlüssel nicht vertraut | Der Server zeigt einen anderen Schlüssel: Vergiss den alten in seinem Profil und vertraue dann erneut. Siehe [Zertifikate](servers.md#zertifikate). |
| nicht genug freier Speicher | Schaffe Platz auf der SD-Karte, dann **Erneut versuchen**. |
| beschädigtes Paket | Ein Inhalt des Pakets ist nicht, wie er sein sollte: Die Datei auf dem Server könnte beschädigt sein. |

Ein Inhalt, der nicht von Nintendo signiert ist, stoppt sein Paket: Er könnte verändert oder beschädigt worden sein. **Trotzdem installieren** macht weiter, auf eigenes Risiko.

## NUP-Pakete

Ein Server kann ein Spiel als **NUP**-Paket anbieten, das Format, das die Launcher der Switch 2 lesen. PlayShelf installiert es nie: es **lädt es in den Ordner `/Games/` der SD-Karte herunter**, und der Launcher, den Sie installiert haben (N Launcher, NX2 BreRun…), startet es.

- Aktivieren Sie **I have a launcher for NUP packages** unter *Einstellungen › Downloads*. Bis dahin steht ein NUP im Katalog als *Needs a launcher* und nichts wird heruntergeladen. Ein Spiel, das der Server als NUP und als installierbares Paket anbietet, erscheint nur einmal, als installierbares.
- Die Datei wird als `/Games/<Spiel> [<id>][v<Version>].nup.part` geschrieben und erst umbenannt, wenn ihr SHA-256 dem des Servers entspricht: ein abgebrochener Download hinterlässt nichts, was ein Launcher für ein vollständiges Spiel hält, und läuft dort weiter, wo er stand.
- Eine FAT32-Karte fasst keine Datei ab 4 GiB: mit **Split large NUP packages in parts** (Standard: an) wird ein größeres Paket in Teilen `….nup.001`, `….nup.002`… geschrieben, die die Launcher gemeinsam lesen. Die Konsole sagt nicht, welches Dateisystem die Karte hat: schalten Sie es für eine exFAT-Karte aus, um eine einzelne Datei zu erhalten.
- Eine neuere Version desselben Spiels ersetzt die älteren Dateien erst, wenn sie vollständig und geprüft ist. **Remove from Games** (auf der Seite des Spiels) löscht die Dateien, nie die Spielstände des Launchers.
- Die Liste des Abgelegten ist `sd:/config/playshelf/placed.json`. Nichts wird installiert: das Spiel steht nicht in der Liste der Konsole.

## Einstellungen

Unter der Warteschlange und in [`config.json`](config.md):

- **Kein Standby während Downloads**: Die Konsole geht nicht von selbst in den Ruhemodus, solange Downloads laufen (standardmäßig an).
- **Homebrews im Netzwerk teilen** (standardmäßig aus): siehe [Server › Homebrew](servers.md#homebrew).
- **Verbindungen pro Download**, 1 bis 8 (standardmäßig 4): wie viele Anfragen *Von einer URL installieren* (*Info › Hilfe & Diagnose*) gleichzeitig stellt, jede für ein 4-MB-Stück des Pakets. Die Pakete eines Bibliotheksservers werden über eine Verbindung geholt und dort fortgesetzt, wo sie stehen blieben.
- **Im Voraus laden**: Während ein Paket installiert wird, werden das nächste oder die nächsten zwei auf die SD-Karte geholt, wenn sie Platz für sie und ihre Installation hat; ihre Installation startet dann aus der Datei. Jedes braucht bis zu seiner Installation seine Größe doppelt auf der SD-Karte (standardmäßig aus).
- **I have a launcher for NUP packages** (standardmäßig aus) und **Split large NUP packages in parts** (standardmäßig an): siehe *NUP-Pakete* oben.

## Vor der ersten Installation

So installierte Spiele brauchen sys-patch oder Sigpatches, um zu starten. Findet PlayShelf auf der Konsole keines von beiden, sagt es das vor der Installation und fragt, ob es weitermachen soll.

Zurück zum [README](../../README.md).
