<!-- translated from docs/servers.md, sha256 55d7c49b8798 -->
# Server della libreria

PlayShelf installa da un server della libreria che gestisci tu, su un computer o un NAS, e che parla [Lantern](https://lantern.boreale.dev): legge il catalogo del server, poi ne scarica i pacchetti, ciascuno verificato rispetto alla dimensione e allo SHA-256 che il server ha annunciato. Si possono conservare fino a 16 server, ciascuno con il proprio indirizzo.

Lantern è l'unico protocollo che PlayShelf parla. Un server che ne parla un altro (AeroFoil, Ownfoil, un indice JSON, quello di Tinfoil) ha bisogno di un bridge che lo serva come Lantern: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

PlayShelf non invia a un server alcun identificativo della console.

## Aggiungere un server

**Aggiungi un server**, in *Home* e nel *Catalogo* finché non c'è alcun server, poi dalla pillola **Server** del *Catalogo*:

- **Nome**: come lo mostra il Catalogo.
- **Su questa rete** e **Via Internet**: gli indirizzi `https://` del server, almeno uno. Solo `https://`: il catalogo e i pacchetti devono arrivare tramite una connessione verificata.
- **Indirizzo usato**: **Automatico** usa l'indirizzo di rete quando il server risponde lì, altrimenti quello Internet; oppure sempre uno dei due.
- **Abbinamento**: se questa console è abbinata al server. **Salva** abbina subito un nuovo server.

**Cerca su questa rete** invia una richiesta di individuazione sulla rete della console (porta UDP 47115) ed elenca i server Lantern che rispondono, per aggiungerne uno con l'indirizzo già compilato.

## Abbinamento

Un server fa entrare una console una volta che una persona ha dato il suo consenso dal lato del server:

1. PlayShelf chiede un codice al server e lo mostra, con un codice QR.
2. Nella pagina del server (l'indirizzo mostrato), inserisci il codice, oppure inquadra il codice QR con un telefono, e accedi lì per far entrare questa console.
3. PlayShelf viene informato e conserva ciò che il server gli ha dato: un token, legato a una chiave che questa console ha creato solo per questo server. Ogni richiesta è firmata con quella chiave, quindi una copia del solo token non apre nulla.

Il token e la chiave sono conservati in `sd:/config/playshelf/lantern.json`, sigillati per questa console (cifrati e autenticati con chiavi derivate da quelle della console stessa): una copia della scheda SD non apre nulla altrove. *Dimentica l'abbinamento*, nel profilo del server, o l'eliminazione del server, li cancella; la lista dei dispositivi del server stesso spetta a te riordinarla dal suo lato.

## Cosa offre un server

Il catalogo è fatto dalle sezioni del server e dai suoi giochi, con le loro dimensioni e versioni, e dal suo messaggio del giorno. Quando il server conserva schede dei titoli, PlayShelf chiede quelle dei primi 300 giochi: il loro editore, la data, i generi e l'icona completano ciò che Nlib API non conosce (un gioco di cui non ha una pagina, o l'assenza di rete), e l'icona compare in *Download*. Un server offre più o meno di questo, e PlayShelf mostra ciò che offre. Una volta letto il suo catalogo, la sua pillola **Server** nel *Catalogo* ha fino a tre righe in più, e la pagina di un gioco fino a due (nel *Catalogo*, e nella *Libreria* per un gioco di quel server):

- **Cheats**: i cheat del server, per gioco e per build. **Install** scrive il file di una build dove Atmosphère lo cerca, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Installa tutte le build** le scrive tutte, e Atmosphère carica quella che corrisponde alla versione del gioco. I codici di una build si possono mostrare, e un file si può rimuovere.
- **Save backups**: i salvataggi di un utente (scelto prima quando la console ne ha diversi) e le copie che ne ha il server. **Copia ora questo salvataggio** invia il salvataggio del gioco, con una nota per riconoscerlo; **Rimetti su questa console** sostituisce il salvataggio con una copia. Il salvataggio sostituito viene prima conservato sulla scheda SD, in `sd:/config/playshelf/saves/<title id>/`, e rimesso a posto se qualcosa va storto. Un gioco deve essere stato giocato almeno una volta sulla console perché ci sia un salvataggio in cui metterne uno.
- **Requests**: i giochi che hai richiesto al server e a che punto è ciascuno; **Richiedi un gioco** ne trova uno dal nome nei database dei titoli, o dal suo title id.

Ciò che una persona può fare dipende dagli ambiti (scope) che il server ha dato a questa console quando si è abbinata.

## Homebrew

Il *Catalogo* elenca gli homebrew che un server offre per la console (SPEC § 8) quando la sua pillola *Mostra* dice *Homebrew*: il nome, la versione e l'autore, e se la console lo ha o ha un aggiornamento. La *Libreria* mostra, con la stessa pillola, gli homebrew che la console ha, e *Home* ottiene un riquadro con quanti hanno un aggiornamento (contati anche nel badge di Home). **Installa** scarica il pacchetto per intero, ne verifica la dimensione e lo SHA-256 rispetto a ciò che il server ha annunciato, poi lo scrive dove dice il profilo Switch: un singolo `.nro` in `sd:/switch/<id>/<id>.nro`, un overlay in `sd:/switch/.overlays/`, un archivio estratto nella sua cartella. Ogni file di un archivio è verificato rispetto al manifest del pacchetto prima che uno qualsiasi venga spostato a posto. Un pacchetto che scrive fuori dalle proprie cartelle (sotto `sd:/atmosphere/`, per esempio) mostra prima ogni percorso e si installa solo se sei d'accordo. Un **aggiornamento** di un singolo file riutilizza ciò che la copia sulla scheda SD contiene già: quando il pacchetto offre un indice dei blocchi (SPEC § 22), vengono scaricati solo i blocchi che differiscono, ciascuno verificato, e il file intero è verificato alla fine (un server senza indice, o un indice che non corrisponde, dà il file intero come prima). Quando il server offre dei peer (SPEC § 19), la console chiede prima, al massimo una volta al minuto, alle altre console abbinate della rete se una ha già il pacchetto: ciò che un peer dà è verificato blocco per blocco e per intero come qualsiasi download, con un'autorizzazione che nomina questo solo file e nulla delle credenziali del server, e un peer che non lo ha o che fallisce viene saltato (vedi sotto per il verso opposto). Quando l'installazione è finita, il messaggio dice da dove è venuto il pacchetto: il peer che lo ha dato, o quanto poco un aggiornamento ha dovuto scaricare. Un **aggiornamento** rimuove anche i file che la nuova versione non include più; **Rimuovi** elimina ciò che l'homebrew ha scritto e le cartelle che ha lasciato vuote. Un **port** (un motore ricostruito per far girare un gioco, SPEC § 8.6) richiede file della tua copia del gioco: il menu del port ha **Verifica i dati del gioco**, che cerca ogni file richiesto dove la voce indica (sotto `sd:/switch/<port>/`, per esempio), lo legge e dice quali mancano, ciascuno con dove trovarlo nella tua copia, oppure se un file è stato solo trovato e non verificato. Del gioco non viene mai scaricato nulla. Una voce la cui cartella dei dati si trova fuori dai posti che il profilo Switch consente per i port non è elencata. Ciò che è installato è conservato in `sd:/config/playshelf/homebrew.json`. Con *Download › Condividi gli homebrew con la rete* attivo (è disattivato finché non lo attivi), questa console dà anche i file degli homebrew che ha installato interi da un server alle altre console abbinate della stessa rete privata (SPEC § 19.4): risponde alle loro ricerche di peer, e serve un file solo a una richiesta che porta un'autorizzazione di breve durata del server che nomina, per quel solo file, e solo a indirizzi della tua rete, un download alla volta. Non serve mai un salvataggio, una chiave, un gioco o un'impostazione. Ciò che tiene è elencato in `sd:/config/playshelf/peers.json`.

## Download

Un pacchetto viene installato man mano che arriva: l'installer chiede al server gli intervalli (range) di cui ha bisogno, ciascuno una richiesta firmata del client dell'SDK, quindi l'installazione prosegue mentre il pacchetto si scarica e non occupa spazio oltre a sé stessa. I contenuti sono verificati dall'installer mentre li legge; lo SHA-256 del file intero è verificato solo per un pacchetto scaricato in anticipo, che il client scrive sulla scheda SD (un download interrotto riprende da dove si era fermato, con il file prima sottoposto di nuovo a hash) e che viene installato da quel file una volta completo.

## Certificati

Ogni connessione è HTTPS con il certificato verificato; nessuna impostazione disattiva il controllo.

- Un server con un certificato di un'autorità nota (Let's Encrypt, per esempio) è considerato attendibile così com'è.
- Un server **sulla tua rete** con un certificato proprio: l'abbinamento mostra l'impronta della sua chiave, accanto al codice. Confrontala con quella che mostra il server; una volta abbinato, il server è considerato attendibile con quella sola chiave (fissata).
- Se reinstallato, o se riceve un nuovo certificato, il server mostra un'altra chiave: PlayShelf la rifiuta. Dimentica l'abbinamento nel profilo del server e abbina di nuovo, dopo aver confrontato la nuova chiave.

## Dove sono conservati i server

`sd:/config/playshelf/servers.json`: il nome di ogni server, i suoi indirizzi e il suo `uid`. Le sue credenziali sono in `lantern.json`, per quell'`uid`.

Torna al [README](../../README.md).
