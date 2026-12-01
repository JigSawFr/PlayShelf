<!-- translated from docs/troubleshooting.md, sha256 edf5576b6ee2 -->
# Fehlerbehebung

Was zu tun ist, wenn ein Katalog nicht gelesen werden kann, ein Server nicht gefunden wird, ein Download fehlschlägt oder ein installiertes Spiel nicht startet, und wie du einen Bericht sendest.

## Der Katalog kann nicht gelesen werden

*Der Katalog konnte nicht gelesen werden*, mit dem Grund:

- **diese Konsole ist nicht mit dem Server gekoppelt**: Koppele sie erneut, über die Frage, die PlayShelf stellt, oder das Profil des Servers. Siehe [Kopplung](servers.md#kopplung).
- **abgelehnt (der Schlüssel des Servers ist nicht der gepinnte)**: Der Server wurde neu installiert oder hat ein anderes Zertifikat bekommen. Vergiss die Kopplung im Profil des Servers und koppele neu, nachdem du den neuen Schlüssel verglichen hast. Siehe [Zertifikate](servers.md#zertifikate).
- **ein anderer Server als der gekoppelte**: Die Adresse antwortet jetzt mit einem anderen Server; prüfe sie oder koppele neu.
- **der Server spricht kein Lantern**: Die Adresse gehört nicht zu einem Lantern-Server. Ein Server anderer Art braucht eine [Bridge](https://github.com/JigSawFr/lantern-bridge).

**Neu lesen** unter dem Katalog liest ihn noch einmal vom Server.

## Kein Server im Netzwerk gefunden

*In diesem Netzwerk suchen* listet die Server auf, die auf eine Discovery-Anfrage an UDP-Port 47115 antworten (Lantern-Server tun das). Nichts gefunden:

- der Server ist aus oder in einem anderen Netzwerk als die Konsole (ein Gast-WLAN, ein anderes Subnetz);
- eine Firewall auf dem Computer des Servers blockiert UDP-Port 47115;
- der Server antwortet nicht auf Discovery: Füge ihn von Hand mit *Server hinzufügen* und seiner `https://`-Adresse hinzu.

## Ein Download schlägt fehl

Das Paket sagt, warum, und was zu tun ist: siehe [Wenn ein Download stoppt](downloads.md#wenn-ein-download-stoppt).

## Ein installiertes Spiel startet nicht

- sys-patch oder Sigpatches fehlen oder sind älter als die Firmware der Konsole: Aktualisiere sie.
- Ein Update oder ein Zusatzinhalt braucht eine neuere Firmware als die der Konsole.
- Das Basisspiel fehlt: Ein Update oder ein Zusatzinhalt allein startet nicht. Die Seite des Spiels installiert, was fehlt.

## Namen oder Symbole fehlen

Ein Spiel, das nur durch seinen Dateinamen bekannt ist, bekommt seinen Namen und sein Symbol aus der Titeldatenbank: *Optionen › Titeldatenbank › Herunterladen*, dann ab und zu **Jetzt aktualisieren**. Eine Quelle, die fehlschlägt, sagt das unter *Quellen*, mit dem Grund. Ein Symbol, das noch fehlt, kommt von der Nlib API, wenn die Konsole online ist und *Symbole und Spielseiten von Nlib API* an ist; ein Spiel, das sie nicht kennt, wird erst nach einem Neustart von PlayShelf erneut angefragt.

## Einen Bericht senden

*Info › Hilfe & Diagnose*:

- **Diagnosebericht exportieren** speichert einen auf der SD-Karte, zum Anhängen an einen [Fehlerbericht](https://github.com/JigSawFr/PlayShelf/issues/new). Er enthält nie die Seriennummer der Konsole.
- **Bericht senden…** legt ihn in einem geheimen Gist deines GitHub-Kontos ab und zeigt seinen Link mit einem QR-Code.
- Ganz ohne Netzwerk oder Konto kann der Bericht die Konsole als Fotos verlassen: Im Entwicklermodus zeigt *Diagnosebericht anzeigen*, dann **R**, ihn als QR-Codes (vier pro Seite, der Anfang des Logs wird weggelassen, wenn es zu viele würden). Fotografiere jeden Code, in beliebiger Reihenfolge, und führe `python3 tools/decode_report.py photo1.jpg photo2.jpg …` aus (braucht `pip install zxing-cpp pillow zstandard`), um den Bericht wieder zusammenzusetzen; hänge die Datei, die es schreibt, an den Fehlerbericht an.

Ein Absturz wird als Absturzdatei gespeichert, die der nächste Start meldet und zum Senden anbietet.

Zurück zum [README](../../README.md).
