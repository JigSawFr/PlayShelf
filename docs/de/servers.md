<!-- translated from docs/servers.md, sha256 55d7c49b8798 -->
# Bibliotheksserver

PlayShelf installiert von einem Bibliotheksserver, den du selbst betreibst, auf einem Computer oder einem NAS, und der [Lantern](https://lantern.boreale.dev) spricht: Es liest den Katalog des Servers und lädt dann die Pakete von dort herunter, jedes geprüft gegen die Größe und die SHA-256, die der Server angekündigt hat. Bis zu 16 Server können gespeichert werden, jeder mit seiner eigenen Adresse.

Lantern ist das einzige Protokoll, das PlayShelf spricht. Ein Server, der ein anderes spricht (AeroFoil, Ownfoil, ein JSON-Index, das von Tinfoil), braucht eine Bridge, die ihn als Lantern bereitstellt: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

PlayShelf sendet keine Kennung der Konsole an einen Server.

## Einen Server hinzufügen

**Server hinzufügen**, auf *Start* und im *Katalog*, solange es noch keinen Server gibt, danach über die Pille **Server** des *Katalogs*:

- **Name**: so, wie der Katalog ihn zeigt.
- **In diesem Netzwerk** und **Über das Internet**: die `https://`-Adressen des Servers, mindestens eine davon. Nur `https://`: Der Katalog und die Pakete müssen über eine verifizierte Verbindung kommen.
- **Verwendete Adresse**: **Automatisch** nimmt die Netzwerkadresse, wenn der Server dort antwortet, sonst die Internetadresse; oder immer eine von beiden.
- **Kopplung**: ob diese Konsole mit dem Server gekoppelt ist. **Speichern** koppelt einen neuen Server sofort.

**In diesem Netzwerk suchen** sendet eine Discovery-Anfrage ins Netzwerk der Konsole (UDP-Port 47115) und listet die Lantern-Server auf, die antworten, damit du einen mit ausgefüllter Adresse hinzufügen kannst.

## Kopplung

Ein Server lässt eine Konsole erst ein, wenn eine Person auf der Seite des Servers zugestimmt hat:

1. PlayShelf fragt den Server nach einem Code und zeigt ihn zusammen mit einem QR-Code.
2. Gib auf der Seite des Servers (die angezeigte Adresse) den Code ein oder scanne den QR-Code mit einem Handy und melde dich dort an, um diese Konsole einzulassen.
3. PlayShelf wird benachrichtigt und behält, was der Server ihm gegeben hat: ein Token, gebunden an einen Schlüssel, den diese Konsole nur für diesen Server erzeugt hat. Jede Anfrage wird mit diesem Schlüssel signiert, sodass eine Kopie des Tokens allein nichts öffnet.

Das Token und der Schlüssel liegen in `sd:/config/playshelf/lantern.json`, für diese Konsole versiegelt (verschlüsselt und authentifiziert mit Schlüsseln, die aus denen der Konsole abgeleitet sind): Eine Kopie der SD-Karte öffnet anderswo nichts. *Kopplung vergessen* im Profil des Servers oder das Löschen des Servers löscht sie; die Geräteliste des Servers selbst räumst du auf seiner Seite auf.

## Was ein Server anbietet

Der Katalog besteht aus den Bereichen und Spielen des Servers, mit ihren Größen und Versionen, und seiner Nachricht des Tages. Wenn der Server Titelblätter führt, fragt PlayShelf die der ersten 300 Spiele an: Ihr Publisher, Datum, Genres und Symbol füllen, was die Nlib API nicht kennt (ein Spiel, für das sie keine Seite hat, oder kein Netzwerk), und das Symbol erscheint in den *Downloads*. Ein Server bietet mehr oder weniger als das an, und PlayShelf zeigt, was er anbietet. Sobald sein Katalog gelesen ist, hat seine Pille **Server** im *Katalog* bis zu drei weitere Zeilen und die Seite eines Spiels bis zu zwei (im *Katalog* und in der *Bibliothek* für ein Spiel dieses Servers):

- **Cheats**: die Cheats des Servers, nach Spiel und Build. **Install** schreibt die Datei eines Builds dorthin, wo Atmosphère sie sucht, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Alle Builds installieren** schreibt alle, und Atmosphère lädt den, der zur Version des Spiels passt. Die Codes eines Builds können angezeigt und eine Datei entfernt werden.
- **Save backups**: die Spielstände eines Benutzers (zuerst gewählt, wenn die Konsole mehrere hat) und die Kopien des Servers davon. **Diesen Spielstand jetzt sichern** sendet den Spielstand des Spiels, mit einer Notiz zur Unterscheidung; **Auf diese Konsole zurückspielen** ersetzt den Spielstand durch eine Kopie. Der Spielstand, den sie ersetzt, wird zuvor auf der SD-Karte aufbewahrt, in `sd:/config/playshelf/saves/<title id>/`, und zurückgespielt, falls etwas schiefgeht. Ein Spiel muss einmal auf der Konsole gespielt worden sein, damit es einen Spielstand gibt, in den man einen zurückspielen kann.
- **Requests**: die Spiele, die du beim Server angefragt hast, und wie es um jedes steht; **Ein Spiel anfragen** findet eines anhand seines Namens in den Titeldatenbanken oder seiner Title-ID.

Was eine Person tun darf, hängt von den Scopes ab, die der Server dieser Konsole bei der Kopplung gegeben hat.

## Homebrew

Der *Katalog* listet die Homebrews auf, die ein Server für die Konsole anbietet (SPEC § 8), wenn seine Pille *Anzeigen* auf *Homebrew* steht: ihren Namen, ihre Version und ihren Autor und ob die Konsole sie hat oder ein Update. Die *Bibliothek* zeigt mit derselben Pille die Homebrews, die die Konsole hat, und *Start* bekommt eine Kachel mit der Zahl derer, die ein Update haben (auch im Badge von Start gezählt). **Installieren** holt das Paket als Ganzes, prüft seine Größe und SHA-256 gegen das, was der Server angekündigt hat, und schreibt es dann dorthin, wo das Switch-Profil es vorgibt: eine einzelne `.nro` nach `sd:/switch/<id>/<id>.nro`, ein Overlay nach `sd:/switch/.overlays/`, ein Archiv entpackt in einen eigenen Ordner. Jede Datei eines Archivs wird gegen das Manifest des Pakets geprüft, bevor eine davon an ihren Platz verschoben wird. Ein Paket, das außerhalb seiner eigenen Ordner schreibt (zum Beispiel unter `sd:/atmosphere/`), zeigt zuerst jeden Pfad und installiert nur, wenn du zustimmst. Ein **Update** einer einzelnen Datei nutzt wieder, was die Kopie auf der SD-Karte schon enthält: Bietet das Paket einen Chunk-Index an (SPEC § 22), werden nur die Chunks heruntergeladen, die sich unterscheiden, jeder geprüft, und die ganze Datei wird am Ende geprüft (ein Server ohne Index oder ein Index, der nicht passt, liefert wie bisher die ganze Datei). Bietet der Server Peers an (SPEC § 19), fragt die Konsole zuerst, höchstens einmal pro Minute, die anderen gekoppelten Konsolen des Netzwerks, ob eine das Paket schon hat: Was ein Peer liefert, wird wie jeder Download Chunk für Chunk und als Ganzes geprüft, mit einer Berechtigung, die diese eine Datei nennt und nichts von den Zugangsdaten des Servers, und ein Peer, der es nicht hat oder ausfällt, wird übergangen (siehe unten für die andere Richtung). Ist die Installation fertig, sagt die Meldung, woher das Paket kam: der Peer, der es geliefert hat, oder wie wenig davon ein Update herunterladen musste. Ein **Update** entfernt auch die Dateien, die die neue Version nicht mehr mitbringt; **Entfernen** löscht, was das Homebrew geschrieben hat, und die Ordner, die es leer hinterlassen hat. Ein **Port** (eine Engine, die neu gebaut wurde, um ein Spiel auszuführen, SPEC § 8.6) braucht Dateien aus deiner eigenen Kopie des Spiels: Das Menü des Ports hat **Spieldaten prüfen**, das jede nötige Datei dort sucht, wo der Eintrag es angibt (zum Beispiel unter `sd:/switch/<port>/`), sie liest und sagt, welche fehlen, jede mit dem Hinweis, wo man sie in deiner Kopie findet, oder ob eine Datei nur gefunden und nicht verifiziert wurde. Vom Spiel wird nie etwas heruntergeladen. Ein Eintrag, dessen Datenordner außerhalb der Orte liegt, die das Switch-Profil für Ports erlaubt, wird nicht aufgelistet. Was installiert ist, steht in `sd:/config/playshelf/homebrew.json`. Mit *Downloads › Homebrews im Netzwerk teilen* an (es ist aus, bis du es einschaltest) gibt diese Konsole auch die Homebrew-Dateien, die sie ganz von einem Server installiert hat, an die anderen gekoppelten Konsolen desselben privaten Netzwerks weiter (SPEC § 19.4): Sie beantwortet deren Suchen nach Peers und liefert eine Datei nur auf eine Anfrage, die eine kurzlebige Berechtigung des Servers trägt, den sie nennt, für diese Datei allein, und nur an Adressen deines eigenen Netzwerks, ein Download nach dem anderen. Sie liefert nie einen Spielstand, einen Schlüssel, ein Spiel oder eine Einstellung. Was sie bereithält, steht in `sd:/config/playshelf/peers.json`.

## Downloads

Ein Paket wird installiert, während es ankommt: Der Installer fragt den Server nach den Bereichen, die er braucht, jeweils eine signierte Anfrage des Clients des SDK, sodass die Installation weiterläuft, während das Paket heruntergeladen wird, und über sich hinaus keinen Platz braucht. Die Inhalte werden vom Installer beim Lesen geprüft; die SHA-256 der ganzen Datei wird nur für ein im Voraus geladenes Paket geprüft, das der Client auf die SD-Karte schreibt (ein abgebrochener Download setzt dort fort, wo er stehen blieb, wobei die Datei zuvor erneut gehasht wird) und das, sobald es vollständig ist, aus dieser Datei installiert wird.

## Zertifikate

Jede Verbindung ist HTTPS mit verifiziertem Zertifikat; keine Einstellung schaltet die Prüfung aus.

- Einem Server mit einem Zertifikat einer bekannten Autorität (zum Beispiel Let's Encrypt) wird so vertraut, wie er ist.
- Bei einem Server **in deinem Netzwerk** mit einem eigenen Zertifikat zeigt die Kopplung neben dem Code den Fingerabdruck seines Schlüssels. Vergleiche ihn mit dem, den der Server zeigt; einmal gekoppelt, wird dem Server nur noch mit diesem Schlüssel vertraut (gepinnt).
- Wird der Server neu installiert oder bekommt er ein neues Zertifikat, zeigt er einen anderen Schlüssel: PlayShelf lehnt ihn ab. Vergiss die Kopplung im Profil des Servers und koppele neu, nachdem du den neuen Schlüssel verglichen hast.

## Wo die Server gespeichert sind

`sd:/config/playshelf/servers.json`: Name, Adressen und `uid` jedes Servers. Seine Zugangsdaten stehen in `lantern.json`, unter dieser `uid`.

Zurück zum [README](../../README.md).
