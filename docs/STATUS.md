# Estado da implementação

Etapa 0 em andamento. Ambiente Windows com Arena 7.21.3, PowerPoint 16.0.20625.20142 e MSVC v143 14.44.35207. A instalação do componente x64/x86 nas Build Tools 2022 resolveu o MSB8020. Gradients Release x64 e capture-probe.exe compilaram. O linker do exemplo oficial emitiu LNK4098 e LNK4099.

No ensaio local `out/probe-74cfd56a-2e18-46ee-b794-f9d3bff2c2f0`, a captura gerou 55 amostras em 20 segundos. Cada Next avançou um clique (1, 2 e 3) mantendo o slide 1. No slide 2, o Player registrou 3139 ms e depois 7188 ms sem comando Play. O arquivo sintético usa o efeito MediaPlay na sequência principal. No ensaio anterior, apenas PlayOnEntry deixou a posição em zero até o comando explícito. Após encerrar o slideshow, a tentativa de fechar a apresentação oculta produziu aviso de objeto já encerrado.

O BTX 6.3.0 instalado contém a DLL FFGL, scripts e mutool. O render_pptx.ps1 exporta cada slide para um PNG. Isso explica a reprodução estática observada pelo operador. Os fontes C++ da DLL não apareceram no diretório instalado. O BTX serve de referência para seleção de arquivo e navegação.

No teste manual, o operador viu a animação e o vídeo em movimento e ouviu o áudio no PowerPoint. Também confirmou que o Arena abriu e exibiu o gradiente da DLL de exemplo.

O próximo ensaio deve publicar a captura por Spout e comparar a imagem recebida com o slideshow, mantendo o Arena em primeiro plano. Ainda é preciso verificar se o áudio cessa ao sair do slide de vídeo. A etapa 0 permanece aberta.
