# Estado do OpenDeck

Atualizado em 4 de dezembro de 2026.

## Funcionalidade

- A Source FFGL abre PDF e PPTX locais. Ao selecionar outro caminho, a sessão anterior é encerrada e o arquivo novo inicia automaticamente.
- PDF abre na primeira página. Native/Fit/Fill, zoom e navegação vertical com Previous/Next estão implementados; a navegação de páginas e rolagem foram exercitadas no Arena. A conferência visual de legibilidade em diferentes proporções ainda precisa de uma rodada dedicada.
- O slider experimental **Page Seek** foi implementado para saltar entre páginas do PDF e slides do PPTX. A atualização do controle e o comportamento no Arena ainda precisam de validação manual.
- PPTX é reproduzido pelo PowerPoint desktop com animações, vídeo e áudio. O operador confirmou reprodução no Arena mesmo sem foco e confirmou som, vídeo e animação.
- A arte fornecida `OpenDeck_ Palco Neon de Apresentações.png` está embutida no output vazio e na miniatura estática FFGL; falta validar visualmente esta build no Arena.
- Há um relato pendente de uma janela do PowerPoint aparecer e minimizar ao abrir um arquivo PPTX específico. O comportamento ainda não foi validado novamente com esse arquivo após as últimas mudanças.

## Miniatura

Após uma troca de arquivo, a Source espera o primeiro quadro e tenta uma atualização da miniatura do clip selecionado pela REST API local do Arena na porta 8080. Isso não atualiza a miniatura a cada slide ou página.

Os testes locais cobrem a chamada HTTP e o controle de uma atualização por arquivo. Ainda falta validar a atualização com o Webserver do Arena ativo e confirmar o uso manual do comando nativo **Update Thumbnail** quando a API estiver desligada. Sem API, a reprodução continua normalmente, mas a atualização automática não acontece.

## Build e distribuição

- **scripts/test.cmd**: testes do gate de atualização e cliente HTTP contra servidor local; passou em Windows x64.
- **scripts/build-source.cmd**: compilou a DLL e o helper em Windows x64. O linker emitiu LNK4098, mas terminou com sucesso.
- **scripts/package-release.ps1**: gera o ZIP de instalação com os oito arquivos necessários, incluindo a licença OpenDeck e as licenças das dependências.
- **.github/workflows/ci.yml**: testa e compila em pushes para main; em tags v*, publica o ZIP em uma GitHub Release após o build.

O projeto adotou PolyForm Noncommercial 1.0.0 para o código OpenDeck; o instalador leva esse arquivo junto com as licenças das dependências. Uso comercial não está concedido.

Consulte [a matriz de validação](TEST_MATRIX.md) e [as instruções de instalação](INSTALL.md).
