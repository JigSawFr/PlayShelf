<!-- translated from docs/downloads.md, sha256 1874ac2b9451 -->
# Downloads

De pagina van een game in de *Catalogus* voegt zijn pakketten toe aan de **Downloads**: zijn basisgame, zijn updates en zijn extra content, elk een pakket. Ze worden na elkaar geïnstalleerd. Elk pakket wordt geïnstalleerd terwijl het binnenkomt, van de server gelezen via ondertekende bereiken (de `Range`-verzoeken van de Lantern-client): er wordt niets eerst naar de SD-kaart geschreven, dus het kost geen ruimte buiten zijn installatie. Een vooraf opgehaald pakket (zie hieronder) wordt gelezen uit zijn bestand op de SD-kaart, dat de client tijdens het schrijven aan de grootte en de SHA-256 van de server heeft getoetst, en dat wordt verwijderd zodra het pakket is geïnstalleerd.

## De wachtrij

Elke game toont zijn pakketten, met hun voortgang, hun snelheid en de resterende tijd; de **Downloads** in de zijbalk tonen hoeveel er nog zijn en waar ze staan, vanuit elk tabblad.

- Ⓐ op een game of een pakket: **Pauzeren** of **Hervatten**, **Opnieuw proberen**, of **Verwijderen** (wat er tot dan toe is geïnstalleerd, wordt gewist).
- De eigen acties van de wachtrij: **Alles pauzeren**, **Alles hervatten**, **Geïnstalleerde wissen**.
- Een pakket dat al op de console staat, wordt niet opnieuw geïnstalleerd.

De wachtrij wordt op de SD-kaart bewaard (`sd:/config/playshelf/queue.json`). Een afgebroken download (PlayShelf gesloten, de console uitgezet) wordt bij de volgende start gepauzeerd, en zijn installatie gaat door vanaf waar hij stopte zodra hij wordt hervat.

## Wanneer een download stopt

Een verloren verbinding of een server die even niet kan antwoorden: PlayShelf probeert het zelf drie keer opnieuw, vanaf waar het stopte, en dan zegt het pakket waarom het is mislukt en wat je kunt doen:

| Zegt | Wat te doen |
|---|---|
| verbinding verbroken, server niet beschikbaar | **Opnieuw proberen** zodra de server terug is. Een server met twee adressen: **Het andere adres van de server gebruiken**. |
| toegang geweigerd | De gebruikersnaam of het wachtwoord: **Server bewerken**. |
| niet meer op de server | Het pakket is hernoemd of verplaatst: **Zoeken in de catalogus** vindt het weer. |
| sleutel van de server niet vertrouwd | De server toont een andere sleutel: vergeet de oude in zijn profiel en vertrouw hem dan opnieuw. Zie [Certificaten](servers.md#certificaten). |
| niet genoeg vrije ruimte | Maak ruimte vrij op de SD-kaart en kies dan **Opnieuw proberen**. |
| beschadigd pakket | Een inhoud van het pakket is niet wat hij zou moeten zijn: het bestand op de server kan beschadigd zijn. |

Een inhoud die niet door Nintendo is ondertekend, stopt zijn pakket: hij kan zijn veranderd of beschadigd. **Toch installeren** gaat door, op eigen risico.

## NUP-pakketten

Een server kan een spel aanbieden als **NUP**-pakket, het formaat dat de launchers van de Switch 2 lezen. PlayShelf installeert er nooit een: het **downloadt het naar de map `/Games/` van de SD-kaart**, en de launcher die je hebt geïnstalleerd (N Launcher, NX2 BreRun…) start het.

- Zet **I have a launcher for NUP packages** aan in *Voorkeuren › Downloads*. Tot dan staat een NUP in de Catalogus als *Needs a launcher* en wordt niets gedownload. Een spel dat de server zowel als NUP als als installeerbaar pakket aanbiedt, staat er één keer, als installeerbaar.
- Het bestand wordt geschreven als `/Games/<spel> [<id>][v<versie>].nup.part` en pas hernoemd als de SHA-256 overeenkomt met die van de server: een onderbroken download laat niets achter wat een launcher voor een compleet spel aanziet en gaat verder waar hij bleef.
- Een FAT32-kaart bevat geen bestanden van 4 GiB of meer: met **Split large NUP packages in parts** aan (standaard) wordt een groter pakket in delen `….nup.001`, `….nup.002`… geschreven die de launchers samen lezen. De console zegt niet welk bestandssysteem de kaart heeft: zet het uit voor een exFAT-kaart om één bestand te krijgen.
- Een nieuwere versie van hetzelfde spel vervangt de oudere bestanden pas als ze compleet en gecontroleerd is. **Remove from Games** (op de pagina van het spel) verwijdert de bestanden, nooit de saves van de launcher.
- De lijst van wat is geplaatst is `sd:/config/playshelf/placed.json`. Er wordt niets geïnstalleerd: het spel staat niet in de lijst van de console.

## Instellingen

Onder de wachtrij, en in [`config.json`](config.md):

- **Geen slaapstand tijdens downloads**: de console gaat niet uit zichzelf in de slaapstand zolang er downloads lopen (standaard aan).
- **Homebrews delen met het netwerk** (standaard uit): zie [Servers › Homebrew](servers.md#homebrew).
- **Verbindingen per download**, 1 tot 8 (standaard 4): hoeveel verzoeken *Installeren vanaf een URL* (*Info › Hulp en diagnose*) tegelijk doet, elk voor een stuk van 4 MB van het pakket. De pakketten van een bibliotheekserver worden met één verbinding opgehaald, hervat waar het stopte.
- **Vooraf downloaden**: terwijl een pakket wordt geïnstalleerd, worden het volgende of de twee volgende naar de SD-kaart opgehaald, als er ruimte is voor ze en hun installatie; hun installatie start dan vanuit het bestand. Elk neemt zijn grootte tweemaal in op de SD-kaart tot het is geïnstalleerd (standaard uit).
- **I have a launcher for NUP packages** (standaard uit) en **Split large NUP packages in parts** (standaard aan): zie *NUP-pakketten* hierboven.

## Vóór de eerste installatie

Games die zo worden geïnstalleerd, hebben sys-patch of sigpatches nodig om te starten. Als PlayShelf geen van beide op de console vindt, zegt het dat voordat het installeert en vraagt het of je door wilt gaan.

Terug naar de [README](../../README.md).
