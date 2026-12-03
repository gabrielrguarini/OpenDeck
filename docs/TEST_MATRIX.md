# Ensaios da etapa 0

| Ensaio | Evidência necessária | Resultado local |
|---|---|---|
| Gradients Release x64 | Build e DLL reconhecida em Sources | Operador confirmou que o gradiente abriu e foi exibido no Arena |
| Presentation, PDF | Abrir e acionar Next, Previous e Go pela interface FFGL | Host de teste confirmou por cor as páginas 1 → 2 → 1 → 2 |
| Presentation, PPTX | Acionar Play e Next, verificar animações e vídeo com janela transparente | Host de teste na RTX 4060 confirmou mudanças de pixels nas três animações e no vídeo |
| Menu e abertura no Arena | Verificar File → Open…, os botões e eventual aparição da janela ao iniciar | Instalada a build da Presentation. Validação visual no Arena pendente |
| Preview e duplicação | Dois clips e parâmetros independentes | Pendente |
| Avanços e efeitos temporizados | Comparar steps.csv e pixels com o slideshow original | Três cliques registrados no slide 1. Operador viu as animações no clip do Arena. Comparação detalhada da temporização pendente |
| Vídeo e áudio | Movimento, tom audível e silêncio após o salto ao slide 3 | Operador viu o vídeo em movimento no clip e ouviu o som do PowerPoint. Silêncio após o salto pendente |
| Foco e posição | Repetir com Arena em primeiro plano, janela fora da tela, minimizada e oculta, registrar HWND e pixels | Operador confirmou reprodução com PowerPoint sem foco. Após reposicionar a janela via COM, o emissor publicou textura. Movimento e visibilidade nesse modo ainda aguardam confirmação |
| Dois documentos | Registrar isolamento de imagem e som, preservar apresentação preexistente | Pendente |
| Publicação e recepção Spout | Exibir a textura WGC em um clip do Arena | Operador confirmou a imagem do slide e o movimento no clip usando a RTX 4060 |
| Morph e DPI | Comparar a saída recebida no Arena com o original | Pendente |

Os critérios F01 a F18 e as metas de desempenho do plano permanecem abertos.
