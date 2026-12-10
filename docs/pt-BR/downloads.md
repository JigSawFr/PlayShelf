<!-- translated from docs/downloads.md, sha256 1874ac2b9451 -->
# Downloads

A página de um jogo no *Catálogo* adiciona os pacotes dele aos **Downloads**: o jogo base, as atualizações e os conteúdos adicionais, cada um um pacote. Eles são instalados um depois do outro. Cada pacote é instalado à medida que chega, lido do servidor por intervalos assinados (as requisições `Range` do cliente Lantern): nada é gravado antes no cartão SD, então ele não ocupa espaço além da própria instalação. Um pacote baixado antecipadamente (veja abaixo) é lido do arquivo dele no cartão SD, que o cliente conferiu com o tamanho e o SHA-256 do servidor ao gravá-lo, e que é excluído quando o pacote termina de ser instalado.

## A fila

Cada jogo mostra os pacotes dele, com o progresso, a velocidade e o tempo restante; os **Downloads** da barra lateral mostram quantos faltam e em que ponto estão, de qualquer aba.

- Ⓐ em um jogo ou um pacote: **Pausar** ou **Retomar**, **Tentar de novo**, ou **Remover** (o que ele já instalou é excluído).
- As ações da própria fila: **Pausar tudo**, **Retomar tudo**, **Remover instalados**.
- Um pacote que já está no console não é instalado de novo.

A fila é guardada no cartão SD (`sd:/config/playshelf/queue.json`). Um download interrompido (PlayShelf fechado, console desligado) fica pausado na próxima inicialização, e a instalação dele continua de onde parou quando é retomada.

## Quando um download para

Uma conexão perdida ou um servidor que não consegue responder por enquanto: o PlayShelf tenta de novo sozinho três vezes, de onde parou; depois o pacote diz por que falhou e o que fazer:

| Diz | O que fazer |
|---|---|
| conexão perdida, servidor indisponível | **Tentar de novo** quando o servidor voltar. Um servidor com dois endereços: **Usar o outro endereço do servidor**. |
| acesso recusado | O nome de usuário ou a senha: **Editar o servidor**. |
| não está mais no servidor | O pacote foi renomeado ou movido: **Procurar no catálogo** o encontra de novo. |
| chave do servidor não aceita | O servidor mostra outra chave: esqueça a antiga no perfil dele e depois aceite-a de novo. Veja [Certificados](servers.md#certificados). |
| espaço livre insuficiente | Libere espaço no cartão SD e depois **Tentar de novo**. |
| pacote danificado | Um conteúdo do pacote não é o que deveria ser: o arquivo no servidor pode estar danificado. |

Um conteúdo que não é assinado pela Nintendo faz o pacote parar: ele pode ter sido alterado ou danificado. **Instalar mesmo assim** continua, por sua conta e risco.

## Pacotes NUP

Um servidor pode oferecer um jogo como pacote **NUP**, o formato que os launchers do Switch 2 leem. O PlayShelf nunca o instala: ele **baixa o pacote para a pasta `/Games/` do cartão SD**, e o launcher que você instalou (N Launcher, NX2 BreRun…) o executa.

- Ative **I have a launcher for NUP packages** em *Preferências › Downloads*. Até lá, um NUP aparece no Catálogo como *Needs a launcher* e nada é baixado. Um jogo que o servidor oferece como NUP e como pacote instalável aparece uma só vez, como instalável.
- O arquivo é escrito como `/Games/<jogo> [<id>][v<versão>].nup.part` e só é renomeado depois que seu SHA-256 confere com o do servidor: um download interrompido não deixa nada que um launcher tome por um jogo completo e continua de onde parou.
- Um cartão FAT32 não aceita arquivos de 4 GiB ou mais: com **Split large NUP packages in parts** ativado (padrão), um pacote maior é escrito em partes `….nup.001`, `….nup.002`… que os launchers leem juntas. O console não diz qual sistema de arquivos o cartão tem: desative para um cartão exFAT e obter um único arquivo.
- Uma versão mais recente do mesmo jogo só substitui os arquivos antigos depois de estar completa e verificada. **Remove from Games** (na página do jogo) apaga os arquivos, nunca os saves do launcher.
- A lista do que foi depositado é `sd:/config/playshelf/placed.json`. Nada é instalado: o jogo não está na lista do console.

## Configurações

Sob a fila, e em [`config.json`](config.md):

- **Não suspender durante os downloads**: o console não entra em repouso sozinho enquanto há downloads em andamento (ativado por padrão).
- **Partilhar homebrews com a rede** (desativado por padrão): veja [Servidores › Homebrew](servers.md#homebrew).
- **Conexões por download**, de 1 a 8 (4 por padrão): quantas requisições *Instalar a partir de uma URL* (*Sobre › Ajuda e diagnóstico*) faz ao mesmo tempo, cada uma para um pedaço de 4 MB do pacote. Os pacotes de um servidor de biblioteca são baixados por uma conexão, retomada de onde parou.
- **Baixar antecipadamente**: enquanto um pacote é instalado, o próximo ou os dois próximos são baixados para o cartão SD, quando ele tem espaço para eles e para a instalação deles; a instalação deles começa então a partir do arquivo. Cada um ocupa o dobro do seu tamanho no cartão SD até ser instalado (desativado por padrão).
- **I have a launcher for NUP packages** (desativado por padrão) e **Split large NUP packages in parts** (ativado por padrão): veja *Pacotes NUP* acima.

## Antes da primeira instalação

Os jogos instalados assim precisam de sys-patch ou sigpatches para iniciar. Quando o PlayShelf não encontra nenhum dos dois no console, ele avisa antes de instalar e pergunta se deve continuar.

Volte ao [README](../../README.md).
