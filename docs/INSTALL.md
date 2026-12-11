# OpenDeck para Windows x64

## Requisitos

- Resolume Arena com suporte a plugins FFGL.
- Windows x64 e Visual C++ Runtime compatível.
- Microsoft PowerPoint desktop para arquivos PPTX. PDFs usam o renderizador do Windows.

## Instalar

1. Feche o Arena se estiver aberto.
2. Execute **OpenDeck-*-Setup.exe**. O instalador substitui as instalações existentes encontradas e, na primeira instalação, usa `Documentos\Resolume Arena\Extra Effects\OpenDeck`.
3. Se o plugin estiver em uma pasta FFGL personalizada, use **Escolher outra pasta** no instalador. O Windows pode solicitar permissão de administrador para pastas protegidas.
4. Abra o Arena e adicione **OpenDeck** a um clip.
5. No parâmetro **File**, selecione um PDF ou PPTX. A Source abre o arquivo automaticamente.

O ZIP continua disponível para instalação manual: extraia seu conteúdo para uma pasta própria dentro de uma pasta FFGL configurada no Arena.

## Miniatura do clip

O OpenDeck tenta atualizar a miniatura do clip selecionado depois de receber o primeiro quadro após uma troca de arquivo. Para isso, envia POST /api/v1/composition/clips/selected/thumbnail/update à REST API local do Arena na porta 8080. O Webserver/REST API deve estar ativo. Mantenha selecionado no Arena o clip que contém a Source. A miniatura não é atualizada a cada slide ou página.

Essa atualização automática é opcional e não afeta PDF, PPTX, animações, vídeo ou áudio. Se a REST API estiver desligada ou inacessível, use **Update Thumbnail** no próprio Arena para atualizar a miniatura manualmente. O protocolo FFGL usado pelo plugin não oferece um comando para acionar esse botão do host; a miniatura embutida do FFGL representa o plugin, não o conteúdo dinâmico de cada clip.

Consulte a documentação da [configuração do Webserver](https://resolume.com/support/en/restapi), a [referência da API do Arena](https://resolume.com/docs/restapi/) e a definição de [miniaturas embutidas no SDK FFGL](https://github.com/resolume/ffgl/blob/5b6e07840277df9ec35a228b9eb067636316350f/source/lib/ffgl/FFGLThumbnailInfo.h).

## Compilar e validar

Com MSVC v143 e Windows SDK instalados, rode **scripts/test.cmd**, **scripts/build-source.cmd** e **scripts/package-release.ps1** com a versão desejada. O pacote em `out\release` inclui o ZIP e `OpenDeck-<versão>-Setup.exe`; `scripts/build-installer.ps1` também permite gerar somente o instalador.

O ZIP e o instalador aparecem em out\release. O GitHub Actions executa testes, build e empacotamento em Windows x64. Pushes para main deixam os artefatos temporários na execução do workflow. Push de uma tag no formato v* cria uma GitHub Release e anexa ambos.

## Licença

OpenDeck usa PolyForm Noncommercial 1.0.0. O uso, modificação e redistribuição só são concedidos para fins não comerciais; uso comercial requer autorização separada do titular. O arquivo LICENSE.txt está incluído no ZIP. Os avisos de licença de FFGL, GLEW e Spout também acompanham o pacote.
