<!-- translated from docs/servers.md, sha256 55d7c49b8798 -->
# Bibliotheekservers

PlayShelf installeert vanaf een bibliotheekserver die je zelf draait, op een computer of een NAS, en die [Lantern](https://lantern.boreale.dev) spreekt: het leest de catalogus van de server en downloadt er dan de pakketten van, elk gecontroleerd aan de hand van de grootte en de SHA-256 die de server heeft opgegeven. Je kunt tot 16 servers bewaren, elk met een eigen adres.

Lantern is het enige protocol dat PlayShelf spreekt. Een server die een ander protocol spreekt (AeroFoil, Ownfoil, een JSON-index, dat van Tinfoil) heeft een bridge nodig die hem als Lantern aanbiedt: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

PlayShelf stuurt geen enkele identificatie van de console naar een server.

## Een server toevoegen

**Server toevoegen**, op *Start* en in de *Catalogus* zolang er nog geen server is, daarna via de pil **Server** van de *Catalogus*:

- **Naam**: zoals de Catalogus hem toont.
- **Op dit netwerk** en **Via internet**: de `https://`-adressen van de server, minstens een ervan. Alleen `https://`: de catalogus en de pakketten moeten via een geverifieerde verbinding binnenkomen.
- **Gebruikt adres**: **Automatisch** gebruikt het netwerkadres als de server daar antwoordt, anders dat van internet; of altijd een van beide.
- **Koppeling**: of deze console met de server is gekoppeld. **Opslaan** koppelt een nieuwe server meteen.

**Zoeken op dit netwerk** stuurt een ontdekkingsverzoek over het netwerk van de console (UDP-poort 47115) en toont de Lantern-servers die antwoorden, om er een toe te voegen met zijn adres al ingevuld.

## Koppeling

Een server laat een console binnen zodra iemand dat aan de kant van de server heeft goedgekeurd:

1. PlayShelf vraagt de server om een code en toont hem, met een QR-code.
2. Voer op de pagina van de server (het getoonde adres) de code in, of scan de QR-code met een telefoon, en meld je daar aan om deze console binnen te laten.
3. PlayShelf krijgt bericht en bewaart wat de server hem gaf: een token, gebonden aan een sleutel die deze console alleen voor deze server heeft gemaakt. Elk verzoek wordt met die sleutel ondertekend, dus een kopie van alleen het token opent niets.

Het token en de sleutel worden bewaard in `sd:/config/playshelf/lantern.json`, verzegeld voor deze console (versleuteld en geauthenticeerd met sleutels die van die van de console zelf zijn afgeleid): een kopie van de SD-kaart opent elders niets. *Koppeling vergeten*, in het profiel van de server, of het verwijderen van de server, wist ze; de eigen lijst met apparaten van de server ruim je zelf op aan zijn kant.

## Wat een server aanbiedt

De catalogus bestaat uit de secties en de games van de server, met hun groottes en versies, en zijn bericht van de dag. Als de server titelkaarten bewaart, vraagt PlayShelf die van de eerste 300 games op: hun uitgever, datum, genres en pictogram vullen aan wat Nlib API niet weet (een game waarvoor het geen pagina heeft, of geen netwerk), en het pictogram verschijnt in *Downloads*. Een server biedt meer of minder dan dat, en PlayShelf toont wat hij aanbiedt. Zodra zijn catalogus is gelezen, heeft zijn pil **Server** in de *Catalogus* tot drie extra regels, en de kaart van een game tot twee (in de *Catalogus*, en in de *Bibliotheek* voor een game van die server):

- **Cheats**: de cheats van de server, per game en build. **Install** schrijft het bestand van een build op de plek waar Atmosphère ernaar zoekt, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Alle builds installeren** schrijft ze allemaal, en Atmosphère laadt degene die bij de versie van de game past. De codes van een build kunnen worden getoond, en een bestand kan worden verwijderd.
- **Save backups**: de saves van een gebruiker (eerst gekozen als de console er meerdere heeft) en de kopieën ervan op de server. **Nu een back-up van deze savegame maken** stuurt de save van de game, met een notitie om hem te herkennen; **Terugzetten op deze console** vervangt de save door een kopie. De save die hij vervangt, wordt eerst op de SD-kaart bewaard, in `sd:/config/playshelf/saves/<title id>/`, en teruggezet als er iets misgaat. Een game moet een keer op de console zijn gespeeld om een save te hebben waarin je er een kunt terugzetten.
- **Requests**: de games die je aan de server hebt gevraagd, en hoe het ermee staat; **Een spel aanvragen** zoekt er een op naam in de titeldatabases, of op zijn title id.

Wat iemand mag doen, hangt af van de scopes die de server aan deze console gaf toen hij werd gekoppeld.

## Homebrew

De *Catalogus* toont de homebrew die een server voor de console aanbiedt (SPEC § 8) als zijn pil *Tonen* *Homebrew* zegt: zijn naam, versie en auteur, en of de console hem heeft of een update. De *Bibliotheek* toont, met dezelfde pil, de homebrew die de console heeft, en *Start* krijgt een tegel met hoeveel er een update hebben (ook geteld in de badge van Start). **Installeren** haalt het pakket in zijn geheel op, controleert de grootte en de SHA-256 tegen wat de server heeft opgegeven, en schrijft het dan waar het Switch-profiel zegt: een enkele `.nro` op `sd:/switch/<id>/<id>.nro`, een overlay in `sd:/switch/.overlays/`, een archief uitgepakt in een eigen map. Elk bestand van een archief wordt tegen het manifest van het pakket gecontroleerd voordat er een op zijn plaats wordt gezet. Een pakket dat buiten zijn eigen mappen schrijft (bijvoorbeeld onder `sd:/atmosphere/`) toont eerst elk pad en installeert alleen als je akkoord gaat. Een **update** van een enkel bestand hergebruikt wat de kopie op de SD-kaart al bevat: als het pakket een chunkindex biedt (SPEC § 22), worden alleen de chunks die verschillen gedownload, elk gecontroleerd, en het hele bestand aan het eind (een server zonder index, of een index die niet klopt, geeft het hele bestand zoals voorheen). Als de server peers aanbiedt (SPEC § 19), vraagt de console eerst, hoogstens een keer per minuut, aan de andere gekoppelde consoles van het netwerk of er een het pakket al heeft: wat een peer geeft, wordt chunk voor chunk en als geheel gecontroleerd zoals elke download, met een machtiging die dit ene bestand noemt en niets van de inloggegevens van de server, en een peer die het niet heeft of faalt, wordt overgeslagen (zie hieronder voor de omgekeerde richting). Als de installatie klaar is, zegt de melding waar het pakket vandaan kwam: de peer die het gaf, of hoe weinig ervan een update moest downloaden. Een **update** verwijdert ook de bestanden die de nieuwe versie niet meer meelevert; **Verwijderen** wist wat de homebrew heeft geschreven en de mappen die hij leeg heeft achtergelaten. Een **port** (een engine die is herbouwd om een game te draaien, SPEC § 8.6) heeft bestanden uit je eigen kopie van de game nodig: het menu van de port heeft **Speldata controleren**, dat elk vereist bestand zoekt waar de vermelding zegt (bijvoorbeeld onder `sd:/switch/<port>/`), het leest, en zegt welke ontbreken, elk met waar je het in je kopie vindt, of dat een bestand alleen is gevonden en niet geverifieerd. Er wordt nooit iets van de game gedownload. Een vermelding waarvan de gegevensmap buiten de plaatsen ligt die het Switch-profiel voor ports toestaat, wordt niet getoond. Wat is geïnstalleerd, wordt bewaard in `sd:/config/playshelf/homebrew.json`. Met *Downloads › Homebrews delen met het netwerk* aan (uit tot je het aanzet) geeft deze console ook de homebrewbestanden die hij helemaal van een server heeft geïnstalleerd aan de andere gekoppelde consoles van hetzelfde privénetwerk (SPEC § 19.4): hij beantwoordt hun zoektochten naar peers, en levert een bestand alleen aan een verzoek met een kortlevende machtiging van de server die het noemt, voor dat ene bestand, en alleen aan adressen van je eigen netwerk, een download tegelijk. Hij levert nooit een save, een sleutel, een game of een instelling. Wat hij bewaart, staat in `sd:/config/playshelf/peers.json`.

## Downloads

Een pakket wordt geïnstalleerd zoals het binnenkomt: de installer vraagt de server om de bereiken die hij nodig heeft, elk een ondertekend verzoek van de client van de SDK, zodat de installatie doorgaat terwijl het pakket downloadt en geen ruimte kost buiten zichzelf. De inhoud wordt door de installer gecontroleerd terwijl hij hem leest; de SHA-256 van het hele bestand wordt alleen gecontroleerd voor een vooraf opgehaald pakket, dat de client naar de SD-kaart schrijft (een afgebroken download hervat waar hij stopte, met het bestand eerst opnieuw gehasht) en dat vanuit dat bestand wordt geïnstalleerd zodra het compleet is.

## Certificaten

Elke verbinding is HTTPS met een geverifieerd certificaat; geen enkele instelling zet de controle uit.

- Een server met een certificaat van een bekende autoriteit (Let's Encrypt, bijvoorbeeld) wordt vertrouwd zoals hij is.
- Een server **op je netwerk** met een eigen certificaat: de koppeling toont de vingerafdruk van zijn sleutel, naast de code. Vergelijk hem met die de server toont; eenmaal gekoppeld wordt de server alleen met die sleutel vertrouwd (gepind).
- Opnieuw geïnstalleerd, of van een nieuw certificaat voorzien, toont de server een andere sleutel: PlayShelf weigert hem. Vergeet de koppeling in het profiel van de server en koppel opnieuw, na vergelijking van de nieuwe sleutel.

## Waar de servers worden bewaard

`sd:/config/playshelf/servers.json`: de naam, de adressen en de `uid` van elke server. Zijn inloggegevens staan in `lantern.json`, onder die `uid`.

Terug naar de [README](../../README.md).
