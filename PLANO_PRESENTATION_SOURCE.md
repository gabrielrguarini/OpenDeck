# Presentation Source — Plano de implementação

## 1. Instruções para o agente

Você é responsável por implementar um plugin nativo para Resolume Arena, inspirado na experiência de uso do PDF Source da Ventu, sem copiar código, identidade visual ou mecanismos proprietários. Trabalhe incrementalmente, com código compilável, testes e documentação a cada etapa. O requisito central é reproduzir PowerPoint com animações e vídeos incorporados, e PDF com navegação por páginas, diretamente como uma Source do Arena.

Leia este documento integralmente antes de alterar o repositório. Inspecione o código existente e preserve o trabalho do usuário. Se o repositório estiver vazio, inicialize a estrutura mínima. Não crie frameworks genéricos, servidores web, banco de dados ou abstrações sem necessidade. Não invente APIs do FFGL ou do PowerPoint. Consulte documentação oficial, fixe versões de dependências e registre decisões em `docs/DECISIONS.md`. Mantenha `docs/STATUS.md` com etapas concluídas, evidências, bloqueios e próxima tarefa. Nunca marque uma funcionalidade como validada sem executar o teste correspondente. Quando não houver Windows, Office ou Arena no ambiente do agente, execute os testes possíveis e deixe instruções reproduzíveis para os testes manuais restantes.

## 2. Produto e experiência desejada

Nome provisório: **Presentation Source**. Plataforma inicial: Windows 10/11 x64, Resolume Arena 7 (versão mínima exata a validar), PowerPoint desktop licenciado e instalado para reprodução de PPTX. PDF deve funcionar sem Office.

Fluxo de uso:

1. Abrir a aba Sources do Arena.
2. Arrastar Presentation Source para um clip vazio.
3. Selecionar um arquivo local `.pptx` ou `.pdf` no parâmetro File.
4. Visualizar o conteúdo no preview e ativar o clip normalmente.
5. Navegar e acionar animações pelos parâmetros do clip, inclusive por atalhos MIDI, teclado e OSC quando suportados pelo host.
6. Aplicar efeitos, transformações, máscaras, layers e Advanced Output como em qualquer outra fonte de vídeo.
7. Salvar a composição e reabri-la preservando o vínculo com o arquivo e configurações persistentes.

Não é requisito registrar extensões no importador nativo do Arena: o fluxo via Sources é suficiente. Não depender de OBS, segundo monitor, configuração manual de Spout, navegador ou operação manual de outro aplicativo. Nenhuma janela auxiliar deve interferir na operação, aparecer na saída ou roubar o foco. Uma janela técnica de renderização do PowerPoint, gerenciada automaticamente, é aceitável **somente se** a experiência operacional cumprir esses critérios. A possibilidade de captura com janela completamente invisível não está demonstrada; tratar como risco prioritário, não como promessa.

## 3. Escopo funcional

### Obrigatório para a versão 1

- PDF local: renderização fiel, contagem de páginas, navegação direta, anterior/próxima, proporção original, cache limitado e suporte a páginas de tamanhos diferentes.
- PPTX local: reprodução pelo mecanismo original do PowerPoint; efeitos de entrada/saída/ênfase, animações por clique e temporizadas, transições, vídeos incorporados com reprodução automática ou por avanço quando previstos pelo arquivo, áudio incorporado e navegação direta.
- Comandos separados para avançar uma etapa da apresentação (animação ou slide) e saltar diretamente entre slides. Não confundir número de clique com número de slide.
- Vários clips com arquivos diferentes, estado independente e alternância segura; validar limites de apresentações simultâneas antes de prometer suporte irrestrito.
- Não modificar arquivos originais. Não executar macros nem atualizar vínculos externos automaticamente. Não contornar Protected View ou políticas de segurança do Office.
- Mensagens úteis para arquivo inexistente, formato inválido, PDF protegido, Office ausente, falha de captura e falha do processo auxiliar.
- Operação offline para documentos e mídias locais compatíveis. Áudio de conteúdo inativo não deve continuar tocando.

### Fora da versão 1

macOS, edição de apresentações, importação de Google Slides, arquivos remotos, suporte a macros, apresentação por navegador, motor OOXML próprio, conversão integral para vídeo, sincronização em rede e licenciamento comercial próprio. `.ppt` e `.ppsx` são extensões adicionais a avaliar depois de estabilizar `.pptx`.

Não prometer interações arbitrárias de mouse em objetos, hyperlinks externos, OLE, ActiveX, codecs não instalados ou fidelidade absoluta em qualquer arquivo. Registrar limitações em matriz de compatibilidade. Triggers específicos por clique em objeto devem ser investigados; se não houver interface de interação adequada, documentar explicitamente.

## 4. Arquitetura proposta

```text
Resolume Arena
  └─ PresentationSource.dll (FFGL_SOURCE / FF_SOURCE conforme SDK)
       ├─ parâmetros e estado por instância
       ├─ renderização OpenGL no framebuffer do host
       ├─ PDF backend (PDFium, worker + cache de páginas)
       └─ PowerPoint backend (cliente IPC + receptor de texturas)
            └─ PresentationEngine.exe (processo auxiliar interno)
                 ├─ thread STA + COM + message pump
                 ├─ sessão de apresentação PowerPoint
                 ├─ Windows Graphics Capture / D3D11
                 └─ compartilhamento de textura via Spout2
```

Preferir C++17/20, Visual Studio 2022 ou toolchain compatível com SDK, CMake quando compatível com a build oficial, Windows SDK, FFGL, PDFium e Spout2. O auxiliar também deve ser C++ inicialmente para reduzir runtimes e facilitar interop GPU; C#/.NET é alternativa caso a prova de conceito COM demonstre vantagem concreta. Não misture linguagens sem justificar. Evite FFmpeg inicialmente: o PowerPoint deve reproduzir a mídia usando seu próprio motor. Não reimplemente animações OOXML.

O processo auxiliar separa falhas de automação do processo do Arena; não significa que o operador precise abrir um aplicativo extra. Instâncias de clips devem ter IDs próprios, mas não criar indiscriminadamente processos Office por clip: PowerPoint pode reutilizar a mesma instância COM. Gerenciar ownership das apresentações abertas e jamais encerrar apresentações do usuário ou matar POWERPNT.EXE globalmente.

### 4.1 FFGL

- Partir do exemplo Gradients (Source) do SDK oficial, mantendo convenções do SDK e identificador único de quatro caracteres validado para evitar colisões.
- Usar o tipo de source definido pelo SDK (`FF_SOURCE`), sem entradas de vídeo; verificar `FF_TYPE_FILE`, suporte a extensões e persistência no host alvo.
- Implementar lifecycle real do SDK: inicialização/destruição GL, atualização de parâmetros e renderização (por exemplo InitGL, ProcessOpenGL, DeInitGL; confirmar assinaturas na versão fixada).
- Não criar outra janela de controles. Respeitar o contexto GL e framebuffer fornecidos pelo host; restaurar estados GL alterados; não trocar contexto ou executar COM na thread de renderização.
- Uma instância deve renderizar sua última textura válida sem bloquear por disco, COM ou IPC. Recursos GPU devem ser liberados no contexto correto. Não assumir que o host chama callbacks de ativação/desativação de clip nem que ausência de frames equivale a clip fora do ar.
- Investigar preview, ativação, bypass, cópias e persistência na versão real do Arena. Se não houver sinal de ativação confiável, usar controles explícitos Play/Stop e, se necessário, integração OSC opcional validada, sem vender detecção automática como pronta.

### 4.2 PDF

Inicializar PDFium de forma controlada e serializar acessos que não sejam thread-safe. Abrir em worker, validar páginas e limites de dimensões/memória, renderizar página atual em bitmap BGRA, converter corretamente para textura e transferir upload para a thread GL. Cache LRU limitado (por exemplo 128 MiB configuráveis internamente), priorizando página atual, anterior e seguinte. Invalidar cache ao trocar arquivo, resolução ou parâmetros relevantes. Não rasterizar todo o documento de uma vez. Confirmar orientação, stride, alfa e espaço de cor. Se PDFium integrado causar risco de estabilidade relevante com documentos inválidos, considerar isolamento no auxiliar após medir, sem aumentar complexidade antecipadamente.

### 4.3 PowerPoint

Criar apresentação somente leitura usando COM, em thread STA dedicada com message pump. Identificar o HWND exato da janela SlideShowWindow criada pela sessão, sem localizar por título genérico. Executar SlideShowSettings.Run em uma janela técnica de tela cheia: a captura WGC dinâmica foi observada nessa janela, enquanto ocultar o HWND interrompeu ou congelou a captura. Tornar a janela transparente, sem ativação, interação ou botão próprio na barra de tarefas; não ocultar a janela via ShowWindow. Quando o Arena iniciar o PowerPoint, usar modo de incorporação oculto e encerrar somente o processo iniciado pelo próprio clip. Se já houver uma instância do PowerPoint, preservar suas janelas e documentos. Usar SlideShowView, eventos COM quando disponíveis, e métodos GotoSlide, Next/Previous, GotoClick/GetClickIndex/GetClickCount quando apropriados. Verificar empiricamente a semântica dos métodos em animações: não pressupor que Next sempre avance um único clique. Preservar configuração original do arquivo, incluindo timings, e distinguir comandos de salto de comandos de avanço natural.

Para captura, iniciar Windows Graphics Capture sobre HWND via interop; obter frames D3D11 e copiar somente o conteúdo útil da apresentação para textura de saída. Testar DPI, aspect ratio, redimensionamento e remoção de barras/bordas. Publicar textura com Spout2 usando nomes exclusivos por sessão e receber no plugin GL. Usar sincronização e lifecycle fornecidos pela biblioteca; evitar readback CPU na operação normal. Testar GPU híbrida e mudança de dispositivo; fallback CPU apenas se medido e documentado. Não supor que WGC, janela minimizada, oculta, fora da tela ou cloaked continuem renderizando: verificar com vídeo e animação em movimento. Não capturar o desktop inteiro como solução final.

Se WGC não cumprir experiência sem interferência visual, avaliar alternativas legítimas de captura de janela e posicionamento, sem injeção, hooks em processos de terceiros ou APIs privadas. Se nenhuma funcionar, registrar bloqueio e pedir decisão do usuário antes de alterar requisito; não substituir por slides estáticos ou vídeo pré-renderizado silenciosamente.

### 4.4 Áudio

Spout transporta textura, não áudio. Na primeira versão, aceitar saída padrão do Windows produzida pelo Office, com esta limitação claramente documentada: volume do layer e crossfade de áudio do Arena não controlam automaticamente o som externo. Provar que vídeo/áudio param ao mudar slide, fechar apresentação, trocar arquivo ou parar sessão; testar troca de clip e preview sem som indesejado. Avaliar controle de reprodução via COM e isolamento de sessões de áudio WASAPI apenas com APIs suportadas. Não alterar volume de todo o sistema nem mutar outros documentos Office. Não expor volume individual se não for efetivamente implementável. Se áudio de múltiplos clips ou preview silencioso não puder ser garantido, bloquear esses modos ou exigir Stop explícito, documentando a restrição; integração ao mixer do Arena fica para investigação separada.

## 5. Interface da Source

| Parâmetro | Tipo esperado | Comportamento |
|---|---|---|
| File | Arquivo | `.pdf` e `.pptx`, caminho Unicode |
| Previous / Next Step | Evento | PDF: página; PPTX: etapa anterior/próxima da apresentação |
| Previous / Next Slide | Evento | Salto de página/slide, ignorando etapas intermediárias quando suportado |
| Page/Slide | Numérico ou opção suportada | Navegação direta, limite real do documento; sem loop de atualização |
| Restart | Evento | Volta ao primeiro slide e restaura estado inicial |
| Play / Stop | Controle suportado | Iniciar/parar sessão conforme backend; não chamar Stop de Pause |
| Fit Mode | Opção | Contain, Cover, Stretch; padrão Contain |
| Resolution | Opção | 1080p padrão, 720p e 2160p a validar |
| Loop | Booleano | Desligado por padrão; respeitar término e navegação original |

Validar tipos de parâmetros, nomes, atualizações e limites do SDK fixado. Se range dinâmico ou campos somente leitura não forem suportados, implementar alternativa simples compatível e documentá-la. Status e slide atual devem aparecer quando o host permitir, sem controles fictícios. Caso contrário, log e placeholder visual durante falhas iniciais. Não adicionar auto-advance personalizado antes de preservar timings nativos; para PDF pode ser melhoria posterior.

Configuração persistida: caminho, resolução, fit e opções estáveis. Estado transitório (sessão, frame, etapa, comandos pendentes) não deve ser serializado como configuração. Reabertura inicia no primeiro slide/página por padrão, sem reprodução automática de áudio antes da ativação ou Play explícito. Testar como parâmetros realmente são restaurados pelo host.

## 6. Comunicação e lifecycle

Named Pipes locais, com acesso restrito ao usuário atual, protocolo versionado simples, mensagens delimitadas e tamanho máximo. JSON é aceitável para comandos pequenos, nunca para transportar frames; não há necessidade de banco. Utilizar IDs de sessão e geração de carregamento para descartar respostas antigas quando o usuário troca rapidamente o arquivo. Comandos: Open, Close, Play, Stop, NextStep, PreviousStep, GotoSlide, Restart, SetOutputSize, GetStatus. Respostas: Ready, Status, Error, Closed. Status contém sessão, geração, estado, slide atual, total, etapa quando disponível, resolução e nome da textura. Timeouts, heartbeat somente se necessário para detectar falhas, reconexão limitada sem loop agressivo. Validar argumentos e não aceitar comandos arbitrários de shell.

Estados mínimos: Empty → Loading → Ready → Playing → Stopped; Error recuperável com novo Open/Retry. Fechar recursos em qualquer estado. No erro de captura, manter último frame válido com diagnóstico fora da saída quando possível; se for arquivo novo, nunca mostrar frame antigo como se fosse dele. Não misturar frames entre sessões. Encerramento do plugin deve cancelar workers, finalizar sessão própria e liberar recursos; usar RAII. Evitar deadlocks e espera indefinida no callback do host. Se a automação Office travar, isolar a falha e permitir reload seguro; não reiniciar Office do usuário indiscriminadamente.

## 7. Estrutura inicial do repositório

```text
/CMakeLists.txt
/CMakePresets.json          # se CMake adotado
/README.md
/docs/DECISIONS.md
/docs/STATUS.md
/docs/TEST_MATRIX.md
/plugin/                    # FFGL + parâmetros + renderer + backends
/engine/                    # PowerPoint COM + captura + saída de textura
/shared/                    # protocolo IPC e tipos realmente compartilhados
/tests/                     # testes unitários e integração
/tests/fixtures/            # documentos próprios ou com licença adequada
/scripts/                   # build, deploy local e empacotamento
/third_party/               # dependências fixadas, quando aplicável
```

Estrutura orientativa: não criar diretórios vazios ou classes especulativas. Preferir interfaces pequenas apenas quando os dois backends realmente precisam do mesmo contrato. Fixar dependências por tag/commit, registrar licenças e fornecer build reproduzível. Não redistribuir Office. Verificar licença de todas as dependências e avisos de terceiros antes de empacotar.

## 8. Etapas de implementação e gates

### Etapa 0 — Descoberta e prova de viabilidade (prioridade máxima)

- Confirmar SDK/host x64, toolchain, suporte a file parameter, eventos e behavior do lifecycle.
- Compilar Source de exemplo e carregar no Arena.
- Em paralelo, criar protótipo independente mínimo que abra PPTX pelo COM, inicie slideshow em janela, navegue sem foco e capture via WGC/D3D11. Publicar textura Spout para a entrada nativa do Arena apenas como teste técnico.
- Usar PPTX de teste com três animações por clique, duas temporizadas, transição Morph (se suportada pela versão Office), vídeo MP4 H.264/AAC com som e vídeo automático. Testar janela atrás do Arena, fora da área visível, minimizada e oculta, registrando resultados reais; medir perda de frames e interferência de foco.
- Validar áudio, navegação por etapa, comportamento de dois documentos e abertura/fechamento sem afetar Office do usuário.
- Entregar logs, instruções, matriz de resultados e decisão de arquitetura. **Gate:** captura real de animação e vídeo em movimento com controle independente de foco, sem segundo monitor nem interação manual. Se não passar, reportar bloqueio do requisito crítico e não declarar arquitetura validada. PDF pode continuar independentemente.

### Etapa 1 — Source mínima

Implementar DLL com cor/textura de teste, parâmetro File e eventos. Testar adição a clip, preview, efeitos, duplicação, persistência e reabertura da composição. Confirmar que parâmetros não disparam comandos acidentalmente ao restaurar composição. **Gate:** DLL Release x64 reconhecida e sem crash em múltiplas instâncias.

### Etapa 2 — PDF MVP

Integrar PDFium, renderização assíncrona, cache, fit e navegação. Criar testes com orientação retrato/paisagem, páginas heterogêneas, caminhos Unicode, arquivo grande, inválido e protegido. **Gate:** PDF funcional no Arena, troca de página sem bloquear renderização, memória limitada e sem Office.

### Etapa 3 — Motor PowerPoint

Transformar PoC aprovado em auxiliar gerenciado pelo plugin, com IPC, sessões, tratamento COM e compartilhamento de textura. Implementar controles de navegação, vídeo e áudio nativos. **Gate:** arquivo é carregado e operado inteiramente pelos parâmetros da Source; animações, transições e vídeo verificados visualmente contra o PowerPoint original. Nenhum Spout Sender é configurado manualmente pelo usuário.

### Etapa 4 — Integração operacional

Testar composição com PDF, PowerPoint e vídeos normais; preview, troca de clips, duplicação, reinício, arquivos removidos e falha do auxiliar. Validar regras de ativação e áudio. Definir quantas sessões simultâneas são suportadas e implementar somente o comportamento comprovado. **Gate:** sem vazamento de áudio após Stop/troca suportada; foco permanece no Arena; composição reabre corretamente; erros não derrubam Arena.

### Etapa 5 — Performance e robustez

Medir baseline do Arena sem plugin e com fonte PDF/PPTX. Testar GPU híbrida, 1080p, 4K, diversos DPIs, uma tela física, várias horas de uso e pressão de memória. Corrigir bugs de recursos GPU, IPC, cache, threads e Office. **Gate:** passar matriz obrigatória, registrar medições e limites, sem crescimento contínuo de memória ou travamentos.

### Etapa 6 — Distribuição

Gerar DLL Release x64, auxiliar, bibliotecas e avisos de licença. Criar script de instalação/desinstalação sem sobrescrever arquivos de terceiros; validar pasta FFGL real configurada no Arena. Documentar instalação, dependências Office, configuração de atalhos, diagnóstico, limitações, atualização e rollback. Testar em máquina Windows limpa com Arena/Office e dependências declaradas. **Gate:** instalação reproduzível e plugin operável por usuário sem ferramentas de desenvolvimento.

## 9. Matriz mínima de aceitação

| ID | Caso | Resultado esperado |
|---|---|---|
| F01 | Carregar Source e escolher PDF/PPTX | Clip exibe conteúdo, sem app operado manualmente |
| F02 | PDF com páginas mistas | Proporção preservada e página correta |
| F03 | PPTX com três etapas por clique | Cada avanço reproduz a etapa esperada, sem saltos |
| F04 | Efeitos simultâneos e temporizados | Ordem e temporização coerentes com original |
| F05 | Morph/transições suportadas pelo Office | Movimento capturado integralmente, sem imagem estática |
| F06 | Vídeo incorporado com áudio | Movimento e som, sem exportação antecipada |
| F07 | Sair de slide com vídeo | Som e vídeo anteriores encerrados |
| F08 | Salto direto e Restart | Slide e estado inicial corretos |
| F09 | Dois clips de documentos diferentes | Estados e texturas isolados; comportamento simultâneo documentado |
| F10 | Preview e alternância de clips | Sem som indevido ou foco roubado nos modos suportados |
| F11 | Reabrir composição | Caminhos/configurações restaurados |
| F12 | Arquivo inválido/ausente, Office ausente | Erro compreensível; Arena continua funcionando |
| F13 | Auxiliar termina inesperadamente | Arena não trava; recuperação ou reload controlado |
| F14 | Monitor único e DPI 125/150% | Saída correta e janela técnica sem interferência |
| F15 | Caminho com acentos/espaços | Abertura correta |
| F16 | Documento com macro/vínculo externo | Nenhuma execução/atualização automática |
| F17 | Efeitos e Advanced Output | Source composta normalmente pelo Arena |
| F18 | Fechar plugin/composição | Recursos próprios liberados, Office do usuário preservado |

### Metas de engenharia (provisórias, medir em hardware real)

- 1080p a 60 fps de saída quando host e GPU suportarem; não confundir taxa de captura de conteúdo com taxa de renderização do host.
- Render callback sem I/O bloqueante; medir p95, baseline e frames perdidos. Meta inicial de overhead p95 inferior a 2 ms para composição da textura, excluindo trabalho do host.
- Página PDF já em cache: meta de resposta visual inferior a 100 ms. Abertura de arquivos grandes é assíncrona, sem congelar interface.
- Teste de estabilidade de pelo menos 4 horas, com 100 trocas de documentos/clips; registrar CPU, GPU, RAM e VRAM antes/depois, falhas e recuperação.
- 4K é meta secundária; não sacrificar estabilidade em 1080p para suportá-la.

## 10. Entregáveis e definição de pronto

Código-fonte original, build reproduzível, DLL e auxiliar quando necessário, dependências e licenças, scripts de instalação, README para usuário, matriz de compatibilidade, resultados de testes e lista explícita de limitações. Não declarar versão 1 concluída se PowerPoint estiver apenas estático, vídeos não forem reproduzidos ou animações por clique não funcionarem. Não prometer controle de áudio pelo mixer do Arena se apenas a saída do Windows estiver implementada. Documentar quais versões do Arena e Office foram realmente testadas.

## 11. Referências para o agente

- SDK FFGL oficial: https://github.com/resolume/ffgl (README, exemplos, FFGL.h, FFGLPluginSDK.h; confirmar versão e licença).
- Fontes no Resolume: https://resolume.com/support/en/6/sources (referência conceitual; consultar manual da versão alvo).
- PDF Source (referência funcional comercial, não código): https://ventu.dev/l/pdf-source
- Referência adicional de produto existente, sem validação independente: https://github.com/directpp/directppt-release — investigar abordagem pública e limitações, sem reutilizar binários proprietários.
- PowerPoint SlideShowView: https://learn.microsoft.com/en-us/office/vba/api/powerpoint.slideshowview
- GotoClick: https://learn.microsoft.com/en-us/office/vba/api/powerpoint.slideshowview.gotoclick
- Next: https://learn.microsoft.com/en-us/office/vba/api/powerpoint.slideshowview.next
- Windows Graphics Capture: https://learn.microsoft.com/en-us/windows/uwp/audio-video-camera/screen-capture
- Spout2: https://github.com/leadedge/Spout2
- PDFium: https://pdfium.googlesource.com/pdfium/

## 12. Primeira tarefa a executar

Comece pela etapa 0, não pela implementação integral. Inspecione ambiente e repositório, fixe a versão inicial do SDK, prepare a build da Source mínima e construa a menor PoC de PowerPoint COM + captura capaz de provar animações por clique e vídeo incorporado em movimento. Entregue comandos para compilar e testar no Windows. Registre resultados observados e pendências em STATUS.md. Somente depois de validar a arquitetura crítica avance para a integração completa. Não trate documentação ou mocks como evidência de funcionamento no Arena.
