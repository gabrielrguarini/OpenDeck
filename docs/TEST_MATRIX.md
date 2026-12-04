# Ensaios da etapa 0

| Ensaio | Evidência necessária | Resultado local |
|---|---|---|
| Gradients Release x64 | Build e DLL reconhecida em Sources | Operador confirmou que o gradiente abriu e foi exibido no Arena |
| Presentation, PDF | Abrir e acionar Next, Previous e Go pela interface FFGL; conferir proporção e os modos Native/Fit/Fill | Host de teste confirmou por cor as páginas 1 → 2 → 1 → 2. Fit corrige o mapeamento sem deformar; os três modos e a legibilidade no Arena real ainda precisam de conferência |
| Presentation, PPTX | Selecionar arquivo, verificar abertura automática, animações e vídeo com janela transparente | Host FFGL: indicador no primeiro quadro, primeira etapa automática e slide visível em ~5,1 s. Vídeo em movimento (17 imagens distintas). O Next final registrou `end` sem fechar o slideshow nem pedir cópia. Animações do arquivo real ainda precisam de conferência no Arena |
| Menu e abertura no Arena | Verificar File → Open…, os botões e eventual aparição da janela ao iniciar | A pasta antiga `Presentation` foi removida após fechar o Arena. Os seis arquivos da v3 instalada conferem por SHA-256 e resta uma única Source. Reiniciar o Arena; menu e cursor no clip real pendentes |
| Preview e duplicação | Dois clips e parâmetros independentes | Pendente |
| Avanços e efeitos temporizados | Comparar steps.csv e pixels com o slideshow original | Três cliques registrados no slide 1. Operador viu as animações no clip do Arena. Comparação detalhada da temporização pendente |
| Vídeo e áudio | Movimento, tom audível e silêncio após o salto ao slide 3 | Operador viu o vídeo em movimento no clip e ouviu o som do PowerPoint. Silêncio após o salto pendente |
| Foco e posição | Repetir com Arena em primeiro plano, janela fora da tela, minimizada e oculta, registrar HWND e pixels | Operador confirmou reprodução com PowerPoint sem foco. Auditoria local confirmou alpha 0 e sem botão de tarefa após navegação; combinações de foco e posição no Arena real pendentes |
| Dois documentos | Registrar isolamento de imagem e som, preservar apresentação preexistente | Pendente |
| Publicação e recepção Spout | Exibir a textura WGC em um clip do Arena | Operador confirmou a imagem do slide e o movimento no clip usando a RTX 4060 |
| Remover Presentation do clip | Remover a Source e confirmar encerramento dos auxiliares e liberação de recursos | Ensaio FFGL encerrou sem deixar PowerPoint ou `spout-source-v3.exe`; `DeInitGL` libera receptor, shader e quad. Job Object encerra processos filhos que excedam o prazo de parada |
| Morph e DPI | Comparar a saída recebida no Arena com o original | Pendente |

Os critérios F01 a F18 e as metas de desempenho do plano permanecem abertos.
