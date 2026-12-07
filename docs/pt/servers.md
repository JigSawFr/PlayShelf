<!-- translated from docs/servers.md, sha256 55d7c49b8798 -->
# Servidores de biblioteca

O PlayShelf instala a partir de um servidor de biblioteca que você próprio gere, num computador ou num NAS, e que fale [Lantern](https://lantern.boreale.dev): lê o catálogo do servidor e depois descarrega dele os pacotes, cada um verificado em função do tamanho e do SHA-256 que o servidor anunciou. Podem ser guardados até 16 servidores, cada um com o seu endereço.

O Lantern é o único protocolo que o PlayShelf fala. Um servidor que fale outro (AeroFoil, Ownfoil, um índice JSON, o do Tinfoil) precisa de uma ponte que o sirva como Lantern: o [lantern-bridge](https://github.com/boreale-labs/lantern-bridge).

O PlayShelf não envia a um servidor nenhum identificador da consola.

## Adicionar um servidor

**Adicionar um servidor**, em *Início* e no *Catálogo* enquanto ainda não há servidor, e depois a partir do seletor **Servidor** do *Catálogo*:

- **Nome**: tal como o Catálogo o mostra.
- **Nesta rede** e **Pela Internet**: os endereços `https://` do servidor, pelo menos um. Só `https://`: o catálogo e os pacotes têm de chegar por uma ligação verificada.
- **Endereço usado**: **Automático** usa o endereço da rede quando o servidor responde aí, senão o da Internet; ou sempre um deles.
- **Emparelhamento**: se esta consola está emparelhada com o servidor. **Guardar** emparelha de imediato um servidor novo.

**Procurar nesta rede** envia um pedido de descoberta na rede da consola (porta UDP 47115) e lista os servidores Lantern que respondem, para adicionar um com o endereço já preenchido.

## Emparelhamento

Um servidor deixa entrar uma consola quando uma pessoa deu o seu acordo do lado do servidor:

1. O PlayShelf pede um código ao servidor e mostra-o, com um código QR.
2. Na página do servidor (o endereço indicado), introduza o código, ou leia o código QR com um telemóvel, e inicie sessão aí para deixar entrar esta consola.
3. O PlayShelf é avisado e guarda o que o servidor lhe deu: um token, ligado a uma chave que esta consola criou só para este servidor. Cada pedido é assinado com essa chave, por isso uma cópia do token sozinha não abre nada.

O token e a chave ficam guardados em `sd:/config/playshelf/lantern.json`, selados para esta consola (cifrados e autenticados com chaves derivadas das da própria consola): uma cópia do cartão SD não abre nada noutro lado. *Esquecer o emparelhamento*, no perfil do servidor, ou eliminar o servidor, apaga-os; a lista de dispositivos do próprio servidor é consigo, para arrumar do seu lado.

## O que um servidor oferece

O catálogo são as secções do servidor e os seus jogos, com os seus tamanhos e versões, e a sua mensagem do dia. Quando o servidor guarda fichas de títulos, o PlayShelf pede as dos primeiros 300 jogos: a sua editora, data, géneros e ícone preenchem o que a Nlib API não sabe (um jogo para o qual não tem página, ou sem rede), e o ícone aparece em *Transferências*. Um servidor oferece mais ou menos do que isso, e o PlayShelf mostra o que ele oferece. Depois de lido o seu catálogo, o seu seletor **Servidor** no *Catálogo* tem até mais três linhas, e a ficha de um jogo até mais duas (no *Catálogo*, e na *Biblioteca* para um jogo desse servidor):

- **Cheats**: os cheats do servidor, por jogo e build. **Instalar** escreve o ficheiro de uma build onde o Atmosphère o procura, `sd:/atmosphere/contents/<title id>/cheats/<build id>.txt`; **Instalar todas as builds** escreve-as todas, e o Atmosphère carrega a que corresponde à versão do jogo. Os códigos de uma build podem ser mostrados, e um ficheiro removido.
- **Save backups**: os saves de um utilizador (escolhido primeiro quando a consola tem vários) e as cópias deles no servidor. **Fazer agora uma cópia deste save** envia o save do jogo, com uma nota para o distinguir; **Repor nesta consola** substitui o save por uma cópia. O save que ele substitui é guardado primeiro no cartão SD, em `sd:/config/playshelf/saves/<title id>/`, e reposto se algo correr mal. Um jogo tem de ter sido jogado uma vez na consola para haver um save onde repor uma cópia.
- **Requests**: os jogos que pediu ao servidor e em que ponto está cada um; **Pedir um jogo** encontra um pelo nome nas bases de dados de títulos, ou pelo seu title id.

O que uma pessoa pode fazer depende dos âmbitos que o servidor deu a esta consola ao emparelhar.

## Homebrew

O *Catálogo* lista o homebrew que um servidor oferece para a consola (SPEC § 8) quando o seu seletor *Mostrar* diz *Homebrew*: o seu nome, versão e autor, e se a consola o tem ou tem uma atualização. A *Biblioteca* mostra, com o mesmo seletor, o homebrew que a consola tem, e o *Início* ganha um mosaico com quantos têm uma atualização (também contados no distintivo do Início). **Instalar** obtém o pacote inteiro, verifica o seu tamanho e SHA-256 em função do que o servidor anunciou e depois escreve-o onde o perfil Switch indica: um único `.nro` em `sd:/switch/<id>/<id>.nro`, um overlay em `sd:/switch/.overlays/`, um arquivo descompactado na sua própria pasta. Cada ficheiro de um arquivo é verificado em função do manifesto do pacote antes de qualquer um ser colocado no sítio. Um pacote que escreve fora das suas próprias pastas (em `sd:/atmosphere/`, por exemplo) mostra primeiro cada caminho e só instala se concordar. Uma **atualização** de um único ficheiro reaproveita o que a cópia que já está no cartão SD contém: quando o pacote oferece um índice de blocos (SPEC § 22), só os blocos que diferem são descarregados, cada um verificado, e o ficheiro inteiro é verificado no fim (um servidor sem índice, ou um índice que não corresponde, dá o ficheiro inteiro como antes). Quando o servidor oferece pares (SPEC § 19), a consola pergunta primeiro, no máximo uma vez por minuto, às outras consolas emparelhadas da rede se alguma já tem o pacote: o que um par dá é verificado bloco a bloco e como um todo, como qualquer transferência, com uma autorização que nomeia este único ficheiro e nada das credenciais do servidor, e um par que não o tem ou falha é ignorado (veja abaixo o sentido inverso). Quando a instalação termina, a mensagem diz de onde veio o pacote: o par que o deu, ou quão pouco dele uma atualização teve de descarregar. Uma **atualização** remove também os ficheiros que a nova versão já não traz; **Remover** apaga o que o homebrew escreveu e as pastas que deixou vazias. Uma **porta** (um motor reconstruído para executar um jogo, SPEC § 8.6) precisa de ficheiros da sua própria cópia do jogo: o menu da porta tem **Verificar os dados do jogo**, que procura cada ficheiro necessário onde a entrada indica (em `sd:/switch/<port>/`, por exemplo), lê-o e diz quais faltam, cada um com o sítio onde o encontrar na sua cópia, ou se um ficheiro foi apenas encontrado e não verificado. Nada do jogo é alguma vez descarregado. Uma entrada cuja pasta de dados fica fora dos sítios que o perfil Switch permite para as portas não é listada. O que está instalado é guardado em `sd:/config/playshelf/homebrew.json`. Com *Transferências › Partilhar homebrews com a rede* ativado (está desativado até o ativar), esta consola dá também os ficheiros de homebrew que instalou inteiros a partir de um servidor às outras consolas emparelhadas da mesma rede privada (SPEC § 19.4): responde às suas pesquisas de pares e só serve um ficheiro a um pedido que traga uma autorização de curta duração do servidor que nomeia, para esse único ficheiro, e só a endereços da sua própria rede, uma transferência de cada vez. Nunca serve um save, uma chave, um jogo ou uma definição. O que tem é listado em `sd:/config/playshelf/peers.json`.

## Transferências

Um pacote é instalado à medida que chega: o instalador pede ao servidor os intervalos de que precisa, cada um um pedido assinado do cliente do SDK, por isso a instalação continua enquanto o pacote é descarregado e não ocupa espaço além do seu. Os conteúdos são verificados pelo instalador à medida que os lê; o SHA-256 do ficheiro inteiro só é verificado para um pacote obtido antecipadamente, que o cliente escreve no cartão SD (uma transferência interrompida retoma onde parou, com o ficheiro calculado de novo primeiro) e que é instalado a partir desse ficheiro quando está completo.

## Certificados

Cada ligação é HTTPS com o seu certificado verificado; nenhuma definição desativa a verificação.

- Um servidor com um certificado de uma autoridade conhecida (Let's Encrypt, por exemplo) é de confiança tal como está.
- Um servidor **na sua rede** com um certificado próprio: o emparelhamento mostra a impressão digital da sua chave, junto ao código. Compare-a com a que o servidor mostra; depois de emparelhado, o servidor é de confiança apenas com essa chave (fixada).
- Reinstalado, ou com um novo certificado, o servidor mostra outra chave: o PlayShelf recusa-a. Esqueça o emparelhamento no perfil do servidor e emparelhe de novo, depois de comparar a nova chave.

## Onde ficam guardados os servidores

`sd:/config/playshelf/servers.json`: o nome, os endereços e o `uid` de cada servidor. As suas credenciais estão em `lantern.json`, por esse `uid`.

Voltar ao [README](../../README.md).
