<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant en de Boréale-agent

PlayShelf kan [Home Assistant](https://www.home-assistant.io/) laten weten wat het doet: de resterende downloads, de lopende download, de vrije ruimte op de SD-kaart. Het doet dat via de **Boréale-agent**, een klein programma dat op de achtergrond op de console draait en één verbinding met je MQTT-broker onderhoudt voor elke Boréale-homebrew (vandaag PlayGuard en PlayShelf). Elke homebrew voegt er zijn eigen informatie en opdrachten aan toe; de agent publiceert zelf die van de console.

Je hebt een MQTT-broker nodig (de Mosquitto-app van Home Assistant volstaat), de [Boréale-integratie](https://github.com/boreale-labs/boreale-ha) in Home Assistant, en Atmosphère op de console (de agent is een sysmodule).

## Wat er in Home Assistant verschijnt

- **Alleen van de agent**, zonder dat er een homebrew open is: de hardware, de voeding, het netwerk en de opslag van de console, of hij online is en wanneer hij voor het laatst is gezien, en de meldingen van de Boréale-homebrews.
- **Met PlayShelf**: *PlayShelf downloads left*, *PlayShelf download progress*, *PlayShelf last installed*, *PlayShelf SD card free space*, *PlayShelf downloading* en *PlayShelf download problem*, en de knop *Pause PlayShelf downloads*. Ze verschijnen terwijl PlayShelf open is en worden niet beschikbaar als het sluit. De knop pauzeert de wachtrij; om te hervatten gebruik je de console.
- **Met PlayGuard**: het ouderlijk toezicht, de speeltijd, de games en de opdrachten vanuit Home Assistant, zoals zijn eigen documentatie zegt.

## Instellen vanuit PlayShelf

1. **Voorkeuren › Home Assistant-koppeling**: zet *Verbinden met de broker* aan en geef het adres en de poort van de broker op, *Beveiligde verbinding (TLS)* als hij die gebruikt, en de gebruiker en het wachtwoord die hij verwacht. Deze instellingen worden gedeeld: PlayGuard en de agent lezen hetzelfde bestand (`sd:/config/boreale/link.conf`), dus je stelt ze één keer in.
2. **Voorkeuren › Boréale-agent**: kies **Installeren**. PlayShelf draagt een kopie van de agent mee, zet hem op de SD-kaart, start hem en controleert of hij antwoordt; als de nieuwe niet antwoordt, wordt de vorige teruggezet. **Starten met de console** houdt hem draaiend na een herstart.
3. Voeg in Home Assistant de Boréale-integratie toe: die vindt de console zelf op de broker.

Hetzelfde scherm biedt later **Bijwerken** aan als PlayShelf een nieuwere agent meedraagt, **Nu stoppen** of **Nu starten**, en **Verwijderen**. Stoppen of bijwerken laat de agent de broker netjes verlaten, zodat Home Assistant de console offline ziet gaan in plaats van op een time-out te wachten.

## De status van PlayShelf publiceren

*Voorkeuren › De status van PlayShelf publiceren (Boréale-agent)* bepaalt of PlayShelf helemaal met de agent praat. Uit blijft het stil: geen downloads, geen vrije ruimte, geen knop, en zijn entiteiten worden niet beschikbaar. De agent en de andere homebrews blijven ongemoeid.

## Goed om te weten

- Wat de agent en PlayShelf publiceren, gaat alleen naar *jouw* broker.
- Het wachtwoord van de broker wordt als platte tekst bewaard in `link.conf` op de SD-kaart, zoals de instellingen van de andere homebrews. Gebruik een gebruiker die alleen bij de topics van deze console kan, en TLS als de broker het toelaat.
- De agent wordt geïnstalleerd door PlayShelf of door PlayGuard, wie je het eerst gebruikt; beide beheren dezelfde.
