# OpenDeck para Windows x64

## Requisitos

- Resolume Arena com suporte a plugins FFGL.
- Windows x64 e Visual C++ Runtime compatível.
- Microsoft PowerPoint desktop para arquivos PPTX. PDFs usam o renderizador do Windows.

## Instalar

1. Feche o Arena.
2. Extraia o conteúdo de OpenDeck-*-win-x64.zip para uma pasta própria dentro da pasta de plugins FFGL configurada no Arena.
3. Abra o Arena e adicione **OpenDeck** a um clip.
4. No parâmetro **File**, selecione um PDF ou PPTX. A Source abre o arquivo automaticamente.

## Miniatura do clip

O OpenDeck tenta atualizar a miniatura do clip selecionado depois de receber o primeiro quadro após uma troca de arquivo. Para isso, envia POST /api/v1/composition/clips/selected/thumbnail/update à REST API local do Arena. O Webserver/REST API deve estar ativo; **REST API Port** define a porta (padrão 8080). O parâmetro 0 desabilita a tentativa. Mantenha selecionado no Arena o clip que contém a Source. A miniatura não é atualizada a cada slide ou página.

Essa atualização automática é opcional e não afeta PDF, PPTX, animações, vídeo ou áudio. Se a REST API estiver desligada ou inacessível, use **Update Thumbnail** no próprio Arena para atualizar a miniatura manualmente. O protocolo FFGL usado pelo plugin não oferece um comando para acionar esse botão do host; a miniatura embutida do FFGL representa o plugin, não o conteúdo dinâmico de cada clip.

Consulte a documentação da [configuração do Webserver](https://resolume.com/support/en/restapi), a [referência da API do Arena](https://resolume.com/docs/restapi/) e a definição de [miniaturas embutidas no SDK FFGL](https://github.com/resolume/ffgl/blob/5b6e07840277df9ec35a228b9eb067636316350f/source/lib/ffgl/FFGLThumbnailInfo.h).

## Compilar e validar

Com MSVC v143 e Windows SDK instalados, rode **scripts/test.cmd**, **scripts/build-source.cmd** e **scripts/package-release.ps1** com a versão desejada.

O ZIP aparece em out\release. O GitHub Actions executa testes, build e empacotamento em Windows x64. Pushes para main deixam um artefato temporário na execução do workflow. Push de uma tag no formato v* cria uma GitHub Release e anexa o ZIP.

## Licença

OpenDeck usa PolyForm Noncommercial 1.0.0. O uso, modificação e redistribuição só são concedidos para fins não comerciais; uso comercial requer autorização separada do titular. O arquivo LICENSE.txt está incluído no ZIP. Os avisos de licença de FFGL, GLEW e Spout também acompanham o pacote.
