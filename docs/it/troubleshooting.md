<!-- translated from docs/troubleshooting.md, sha256 edf5576b6ee2 -->
# Risoluzione dei problemi

Che cosa fare quando un catalogo non si legge, un server non si trova, un download non riesce o un gioco installato non si avvia, e come inviare un rapporto.

## Il catalogo non si legge

*Impossibile leggere il catalogo*, con il motivo:

- **questa console non è abbinata al server**: abbinala di nuovo, dalla domanda che PlayShelf pone o dal profilo del server. Vedi [Abbinamento](servers.md#abbinamento).
- **rifiutata (la chiave del server non è quella fissata)**: il server è stato reinstallato o ha ricevuto un altro certificato. Dimentica l'abbinamento nel profilo del server e abbina di nuovo, dopo aver confrontato la nuova chiave. Vedi [Certificati](servers.md#certificati).
- **un altro server rispetto a quello che era stato abbinato**: l'indirizzo ora risponde con un altro server; controllalo, oppure abbina di nuovo.
- **il server non parla Lantern**: l'indirizzo non è quello di un server Lantern. Un server di altro tipo ha bisogno di un [bridge](https://github.com/JigSawFr/lantern-bridge).

**Rileggi**, sotto il catalogo, lo legge di nuovo dal server.

## Nessun server trovato sulla rete

*Cerca su questa rete* elenca i server che rispondono a una richiesta di individuazione sulla porta UDP 47115 (i server Lantern lo fanno). Non si trova nulla:

- il server è spento, o su un'altra rete rispetto alla console (un Wi-Fi ospiti, una sottorete diversa);
- un firewall sul computer del server blocca la porta UDP 47115;
- il server non risponde all'individuazione: aggiungilo a mano con *Aggiungi un server* e il suo indirizzo `https://`.

## Un download non riesce

Il pacchetto dice perché, con che cosa fare: vedi [Quando un download si ferma](downloads.md#quando-un-download-si-ferma).

## Un gioco installato non si avvia

- sys-patch o le sigpatch mancano, o sono più vecchie del firmware della console: aggiornali.
- Un aggiornamento o un contenuto aggiuntivo richiede un firmware più recente di quello della console.
- Manca il gioco base: un aggiornamento o un contenuto aggiuntivo da solo non si avvia. La pagina del gioco installa ciò che manca.

## Mancano nomi o icone

Un gioco noto solo dal nome del file prende il suo nome e la sua icona dal database dei titoli: *Preferenze › Database dei titoli › Scarica*, poi **Aggiorna ora** di tanto in tanto. Una fonte che fallisce lo dice sotto *Fonti*, con il motivo. Un'icona ancora mancante viene da Nlib API quando la console è online e *Icone e schede dei giochi da Nlib API* è attivo; un gioco che non conosce viene richiesto di nuovo solo al riavvio di PlayShelf.

## Inviare un rapporto

*Informazioni › Aiuto e diagnostica*:

- **Esporta un rapporto di diagnostica** ne salva uno sulla scheda SD, da allegare a una [segnalazione di bug](https://github.com/JigSawFr/PlayShelf/issues/new). Non contiene mai il numero di serie della console.
- **Invia un rapporto…** lo mette in un gist segreto del tuo account GitHub e mostra il suo link con un codice QR.
- Senza alcuna rete o account, il rapporto può lasciare la console sotto forma di fotografie: in modalità sviluppatore, *Mostra il rapporto di diagnostica*, poi **R** lo mostra come codici QR (quattro per pagina, con l'inizio del log tralasciato se sarebbero troppi). Fotografa ogni codice, in qualsiasi ordine, ed esegui `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (richiede `pip install zxing-cpp pillow zstandard`) per ricomporre il rapporto; allega alla segnalazione di bug il file che scrive.

Un crash viene salvato come file di crash, che l'avvio successivo segnala e propone di inviare.

Torna al [README](../../README.md).
