# OpenDeck

OpenDeck é uma Source FFGL para Resolume Arena que abre arquivos PDF e PPTX locais dentro de um clip. PDF é renderizado pelo Windows; PPTX usa o PowerPoint desktop instalado.

## Uso

1. Adicione **OpenDeck** a um clip.
2. No parâmetro **File**, selecione um PDF ou PPTX. A reprodução começa quando o primeiro quadro estiver pronto.
3. Use os controles da Source para navegar e ajustar a imagem.

Sem arquivo ou enquanto o primeiro quadro não chega, o OpenDeck mostra sua arte de espera. A mesma imagem fica embutida como miniatura FFGL estática da Source; a miniatura armazenada no clip continua dependendo do comando de atualização do Arena ou da API local.

- **Page - / Page +**: PDF rola a página quando ela excede a altura visível e troca de página no limite. PPTX volta ou avança uma etapa da apresentação.
- **Page / Slide** e **Go**: saltam para uma página ou slide pelo número, começando em 1.
- **Page Seek**: slider no início dos controles para percorrer as páginas do PDF ou slides do PPTX. A leitura exibe o número inteiro da página/slide atual, começando em 1; ao mudar a página do PDF, a rolagem volta ao topo.
- **Play / Stop**: inicia ou encerra a sessão.
- **Size Mode**: Native, Fit (padrão) ou Fill. **Zoom** varia de 1× a 4×.
- O áudio do PowerPoint sai pelo dispositivo padrão do Windows; não passa pelo mixer do Arena.

## Miniatura do clip

Depois de trocar o arquivo e receber seu primeiro quadro, o OpenDeck tenta atualizar a miniatura do clip selecionado usando a REST API local do Arena na porta 8080. A chamada ocorre uma vez por troca de arquivo. Para essa atualização automática, o Webserver/REST API precisa estar ativo e o clip do OpenDeck selecionado.

Essa integração é opcional para a reprodução. Se a API estiver desligada ou a porta for diferente, a miniatura não será atualizada automaticamente. Use o comando **Update Thumbnail** do Arena. O FFGL oferece uma miniatura estática do plugin, mas não uma chamada para acionar esse comando do host. Veja [instalação e detalhes da miniatura](docs/INSTALL.md).

## Build e CI

Com MSVC v143 e Windows SDK, execute **scripts/test.cmd** e **scripts/build-source.cmd**. Para criar o ZIP e o instalador Windows, execute **scripts/package-release.ps1** com uma versão. O instalador gerado em **out/release** localiza instalações existentes do OpenDeck e substitui seus arquivos; na primeira instalação, usa a pasta padrão de efeitos extras do Resolume. O workflow [OpenDeck CI](.github/workflows/ci.yml) testa e compila em pushes para **main**. Esses pushes geram artefatos temporários; enviar uma tag **v0.1.0** publica o ZIP e o instalador em **Releases**.

## Licença

O código do OpenDeck é disponibilizado sob a [PolyForm Noncommercial License 1.0.0](LICENSE). Ela permite uso, alteração e distribuição para fins não comerciais; uso comercial exige autorização/licença separada. As dependências mantêm suas próprias licenças, incluídas no pacote. Este projeto tem código-fonte público, mas a licença não concede uso comercial.
