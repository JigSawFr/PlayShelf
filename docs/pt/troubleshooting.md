<!-- translated from docs/troubleshooting.md, sha256 edf5576b6ee2 -->
# Resolução de problemas

O que fazer quando não é possível ler um catálogo, um servidor não é encontrado, uma transferência falha ou um jogo instalado não arranca, e como enviar um relatório.

## Não é possível ler o catálogo

*Não foi possível ler o catálogo*, com o motivo:

- **esta consola não está emparelhada com o servidor**: emparelhe-a de novo, a partir da pergunta que o PlayShelf faz ou do perfil do servidor. Veja [Emparelhamento](servers.md#emparelhamento).
- **recusado (a chave do servidor não é a que foi fixada)**: o servidor foi reinstalado ou recebeu outro certificado. Esqueça o emparelhamento no perfil do servidor e emparelhe de novo, depois de comparar a nova chave. Veja [Certificados](servers.md#certificados).
- **outro servidor que não o que foi emparelhado**: o endereço responde agora com outro servidor; verifique-o, ou emparelhe de novo.
- **o servidor não fala Lantern**: o endereço não é o de um servidor Lantern. Um servidor de outro tipo precisa de uma [ponte](https://github.com/JigSawFr/lantern-bridge).

**Voltar a ler**, sob o catálogo, lê-o de novo a partir do servidor.

## Nenhum servidor encontrado na rede

*Procurar nesta rede* lista os servidores que respondem a um pedido de descoberta na porta UDP 47115 (os servidores Lantern respondem). Nada encontrado:

- o servidor está desligado, ou noutra rede que não a da consola (um Wi-Fi de convidados, uma sub-rede diferente);
- uma firewall no computador do servidor bloqueia a porta UDP 47115;
- o servidor não responde à descoberta: adicione-o à mão com *Adicionar um servidor* e o seu endereço `https://`.

## Uma transferência falha

O pacote diz porquê, com o que fazer: veja [Quando uma transferência para](downloads.md#quando-uma-transferência-para).

## Um jogo instalado não arranca

- O sys-patch ou os sigpatches estão em falta, ou são mais antigos do que o firmware da consola: atualize-os.
- Uma atualização ou um conteúdo adicional precisa de um firmware mais recente do que o da consola.
- Falta o jogo base: uma atualização ou um conteúdo adicional sozinho não arranca. A página do jogo instala o que falta.

## Faltam nomes ou ícones

Um jogo conhecido apenas pelo nome do ficheiro recebe o seu nome e o seu ícone da base de dados de títulos: *Preferências › Base de dados de títulos › Transferir* e, de vez em quando, **Atualizar agora**. Uma fonte que falha di-lo sob *Fontes*, com o motivo. Um ícone que continua a faltar vem da Nlib API quando a consola está online e *Ícones e páginas de jogo a partir da Nlib API* está ativado; um jogo que ela não conhece só é pedido de novo quando o PlayShelf reinicia.

## Enviar um relatório

*Sobre › Ajuda e diagnóstico*:

- **Exportar relatório de diagnóstico** guarda um no cartão SD, para anexar a um [relatório de erro](https://github.com/JigSawFr/PlayShelf/issues/new). Nunca contém o número de série da consola.
- **Enviar um relatório…** coloca-o num gist secreto da sua conta GitHub e mostra a sua ligação com um código QR.
- Sem nenhuma rede nem conta, o relatório pode sair da consola como fotografias: no modo de programador, *Mostrar o relatório de diagnóstico* e depois **R** mostra-o como códigos QR (quatro por página, com o início do registo deixado de fora se fossem demasiados). Fotografe cada código, por qualquer ordem, e execute `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (precisa de `pip install zxing-cpp pillow zstandard`) para reconstituir o relatório; anexe o ficheiro que ele escreve ao relatório de erro.

Uma falha é guardada como um ficheiro de falha, que o arranque seguinte indica e propõe enviar.

Voltar ao [README](../../README.md).
