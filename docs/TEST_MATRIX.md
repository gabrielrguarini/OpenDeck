# Matriz de validação

| Área | Verificação | Resultado atual |
|---|---|---|
| Build x64 | Compilar DLL e helper com MSVC v143 | Passou localmente; linker emitiu LNK4098 sem falhar |
| Testes do thumbnail | Uma chamada por arquivo, descarte de revisão antiga e concorrência | Passou em scripts/test.cmd |
| Cliente REST | POST para o endpoint de thumbnail; respostas 2xx, 503 e porta 0 | Passou contra servidor HTTP local de teste; Arena real ainda não foi usado |
| PDF | Abrir e navegar páginas; rolar conteúdo vertical antes de trocar de página | Navegação e rolagem foram confirmadas pelo operador no Arena; legibilidade em diferentes tamanhos ainda requer conferência |
| PPTX | Abrir, avançar e voltar; animações, vídeo, áudio e perda de foco | Operador confirmou animações, vídeo e som no Arena, inclusive sem foco |
| Janela do PowerPoint | Abrir arquivos PPTX e confirmar que não aparece/minimiza na barra | Há relato pendente com um arquivo específico; repetir validação manual |
| Thumbnail com API ativa | Abrir PDF e PPTX com o clip selecionado e REST API ativa; verificar uma atualização por arquivo | Pendente no Arena real |
| Thumbnail sem API | Usar **Update Thumbnail** nativo do Arena | Pendente de confirmação manual; o plugin não invoca esse comando pelo FFGL |
| Encerramento | Remover a Source e conferir encerramento dos auxiliares | Ensaio anterior terminou sem processos PowerPoint ou helper remanescentes |
| CI GitHub | Push para main, testes, build e artefato; tag v* e Release com ZIP | Configurado; cada execução fica registrada no GitHub Actions |
