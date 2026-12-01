<!-- translated from docs/troubleshooting.md, sha256 edf5576b6ee2 -->
# Solução de problemas

O que fazer quando um catálogo não pode ser lido, um servidor não é encontrado, um download falha ou um jogo instalado não inicia, e como enviar um relatório.

## O catálogo não pode ser lido

*Não foi possível ler o catálogo*, com o motivo:

- **este console não está pareado com o servidor**: pareie de novo, pela pergunta que o PlayShelf faz ou pelo perfil do servidor. Veja [Pareamento](servers.md#pareamento).
- **recusado (a chave do servidor não é a fixada)**: o servidor foi reinstalado ou recebeu outro certificado. Esqueça o pareamento no perfil do servidor e pareie de novo, depois de comparar a nova chave. Veja [Certificados](servers.md#certificados).
- **outro servidor que não o que foi pareado**: o endereço agora responde com outro servidor; confira-o, ou pareie de novo.
- **o servidor não fala Lantern**: o endereço não é o de um servidor Lantern. Um servidor de outro tipo precisa de uma [ponte](https://github.com/JigSawFr/lantern-bridge).

**Ler de novo**, sob o catálogo, lê-o do servidor mais uma vez.

## Nenhum servidor encontrado na rede

*Procurar nesta rede* lista os servidores que respondem a uma requisição de descoberta na porta UDP 47115 (os servidores Lantern respondem). Nada encontrado:

- o servidor está desligado, ou em outra rede que não a do console (um Wi-Fi de visitantes, uma sub-rede diferente);
- um firewall no computador do servidor bloqueia a porta UDP 47115;
- o servidor não responde à descoberta: adicione-o à mão com *Adicionar um servidor* e o endereço `https://` dele.

## Um download falha

O pacote diz por quê, com o que fazer: veja [Quando um download para](downloads.md#quando-um-download-para).

## Um jogo instalado não inicia

- sys-patch ou sigpatches estão faltando, ou são mais antigos que o firmware do console: atualize-os.
- Uma atualização ou um conteúdo adicional exige um firmware mais novo que o do console.
- O jogo base está faltando: uma atualização ou um conteúdo adicional sozinho não inicia. A página do jogo instala o que falta.

## Faltam nomes ou ícones

Um jogo conhecido só pelo nome do arquivo recebe o nome e o ícone do banco de dados de títulos: *Preferências › Banco de dados de títulos › Baixar*, depois **Atualizar agora** de vez em quando. Uma fonte que falha diz isso sob *Fontes*, com o motivo. Um ícone que ainda falta vem da Nlib API quando o console está online e *Ícones e páginas de jogo pela Nlib API* está ativado; um jogo que ela não conhece só é pedido de novo quando o PlayShelf reinicia.

## Enviar um relatório

*Sobre › Ajuda e diagnóstico*:

- **Exportar relatório de diagnóstico** salva um no cartão SD, para anexar a um [relatório de bug](https://github.com/JigSawFr/PlayShelf/issues/new). Ele nunca contém o número de série do console.
- **Enviar um relatório…** o coloca em um gist secreto da sua conta do GitHub e mostra o link dele com um QR code.
- Sem rede nem conta alguma, o relatório pode sair do console como fotografias: no modo de desenvolvedor, *Mostrar o relatório de diagnóstico*, depois **R** o mostra como QR codes (quatro por página, o início do log deixado de fora se fossem muitos). Fotografe cada código, em qualquer ordem, e execute `python3 tools/decode_report.py photo1.jpg photo2.jpg …` (precisa de `pip install zxing-cpp pillow zstandard`) para reconstituir o relatório; anexe ao relatório de bug o arquivo que ele grava.

Uma falha é salva como um arquivo de falha, que a próxima inicialização anuncia e oferece enviar.

Volte ao [README](../../README.md).
