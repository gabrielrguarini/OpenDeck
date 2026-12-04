# OpenDeck

## Usar o menu do clip no Arena

Na aba **Sources**, coloque **OpenDeck** em um clip vazio. Abra o painel do clip e escolha **File → Open…**. O mesmo seletor aceita PDF e PPTX locais. **Size Mode** oferece **Native**, **Fit** e **Fill**; **Fit** é o padrão. **Zoom** vai de 1× a 4×.

- **PDF** abre na primeira página e mantém a proporção da página no modo Fit, sem cortar ou esticar o texto. Em **Fill** ou com zoom quando a página ultrapassa o quadro vertical, **Next** rola para baixo e **Previous** para cima, em passos com sobreposição; nas bordas, os botões trocam de página. O renderizador de PDF do Windows funciona sem iniciar o Office.
- **PPTX** inicia ao escolher o arquivo sempre pelo slide 1; ao trocar o arquivo, a sessão anterior recebe tempo para fechar antes da nova começar. Um indicador aparece enquanto o PowerPoint prepara o primeiro quadro. Se o primeiro slide tiver animação por clique, a primeira etapa começa automaticamente para evitar uma tela vazia. **Next** e **Previous** avançam ou voltam as etapas seguintes. No último slide, **Next** para sem encerrar o PowerPoint. Se não houver outra sessão do PowerPoint aberta, o Arena inicia a sessão oculta e sem botão na barra de tarefas. Uma sessão que já estava aberta permanece intacta; feche-a para testar a abertura oculta. O cursor não é incluído na imagem capturada. O som sai pelo dispositivo de áudio do Windows. Use **Stop** ao sair do clip para encerrar a sessão e o áudio.
- **Page / Slide** recebe o número da página ou slide a partir de 1. Pressione **Go** para saltar.

Para compilar em Windows x64, execute `scripts\build-source.cmd`. Para instalação de teste, copie `PresentationSource.dll`, `spout-source-v3.exe`, `probe-powerpoint.ps1` e os três arquivos de licença de `out/source` para uma subpasta própria na pasta de plugins FFGL configurada no Arena. Reabra o Arena após salvar a composição. Os lançadores abaixo servem para os ensaios independentes.

Experimento Windows x64 para o Resolume Arena. O primeiro ensaio usa a Source Gradients do SDK oficial e um executável independente que captura a janela de apresentação do PowerPoint.

## Reproduzir a etapa 0

### Escolher um PPTX e navegar

Abra **Abrir PowerPoint no Arena.cmd** para escolher o arquivo ou arraste um PPTX local sobre esse lançador no Explorer. Feche a apresentação no PowerPoint antes de iniciar. No Arena, arraste **Presentation Source Test** de Sources para um clip. Na janela de comando, digite o número do slide e pressione Enter para saltar. Enter sozinho avança uma etapa, P retorna uma etapa e Q encerra. Este protótipo aceita mídia incorporada e verifica vínculos externos antes da abertura.

O PowerPoint executa o slideshow em janela e o lançador solicita posicionamento fora da área visível após a abertura. Ainda é possível ver a janela brevemente. O seletor e a navegação deste ensaio ficam no lançador externo.

### Ver os slides de teste no Arena por Spout

Abra o Arena e dê duplo clique em **Testar no Arena.cmd**. Em **Sources**, procure **Presentation Source Test** na seção Spout, arraste para um clip vazio e ative o clip. O título aparece primeiro. O emissor aguarda enquanto você conecta o clip. Quando o título aparecer, pressione Enter na janela do teste e volte ao Arena para acompanhar os efeitos e o vídeo. Mantenha o Arena em primeiro plano e observe se a imagem continua mudando e se o som para no último slide. O áudio sai pelo PowerPoint. O emissor termina junto com o ensaio. Execute o mesmo arquivo para repetir.

O ensaio usa o PPTX sintético criado pelo script. O seletor de documentos dentro do clip pertence à integração FFGL posterior. Para recompilar o emissor, execute `scripts\build-spout.cmd` na raiz. O script verifica a revisão do Spout2 e usa o MSVC x64 e o Windows SDK instalados.

### Compilar Gradients e capturar amostras locais

Use o Developer PowerShell x64 do Visual Studio com MSVC v143 e Windows SDK 10.0.22621 ou posterior. Execute na raiz do repositório.

```powershell
.\scripts\build-gradient.ps1
New-Item -Force -ItemType Directory out
cl /nologo /EHsc /std:c++17 engine/capture-probe.cpp /Foout/capture-probe.obj /Feout/capture-probe.exe /link windowsapp.lib d3d11.lib user32.lib
ffmpeg -n -f lavfi -i testsrc2=size=640x360:rate=30 -f lavfi -i sine=frequency=440 -t 8 -c:v libx264 -pix_fmt yuv420p -c:a aac out/movimento.mp4
powershell -STA -File scripts/probe-powerpoint.ps1 out/movimento.mp4
```

FFmpeg serve apenas para gerar a mídia sintética do ensaio. Também é possível fornecer um MP4 H.264/AAC próprio. O script cria uma apresentação nova com três avanços por clique, dois efeitos temporizados e um slide de vídeo. Execute em sessão de teste de desktop, pois o slideshow pode assumir o foco e o som sai pelo dispositivo padrão do Windows.

O diretório de cada execução em `out/probe-*` contém a apresentação, amostras PPM, sequência de slides e índices de clique, horário e janela em primeiro plano. Confira visualmente as imagens antes e depois de cada avanço e durante o vídeo. A contagem de amostras inclui imagens repetidas. A amostragem diagnóstica de 4 Hz e a cópia para CPU servem para inspeção de conteúdo.

Para testar Gradients, use uma pasta de plugins de teste configurada nas preferências do Arena e carregue a DLL de `out/gradient`. Registre a versão, o nome exibido em Sources e o resultado de adicionar e duplicar clips.
