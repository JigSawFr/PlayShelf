<!-- translated from docs/servers.md, sha256 55d7c49b8798 -->
# Servidores de biblioteca

O PlayShelf instala a partir de um servidor de biblioteca que você mesmo mantém, em um computador ou um NAS, e que fale [Lantern](https://lantern.boreale.dev): ele lê o catálogo do servidor e depois baixa os pacotes dele, cada um conferido com o tamanho e o SHA-256 que o servidor anunciou. Até 16 servidores podem ser guardados, cada um com o seu endereço.

Lantern é o único protocolo que o PlayShelf fala. Um servidor que fale outro (AeroFoil, Ownfoil, um índice JSON, o do Tinfoil) precisa de uma ponte que o sirva como Lantern: [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

O PlayShelf não envia nenhum identificador do console a um servidor.

## Adicionar um servidor

**Adicionar um servidor**, em *Início* e no *Catálogo* enquanto não há nenhum servidor, depois pelo botão **Servidor** do *Catálogo*:

- **Nome**: como o Catálogo o mostra.
- **Nesta rede** e **Pela internet**: os endereços `https://` do servidor, pelo menos um. Só `https://`: o catálogo e os pacotes precisam chegar por uma conexão verificada.
- **Endereço usado**: **Automático** usa o endereço da rede quando o servidor responde ali, senão o da internet; ou sempre um dos dois.
- **Pareamento**: se este console está pareado com o servidor. **Salvar** pareia de uma vez um servidor novo.

**Procurar nesta rede** envia uma requisição de descoberta pela rede do console (porta UDP 47115) e lista os servidores Lantern que respondem, para adicionar um com o endereço já preenchido.

## Pareamento

Um servidor deixa um console entrar depois que uma pessoa concorda do lado do servidor:

1. O PlayShelf pede um código ao servidor e o mostra, com um QR code.
2. Na página do servidor (o endereço mostrado), digite o código, ou escaneie o QR code com um celular, e entre lá para deixar este console entrar.
3. O PlayShelf é avisado e guarda o que o servidor lhe deu: um token, ligado a uma chave que este console criou só para este servidor. Cada requisição é assinada com essa chave, então uma cópia só do token não abre nada.

O token e a chave ficam em `sd:/config/playshelf/lantern.json`, selados para este console (criptografados e autenticados com chaves derivadas das do próprio console): uma cópia do cartão SD não abre nada em outro lugar. *Esquecer o pareamento*, no perfil do servidor, ou excluir o servidor, os apaga; a lista de dispositivos do próprio servidor cabe a você arrumar do lado dele.

## O que um servidor oferece

O catálogo são as seções do servidor e os jogos dele, com os tamanhos e as versões, e a mensagem do dia. Quando o servidor guarda fichas de títulos, o PlayShelf pede as dos 300 primeiros jogos: a editora, a data, os gêneros e o ícone deles completam o que a Nlib API não sabe (um jogo para o qual ela não tem página, ou sem rede), e o ícone aparece em *Downloads*. Um servidor oferece mais ou menos que isso, e o PlayShelf mostra o que ele oferece. Depois que o catálogo é lido, o botão **Servidor** dele no *Catálogo* ganha até três linhas a mais, e a ficha de um jogo até duas (no *Catálogo*, e na *Biblioteca* para um jogo daquele servidor):

- **Cheats**: os cheats do servidor, por jogo e build. **Instalar** grava o arquivo de uma build onde o Atmosphère o procura, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Instalar todas as builds** grava todas, e o Atmosphère carrega a que corresponde à versão do jogo. Os códigos de uma build podem ser mostrados, e um arquivo removido.
- **Save backups**: os saves de um usuário (escolhido primeiro quando o console tem vários) e as cópias deles no servidor. **Fazer agora uma cópia deste save** envia o save do jogo, com uma nota para distingui-lo; **Restaurar neste console** substitui o save por uma cópia. O save substituído é guardado antes no cartão SD, em `sd:/config/playshelf/saves/<title id>/`, e recolocado se algo der errado. Um jogo precisa ter sido jogado uma vez no console para ter um save onde restaurar.
- **Requests**: os jogos que você pediu ao servidor e como cada um está; **Pedir um jogo** encontra um pelo nome nos bancos de dados de títulos, ou pelo title id.

O que uma pessoa pode fazer depende dos escopos que o servidor deu a este console quando ele foi pareado.

## Homebrew

O *Catálogo* lista os homebrews que um servidor oferece para o console (SPEC § 8) quando o botão *Mostrar* dele diz *Homebrew*: o nome, a versão e o autor, e se o console o tem ou uma atualização. A *Biblioteca* mostra, com o mesmo botão, os homebrews que o console tem, e *Início* ganha um bloco com quantos têm uma atualização (também contados no selo de Início). **Instalar** busca o pacote inteiro, confere o tamanho e o SHA-256 com o que o servidor anunciou e o grava onde o perfil do Switch indica: um único `.nro` em `sd:/switch/<id>/<id>.nro`, um overlay em `sd:/switch/.overlays/`, um arquivo compactado extraído na própria pasta. Cada arquivo de um arquivo compactado é conferido com o manifesto do pacote antes de qualquer um ser movido para o lugar. Um pacote que grava fora das próprias pastas (em `sd:/atmosphere/`, por exemplo) mostra cada caminho antes e só é instalado se você concordar. Uma **atualização** de um arquivo único reaproveita o que a cópia que já está no cartão SD contém: quando o pacote oferece um índice de blocos (SPEC § 22), só os blocos que diferem são baixados, cada um conferido, e o arquivo inteiro é conferido no fim (um servidor sem índice, ou um índice que não bate, entrega o arquivo inteiro como antes). Quando o servidor oferece peers (SPEC § 19), o console pergunta primeiro, no máximo uma vez por minuto, aos outros consoles pareados da rede se algum já tem o pacote: o que um peer entrega é conferido bloco a bloco e como um todo, como qualquer download, com uma autorização que nomeia só este arquivo e nada das credenciais do servidor, e um peer que não o tem ou falha é deixado de lado (veja abaixo o caminho inverso). Quando a instalação termina, a mensagem diz de onde o pacote veio: o peer que o entregou, ou quão pouco dele uma atualização precisou baixar. Uma **atualização** também remove os arquivos que a nova versão não traz mais; **Remover** exclui o que o homebrew gravou e as pastas que ele deixou vazias. Um **port** (um motor reconstruído para rodar um jogo, SPEC § 8.6) precisa de arquivos da sua própria cópia do jogo: o menu do port tem **Verificar os dados do jogo**, que procura cada arquivo exigido onde a entrada indica (em `sd:/switch/<port>/`, por exemplo), o lê e diz quais faltam, cada um com onde encontrá-lo na sua cópia, ou se um arquivo só foi encontrado e não verificado. Nada do jogo é baixado em momento algum. Uma entrada cuja pasta de dados fica fora dos lugares que o perfil do Switch permite para ports não é listada. O que está instalado fica em `sd:/config/playshelf/homebrew.json`. Com *Downloads › Partilhar homebrews com a rede* ativado (ele fica desativado até você ativá-lo), este console também entrega os arquivos de homebrew que instalou inteiros a partir de um servidor aos outros consoles pareados da mesma rede privada (SPEC § 19.4): ele responde às buscas deles por peers e só entrega um arquivo a uma requisição que traga uma autorização de curta duração do servidor que ela nomeia, para aquele arquivo apenas, e só a endereços da sua própria rede, um download por vez. Ele nunca entrega um save, uma chave, um jogo nem uma configuração. O que ele guarda está listado em `sd:/config/playshelf/peers.json`.

## Downloads

Um pacote é instalado à medida que chega: o instalador pede ao servidor os intervalos de que precisa, cada um uma requisição assinada do cliente do SDK, então a instalação continua enquanto o pacote é baixado e não ocupa espaço além dele mesmo. O conteúdo é conferido pelo instalador à medida que o lê; o SHA-256 do arquivo inteiro só é conferido para um pacote baixado antecipadamente, que o cliente grava no cartão SD (um download interrompido retoma de onde parou, com o arquivo conferido de novo antes) e que é instalado a partir desse arquivo quando está inteiro.

## Certificados

Toda conexão é HTTPS com o certificado verificado; nenhuma configuração desativa a verificação.

- Um servidor com um certificado de uma autoridade conhecida (Let's Encrypt, por exemplo) é aceito como está.
- Um servidor **na sua rede** com um certificado próprio: o pareamento mostra a impressão digital da chave dele, ao lado do código. Compare-a com a que o servidor mostra; depois de pareado, o servidor só é aceito com essa chave (fixada).
- Reinstalado, ou com um certificado novo, o servidor mostra outra chave: o PlayShelf a recusa. Esqueça o pareamento no perfil do servidor e pareie de novo, depois de comparar a nova chave.

## Onde os servidores ficam guardados

`sd:/config/playshelf/servers.json`: o nome, os endereços e o `uid` de cada servidor. As credenciais dele ficam em `lantern.json`, por esse `uid`.

Volte ao [README](../../README.md).
