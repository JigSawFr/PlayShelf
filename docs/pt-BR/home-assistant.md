<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant e o agente Boréale

O PlayShelf pode dizer ao [Home Assistant](https://www.home-assistant.io/) o que está fazendo: os downloads restantes, o que está em andamento, o espaço livre do cartão SD. Ele faz isso pelo **agente Boréale**, um pequeno programa que roda em segundo plano no console e mantém uma única conexão com o seu broker MQTT para todos os homebrews Boréale (PlayGuard e PlayShelf hoje). Cada homebrew acrescenta a ele as próprias informações e ordens; o agente publica sozinho as do console.

Você precisa de um broker MQTT (o add-on Mosquitto do Home Assistant serve), da [integração Boréale](https://github.com/boreale-labs/boreale-ha) no Home Assistant e do Atmosphère no console (o agente é um sysmodule).

## O que aparece no Home Assistant

- **Só pelo agente**, sem nenhum homebrew aberto: o hardware, a energia, a rede e o armazenamento do console, se ele está online e quando foi visto pela última vez, e as notificações dos homebrews Boréale.
- **Com o PlayShelf**: *PlayShelf downloads left*, *PlayShelf download progress*, *PlayShelf last installed*, *PlayShelf SD card free space*, *PlayShelf downloading* e *PlayShelf download problem*, e o botão *Pause PlayShelf downloads*. Eles aparecem enquanto o PlayShelf está aberto e ficam indisponíveis quando ele fecha. O botão pausa a fila; para retomar, use o console.
- **Com o PlayGuard**: o controle parental, o tempo de jogo, os jogos e as ordens vindas do Home Assistant, como a documentação dele diz.

## Configurar pelo PlayShelf

1. **Preferências › Conexão com o Home Assistant**: ative *Conectar ao broker* e informe o endereço e a porta do broker, *Conexão segura (TLS)* se ele usar uma, e o usuário e a senha que ele espera. Essas configurações são compartilhadas: o PlayGuard e o agente leem o mesmo arquivo (`sd:/config/boreale/link.conf`), então você as define uma vez só.
2. **Preferências › Agente Boréale**: escolha **Instalar**. O PlayShelf traz uma cópia do agente, a coloca no cartão SD, a inicia e confere se ela responde; se a nova não responde, a anterior é recolocada. **Iniciar com o console** o mantém em execução depois de uma reinicialização.
3. No Home Assistant, adicione a integração Boréale: ela encontra o console no broker sozinha.

A mesma tela depois oferece **Atualizar** quando o PlayShelf traz um agente mais novo, **Parar agora** ou **Iniciar agora**, e **Remover**. Parar ou atualizar faz o agente sair do broker de forma limpa, então o Home Assistant vê o console ficar offline em vez de esperar um tempo limite.

## Publicar o estado do PlayShelf

*Preferências › Publicar o estado do PlayShelf (agente Boréale)* decide se o PlayShelf fala com o agente. Desativado, ele fica em silêncio: sem downloads, sem espaço livre, sem botão, e as entidades dele ficam indisponíveis. O agente e os outros homebrews não são afetados.

## Bom saber

- O que o agente e o PlayShelf publicam vai só para o *seu* broker.
- A senha do broker fica em `link.conf` no cartão SD em texto simples, como as configurações dos outros homebrews. Use um usuário que só alcance os tópicos deste console e TLS quando o broker permitir.
- O agente é instalado pelo PlayShelf ou pelo PlayGuard, o que você usar primeiro; os dois gerenciam o mesmo.
