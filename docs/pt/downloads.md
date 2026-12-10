<!-- translated from docs/downloads.md, sha256 1874ac2b9451 -->
# Transferências

A página de um jogo no *Catálogo* acrescenta os seus pacotes às **Transferências**: o seu jogo base, as suas atualizações e os seus conteúdos adicionais, cada um um pacote. São instalados um a seguir ao outro. Cada pacote é instalado à medida que chega, lido do servidor por intervalos assinados (os pedidos `Range` do cliente Lantern): nada é escrito primeiro no cartão SD, por isso não ocupa espaço além da sua instalação. Um pacote obtido antecipadamente (veja abaixo) é lido a partir do seu ficheiro no cartão SD, que o cliente verificou em função do tamanho e do SHA-256 do servidor ao escrevê-lo, e que é eliminado depois de o pacote ser instalado.

## A fila

Cada jogo mostra os seus pacotes, com o seu progresso, a sua velocidade e o tempo que falta; as **Transferências** da barra lateral mostram quantos faltam e em que ponto estão, a partir de qualquer separador.

- Ⓐ num jogo ou num pacote: **Pausar** ou **Retomar**, **Tentar novamente**, ou **Remover** (o que foi instalado até ali é eliminado).
- As ações da própria fila: **Pausar tudo**, **Retomar tudo**, **Remover instalados**.
- Um pacote que a consola já tem não é instalado de novo.

A fila é guardada no cartão SD (`sd:/config/playshelf/queue.json`). Uma transferência interrompida (PlayShelf fechado, consola desligada) fica em pausa no arranque seguinte, e a sua instalação continua de onde parou quando é retomada.

## Quando uma transferência para

Uma ligação perdida ou um servidor que não consegue responder por agora: o PlayShelf tenta de novo sozinho três vezes, a partir de onde parou, e depois o pacote diz porque falhou e o que fazer:

| Diz | O que fazer |
|---|---|
| ligação perdida, servidor indisponível | **Tentar novamente** quando o servidor voltar. Um servidor com dois endereços: **Usar o outro endereço do servidor**. |
| acesso recusado | O nome de utilizador ou a palavra-passe: **Editar o servidor**. |
| já não está no servidor | O pacote foi renomeado ou movido: **Procurá-lo no catálogo** volta a encontrá-lo. |
| chave do servidor não aceite | O servidor mostra outra chave: esqueça a antiga no seu perfil e depois volte a aceitá-lo. Veja [Certificados](servers.md#certificados). |
| espaço livre insuficiente | Liberte espaço no cartão SD e depois **Tentar novamente**. |
| pacote danificado | Um conteúdo do pacote não é o que devia ser: o ficheiro no servidor pode estar danificado. |

Um conteúdo que não está assinado pela Nintendo pára o seu pacote: pode ter sido alterado ou danificado. **Instalar mesmo assim** continua, por sua conta e risco.

## Pacotes NUP

Um servidor pode oferecer um jogo como pacote **NUP**, o formato que os launchers da Switch 2 leem. O PlayShelf nunca o instala: **descarrega-o para a pasta `/Games/` do cartão SD**, e o launcher que instalou (N Launcher, NX2 BreRun…) executa-o.

- Ative **I have a launcher for NUP packages** em *Preferências › Transferências*. Até lá, um NUP aparece no Catálogo como *Needs a launcher* e nada é descarregado. Um jogo que o servidor oferece como NUP e como pacote instalável aparece uma só vez, como instalável.
- O ficheiro é escrito como `/Games/<jogo> [<id>][v<versão>].nup.part` e só é renomeado depois de o seu SHA-256 coincidir com o do servidor: uma transferência interrompida não deixa nada que um launcher tome por um jogo completo e continua de onde parou.
- Um cartão FAT32 não aceita ficheiros de 4 GiB ou mais: com **Split large NUP packages in parts** ativo (predefinição), um pacote maior é escrito em partes `….nup.001`, `….nup.002`… que os launchers leem em conjunto. A consola não diz que sistema de ficheiros o cartão tem: desative para um cartão exFAT e obter um só ficheiro.
- Uma versão mais recente do mesmo jogo só substitui os ficheiros antigos depois de estar completa e verificada. **Remove from Games** (na página do jogo) apaga os ficheiros, nunca os jogos guardados do launcher.
- A lista do que foi depositado é `sd:/config/playshelf/placed.json`. Nada é instalado: o jogo não está na lista da consola.

## Definições

Sob a fila, e em [`config.json`](config.md):

- **Evitar o modo de descanso durante as transferências**: a consola não entra em suspensão sozinha enquanto as transferências decorrem (ativado por predefinição).
- **Partilhar homebrews com a rede** (desativado por predefinição): veja [Servidores › Homebrew](servers.md#homebrew).
- **Ligações por transferência**, de 1 a 8 (4 por predefinição): quantos pedidos *Instalar a partir de um URL* (*Sobre › Ajuda e diagnóstico*) faz ao mesmo tempo, cada um para um bloco de 4 MB do pacote. Os pacotes de um servidor de biblioteca são obtidos por uma só ligação, retomada onde parou.
- **Transferir antecipadamente**: enquanto um pacote é instalado, o seguinte ou os dois seguintes são obtidos para o cartão SD, quando este tem espaço para eles e para a sua instalação; a sua instalação começa então a partir do ficheiro. Cada um ocupa o dobro do seu tamanho no cartão SD até ser instalado (desativado por predefinição).
- **I have a launcher for NUP packages** (desativado por predefinição) e **Split large NUP packages in parts** (ativado por predefinição): veja *Pacotes NUP* acima.

## Antes da primeira instalação

Os jogos instalados desta forma precisam do sys-patch ou de sigpatches para arrancar. Quando o PlayShelf não encontra nenhum dos dois na consola, di-lo antes de instalar e pergunta se deve continuar.

Voltar ao [README](../../README.md).
