# Estado da implementação

## Presentation Source v3

A build x64 atual compilou em 3 de dezembro de 2026; o pacote instalado em `Documents/Resolume Arena/Extra Effects/Presentation Source v3` ainda é a build anterior. A pasta antiga `Extra Effects/Presentation` também está instalada, causando duas Sources. O Arena está aberto, então a instalação nova e a remoção da pasta antiga aguardam o fechamento do aplicativo. O ID FFGL da v3 é GPs9 e o auxiliar é `spout-source-v3.exe`.

No host FFGL da RTX 4060, o indicador apareceu no primeiro quadro, a primeira etapa por clique começou automaticamente e o primeiro slide ficou visível em ~5,1 s. O vídeo sintético mudou em 17 quadros. O Next extra no último slide registrou `end` sem fechar o slideshow nem abrir pedido de salvamento. Ao remover a Source, o ensaio não deixou PowerPoint nem emissor Spout em execução. Uma sessão aberta foi inspecionada após três avanços: `screenClass` e `PPTFrameClass` tinham alpha 0, `toolwindow=true` e `appwindow=false`. A ativação COM repete por até 15 s após erro RPC transitório. Ainda falta conferir cursor e animações do arquivo real no Arena.

## Build instalada para teste no clip

A Source **Presentation** foi instalada em `Documents/Resolume Arena/Extra Effects/Presentation`. Os seis arquivos instalados foram conferidos por SHA-256 contra a build. Em um host de teste FFGL na RTX 4060, a DLL anunciou sete parâmetros. O PDF de duas páginas passou pela sequência 1 → 2 → 1 e pelo salto direto à página 2. Com a janela do slideshow transparente, o teste final recebeu 11, 10 e 12 imagens distintas nas três animações e 17 no vídeo. A aparência do menu no Arena após reiniciar e a ausência de uma janela perceptível na abertura ainda precisam de confirmação no host real.

Na v3, selecionar um arquivo inicia a sessão automaticamente, o receptor aplica fit ao aspect ratio e o capturador desativa a inclusão do cursor via Windows Graphics Capture. O indicador substitui o quadro escuro enquanto o Office abre. A confirmação visual final do cursor no clip real continua pendente.

## Histórico dos ensaios

O operador confirmou que a reprodução continua quando o PowerPoint perde o foco. No ensaio com seleção de PPTX, o lançador abriu o arquivo somente para leitura, solicitou posicionamento do slideshow fora da área visível e publicou a primeira textura. O log de navegação confirmou os saltos para os slides 2 e 1. A validação visual da janela reposicionada e a integração dos controles no clip permanecem pendentes.

Etapa 0 em andamento. Ambiente Windows com Arena 7.21.3, PowerPoint 16.0.20625.20142 e MSVC v143 14.44.35207. A instalação do componente x64/x86 nas Build Tools 2022 resolveu o MSB8020. Gradients Release x64 e capture-probe.exe compilaram. O linker do exemplo oficial emitiu LNK4098 e LNK4099.

No ensaio local `out/probe-74cfd56a-2e18-46ee-b794-f9d3bff2c2f0`, a captura gerou 55 amostras em 20 segundos. Cada Next avançou um clique (1, 2 e 3) mantendo o slide 1. No slide 2, o Player registrou 3139 ms e depois 7188 ms sem comando Play. O arquivo sintético usa o efeito MediaPlay na sequência principal. No ensaio anterior, apenas PlayOnEntry deixou a posição em zero até o comando explícito. Após encerrar o slideshow, a tentativa de fechar a apresentação oculta produziu aviso de objeto já encerrado.

O BTX 6.3.0 instalado contém a DLL FFGL, scripts e mutool. O render_pptx.ps1 exporta cada slide para um PNG. Isso explica a reprodução estática observada pelo operador. Os fontes C++ da DLL não apareceram no diretório instalado. O BTX serve de referência para seleção de arquivo e navegação.

No teste manual, o operador viu a animação e o vídeo em movimento e ouviu o áudio no PowerPoint. Também confirmou que o Arena abriu e exibiu o gradiente da DLL de exemplo.

O ensaio `out/probe-d163007c-7ffb-42f5-a9ad-455d90feaabd` executou o emissor x64. SpoutDX confirmou o primeiro envio da textura WGC. Os índices de clique foram 1, 2 e 3 e a posição do vídeo avançou de 3159 a 7203 ms. O script terminou com código zero.
O log do Arena identifica a RTX 4060 como renderizador. Um teste D3D11 com textura compartilhada retornou 0x80070057 entre a Intel UHD (adaptador padrão) e a RTX, e S_OK entre dois dispositivos na RTX. Após recompilar, o emissor WGC registrou a RTX e publicou a primeira textura.

No teste manual após a correção da GPU, o operador viu o slide, as animações e o vídeo dentro do clip do Arena e ouviu o som emitido pelo PowerPoint. A recepção da imagem via Spout foi confirmada nessa configuração. A etapa 0 permanece aberta para os ensaios de foco, posição da janela e interrupção do áudio ao sair do slide.
