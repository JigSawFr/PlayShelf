<!-- translated from docs/downloads.md, sha256 e2ae5d28e773 -->
# Download

La pagina di un gioco nel *Catalogo* aggiunge i suoi pacchetti ai **Download**: il suo gioco base, i suoi aggiornamenti e i suoi contenuti aggiuntivi, ciascuno un pacchetto. Vengono installati uno dopo l'altro. Ogni pacchetto viene installato man mano che arriva, letto dal server per intervalli firmati (le richieste `Range` del client Lantern): nulla viene scritto prima sulla scheda SD, quindi non occupa spazio oltre alla sua installazione. Un pacchetto scaricato in anticipo (vedi sotto) viene letto dal suo file sulla scheda SD, che il client ha verificato rispetto alla dimensione e allo SHA-256 del server mentre veniva scritto, e che viene eliminato una volta installato il pacchetto.

## La coda

Ogni gioco mostra i suoi pacchetti, con il loro avanzamento, la loro velocità e il tempo rimasto; i **Download** della barra laterale mostrano quanti ne restano e a che punto sono, da qualsiasi scheda.

- Ⓐ su un gioco o su un pacchetto: **Pausa** o **Riprendi**, **Riprova**, oppure **Rimuovi** (ciò che ha già installato viene eliminato).
- Le azioni della coda stessa: **Metti tutto in pausa**, **Riprendi tutto**, **Rimuovi gli installati**.
- Un pacchetto già presente sulla console non viene installato di nuovo.

La coda è conservata sulla scheda SD (`sd:/config/playshelf/queue.json`). Un download interrotto (PlayShelf chiuso, console spenta) viene messo in pausa al successivo avvio, e la sua installazione prosegue da dove si era fermata una volta ripreso.

## Quando un download si ferma

Una connessione persa o un server che per ora non può rispondere: PlayShelf riprova da solo tre volte, da dove si era fermato, poi il pacchetto dice perché non è riuscito e che cosa fare:

| Dice | Che cosa fare |
|---|---|
| connessione persa, server non disponibile | **Riprova** quando il server è tornato. Un server con due indirizzi: **Usa l'altro indirizzo del server**. |
| accesso negato | Il nome utente o la password: **Modifica il server**. |
| non più sul server | Il pacchetto è stato rinominato o spostato: **Cercalo nel catalogo** lo ritrova. |
| chiave del server non attendibile | Il server mostra un'altra chiave: dimentica la vecchia nel suo profilo, poi fidati di nuovo. Vedi [Certificati](servers.md#certificati). |
| spazio libero insufficiente | Libera dello spazio sulla scheda SD, poi **Riprova**. |
| pacchetto danneggiato | Un contenuto del pacchetto non è come dovrebbe: il file sul server potrebbe essere danneggiato. |

Un contenuto non firmato da Nintendo ferma il suo pacchetto: potrebbe essere stato modificato o danneggiato. **Installa comunque** prosegue, a tuo rischio.

## Impostazioni

Sotto la coda, e in [`config.json`](../config.md):

- **Evita la modalità riposo durante i download**: la console non va in sospensione da sola mentre i download sono in corso (attivo in modo predefinito).
- **Condividi gli homebrew con la rete** (disattivato in modo predefinito): vedi [Server › Homebrew](servers.md#homebrew).
- **Connessioni per download**, da 1 a 8 (4 in modo predefinito): quante richieste fa contemporaneamente *Installa da un URL* (*Informazioni › Aiuto e diagnostica*), ciascuna per un blocco di 4 MB del pacchetto. I pacchetti di un server della libreria sono scaricati con una sola connessione, ripresa da dove si era fermata.
- **Scarica in anticipo**: mentre un pacchetto si installa, il successivo o i due successivi vengono scaricati sulla scheda SD, quando c'è spazio per loro e per la loro installazione; la loro installazione parte poi dal file. Ognuno occupa il doppio della sua dimensione sulla scheda SD finché non è installato (disattivato in modo predefinito).

## Prima della prima installazione

I giochi installati in questo modo hanno bisogno di sys-patch o delle sigpatch per avviarsi. Quando PlayShelf non ne trova nessuno sulla console, lo dice prima di installare e chiede se proseguire.

Torna al [README](../../README.md).
