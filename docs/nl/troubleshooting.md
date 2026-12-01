<!-- translated from docs/troubleshooting.md, sha256 edf5576b6ee2 -->
# Problemen oplossen

Wat te doen als een catalogus niet kan worden gelezen, een server niet wordt gevonden, een download mislukt of een geïnstalleerde game niet start, en hoe je een rapport verstuurt.

## De catalogus kan niet worden gelezen

*De catalogus kon niet worden gelezen*, met de reden:

- **deze console is niet gekoppeld aan de server**: koppel opnieuw, vanuit de vraag die PlayShelf stelt of het profiel van de server. Zie [Koppeling](servers.md#koppeling).
- **geweigerd (de sleutel van de server is niet de gepinde)**: de server is opnieuw geïnstalleerd of kreeg een ander certificaat. Vergeet de koppeling in het profiel van de server en koppel opnieuw, na vergelijking van de nieuwe sleutel. Zie [Certificaten](servers.md#certificaten).
- **een andere server dan die was gekoppeld**: het adres wordt nu door een andere server beantwoord; controleer het, of koppel opnieuw.
- **de server spreekt geen Lantern**: het adres is niet dat van een Lantern-server. Een server van een andere soort heeft een [bridge](https://github.com/JigSawFr/lantern-bridge) nodig.

**Opnieuw lezen**, onder de catalogus, leest hem nogmaals van de server.

## Geen server gevonden op het netwerk

*Zoeken op dit netwerk* toont de servers die antwoorden op een ontdekkingsverzoek op UDP-poort 47115 (Lantern-servers doen dat). Niets gevonden:

- de server staat uit, of op een ander netwerk dan de console (een gast-wifi, een ander subnet);
- een firewall op de computer van de server blokkeert UDP-poort 47115;
- de server antwoordt niet op ontdekking: voeg hem met de hand toe met *Server toevoegen* en zijn `https://`-adres.

## Een download mislukt

Het pakket zegt waarom, met wat je kunt doen: zie [Wanneer een download stopt](downloads.md#wanneer-een-download-stopt).

## Een geïnstalleerde game start niet

- sys-patch of sigpatches ontbreken, of zijn ouder dan de firmware van de console: werk ze bij.
- Een update of extra content heeft een nieuwere firmware nodig dan die van de console.
- De basisgame ontbreekt: een update of extra content alleen start niet. De pagina van de game installeert wat ontbreekt.

## Namen of pictogrammen ontbreken

Een game die alleen bekend is op zijn bestandsnaam, haalt zijn naam en pictogram uit de titeldatabase: *Voorkeuren › Titeldatabase › Downloaden*, en af en toe **Nu bijwerken**. Een bron die faalt, zegt het onder *Bronnen*, met de reden. Een pictogram dat nog ontbreekt, komt van Nlib API als de console online is en *Pictogrammen en spelpagina's van Nlib API* aan staat; een game die het niet kent, wordt pas opnieuw gevraagd zodra PlayShelf herstart.

## Een rapport versturen

*Info › Hulp en diagnose*:

- **Een diagnoserapport exporteren** slaat er een op de SD-kaart op, om bij een [bugmelding](https://github.com/JigSawFr/PlayShelf/issues/new) te voegen. Het bevat nooit het serienummer van de console.
- **Rapport versturen…** zet het in een geheime gist van je GitHub-account en toont de link ervan met een QR-code.
- Zonder enig netwerk of account kan het rapport de console verlaten als foto's: in de ontwikkelaarsmodus, *Diagnoserapport tonen*, en dan toont **R** het als QR-codes (vier per pagina, het begin van het logboek weggelaten als het er te veel zouden worden). Fotografeer elke code, in willekeurige volgorde, en voer `python3 tools/decode_report.py photo1.jpg photo2.jpg …` uit (vereist `pip install zxing-cpp pillow zstandard`) om het rapport weer samen te stellen; voeg het bestand dat het schrijft toe aan de bugmelding.

Een crash wordt opgeslagen als crashbestand, dat de volgende start meldt en aanbiedt te versturen.

Terug naar de [README](../../README.md).
