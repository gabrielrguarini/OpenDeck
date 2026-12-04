# Ensaios da etapa 0

| Ensaio | Evidência necessária | Resultado local |
|---|---|---|
| Gradients Release x64 | Build e DLL reconhecida em Sources | Operador confirmou que o gradiente abriu e foi exibido no Arena |
| OpenDeck, PDF | Conferir proporção, Native/Fit/Fill, zoom e rolagem vertical por Next/Previous antes da troca de página | Build adiciona rolagem com sobreposição de 20%; modos, zoom e leitura de página longa no Arena real ainda precisam de conferência |
| OpenDeck, PPTX | Selecionar e trocar o arquivo; verificar reinício no slide 1, fechamento da sessão anterior, animações, vídeo e janela transparente | Build anterior confirmou abertura e vídeo. Helper atualizado em 4 de dezembro para ocultar a janela do PowerPoint também quando reutiliza uma instância aberta e restaurá-la ao parar; hash instalado confere. Alternância PDF → PPTX e ausência do botão na barra ainda precisam de confirmação manual no Arena |
| Menu e abertura no Arena | Verificar File → Open…, Size Mode, o nome e eventual aparição da janela ao iniciar | Os seis arquivos instalados conferem por SHA-256 e resta uma única entrada. Reabrir o Arena para confirmar OpenDeck, os controles e a janela no clip real |
| Preview e duplicação | Dois clips e parâmetros independentes | Pendente |
| Avanços e efeitos temporizados | Comparar steps.csv e pixels com o slideshow original | Três cliques registrados no slide 1. Operador viu as animações no clip do Arena. Comparação detalhada da temporização pendente |
| Vídeo e áudio | Movimento, tom audível e silêncio após o salto ao slide 3 | Operador viu o vídeo em movimento no clip e ouviu o som do PowerPoint. Silêncio após o salto pendente |
| Foco e posição | Repetir com Arena em primeiro plano, janela fora da tela, minimizada e oculta, registrar HWND e pixels | Operador confirmou reprodução com PowerPoint sem foco. Auditoria local confirmou alpha 0 e sem botão de tarefa após navegação; combinações de foco e posição no Arena real pendentes |
| Dois documentos | Registrar isolamento de imagem e som, preservar apresentação preexistente | Pendente |
| Publicação e recepção Spout | Exibir a textura WGC em um clip do Arena | Operador confirmou a imagem do slide e o movimento no clip usando a RTX 4060 |
| Remover OpenDeck do clip | Remover a Source e confirmar encerramento dos auxiliares e liberação de recursos | Ensaio FFGL encerrou sem deixar PowerPoint ou `spout-source-v3.exe`; `DeInitGL` libera receptor, shader e quad. Job Object encerra processos filhos que excedam o prazo de parada |
| Morph e DPI | Comparar a saída recebida no Arena com o original | Pendente |

Os critérios F01 a F18 e as metas de desempenho do plano permanecem abertos.
