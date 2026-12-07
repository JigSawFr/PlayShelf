<!-- translated from docs/home-assistant.md, sha256 27be09dda2a3 -->
# Home Assistant e o agente Boréale

O PlayShelf pode dizer ao [Home Assistant](https://www.home-assistant.io/) o que está a fazer: as transferências que faltam, a que está em curso, o espaço livre do cartão SD. Fá-lo através do **agente Boréale**, um pequeno programa que corre em segundo plano na consola e mantém uma só ligação ao seu broker MQTT para todos os homebrews Boréale (PlayGuard e PlayShelf, por agora). Cada homebrew acrescenta-lhe as suas próprias informações e ordens; o agente publica por si só as da própria consola.

Precisa de um broker MQTT (a aplicação Mosquitto do Home Assistant serve), da [integração Boréale](https://github.com/boreale-labs/boreale-ha) no Home Assistant e do Atmosphère na consola (o agente é um sysmodule).

## O que aparece no Home Assistant

- **Só do agente**, sem nenhum homebrew aberto: o hardware, a energia, a rede e o armazenamento da consola, se está online e quando foi vista pela última vez, e as notificações dos homebrews Boréale.
- **Com o PlayShelf**: *PlayShelf downloads left*, *PlayShelf download progress*, *PlayShelf last installed*, *PlayShelf SD card free space*, *PlayShelf downloading* e *PlayShelf download problem*, e o botão *Pause PlayShelf downloads*. Aparecem enquanto o PlayShelf está aberto e ficam indisponíveis quando ele fecha. O botão pausa a fila; para retomar, use a consola.
- **Com o PlayGuard**: o controlo parental, o tempo de jogo, os jogos e as ordens do Home Assistant, como diz a sua própria documentação.

## Configurar a partir do PlayShelf

1. **Preferências › Ligação Home Assistant**: ative *Ligar ao broker* e indique o endereço e a porta do broker, *Ligação segura (TLS)* se ele a usar, e o utilizador e a palavra-passe que espera. Estas definições são partilhadas: o PlayGuard e o agente leem o mesmo ficheiro (`sd:/config/boreale/link.conf`), por isso define-as uma só vez.
2. **Preferências › Agente Boréale**: escolha **Instalar**. O PlayShelf traz uma cópia do agente, coloca-a no cartão SD, inicia-a e verifica se responde; se o novo não responder, o anterior é reposto. **Iniciar com a consola** mantém-no a funcionar depois de um reinício.
3. No Home Assistant, adicione a integração Boréale: ela encontra a consola no broker por si só.

O mesmo ecrã propõe mais tarde **Atualizar** quando o PlayShelf traz um agente mais recente, **Parar agora** ou **Iniciar agora**, e **Remover**. Parar ou atualizar faz o agente sair do broker de forma limpa, para que o Home Assistant veja a consola ficar offline em vez de esperar por um tempo limite.

## Publicar o estado do PlayShelf

*Preferências › Publish PlayShelf's state (Boréale agent)* decide se o PlayShelf fala sequer com o agente. Desativado, fica em silêncio: sem transferências, sem espaço livre, sem botão, e as suas entidades ficam indisponíveis. O agente e os outros homebrews não são afetados.

## Bom saber

- O que o agente e o PlayShelf publicam vai só para o *seu* broker.
- A palavra-passe do broker é guardada em `link.conf` no cartão SD em texto simples, como as definições dos outros homebrews. Use um utilizador que só possa aceder aos tópicos desta consola e TLS quando o broker o permitir.
- O agente é instalado pelo PlayShelf ou pelo PlayGuard, aquele que usar primeiro; ambos gerem o mesmo.
