# Decisões de implementação

## Source e controles

- A Source é identificada como **OpenDeck** e preserva o ID FFGL GPs9 para manter composições existentes.
- O parâmetro **File** aceita PDF e PPTX. PDF é renderizado pelo helper Windows; PPTX usa PowerPoint desktop, automação COM e captura WGC/Spout.
- Os controles implementados são **Page Seek**, **File**, **Page -**, **Page +**, **Play**, **Stop**, **Page / Slide**, **Go**, **Size Mode** (Native, Fit, Fill) e **Zoom** (1× a 4×). A integração REST da miniatura usa a porta 8080 sem um parâmetro na Source.
- **Page Seek** fica antes dos demais parâmetros, usa a faixa normalizada para cobrir exatamente o arquivo e mostra o número inteiro da página/slide atual, começando em 1. O salto direto do PDF também retorna a rolagem ao topo.
- Em PDF, **Page - / Page +** rolam quando a página está cortada verticalmente; na borda, trocam de página. Em PPTX, navegam pelas etapas da apresentação.
- Ao voltar para a página anterior de um PDF em **Fill**, o helper restaura a visualização no fim da página de destino, respeitando a rolagem máxima daquela página.
- O áudio do PPTX é produzido pelo dispositivo padrão do Windows e não é roteado pelo mixer do Arena.
- A arte PNG de espera é incorporada à DLL: ela aparece no output sem quadro e como miniatura estática FFGL da Source. A miniatura específica do clip continua dependendo do comando do Arena ou da integração REST opcional.

## Atualização de miniatura

- Depois do primeiro quadro após cada troca de caminho do arquivo, o plugin envia uma única chamada POST /api/v1/composition/clips/selected/thumbnail/update para 127.0.0.1 na porta 8080. A API atualiza o clip selecionado no Arena; por isso, mantenha selecionado o clip correspondente.
- A chamada depende do Webserver/REST API do Arena. É uma conveniência opcional; a falha da chamada não interfere na reprodução. Sem a API, o operador pode usar o comando **Update Thumbnail** do Arena.
- O SDK FFGL implementa FF_GET_THUMBNAIL para o thumbnail embutido do plugin (CFFGLThumbnailInfo), não para invocar comandos do host sobre uma instância de clip. Não há no protocolo FFGL usado aqui um comando documentado para acionar o botão nativo de atualização.
- A integração REST não atualiza a miniatura a cada avanço de slide ou página. Ela é chamada uma vez após cada troca de caminho do arquivo; selecionar novamente o mesmo caminho não dispara outra chamada.

## Dependências e build

- O helper PDF usa APIs do Windows. O helper PPTX usa PowerPoint desktop via PowerShell STA e captura WGC com Spout2.
- Revisões e licenças das dependências são verificadas por **scripts/build-source.cmd** e incluídas no pacote.
- A CI usa Windows x64, compila os testes e a Source e armazena um ZIP como artefato em pushes para main. Em tags v*, um job com permissão contents:write baixa o ZIP e cria a GitHub Release.

Referências: [Webserver e REST API do Arena](https://resolume.com/support/en/restapi), [API do Arena](https://resolume.com/docs/restapi/), [cabeçalho de thumbnails do SDK FFGL fixado](https://github.com/resolume/ffgl/blob/5b6e07840277df9ec35a228b9eb067636316350f/source/lib/ffgl/FFGLThumbnailInfo.h).
