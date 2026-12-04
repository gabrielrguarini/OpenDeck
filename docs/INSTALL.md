# OpenDeck para Windows x64

## Requisitos

- Resolume Arena com suporte a plugins FFGL.
- Windows x64 e Visual C++ Runtime compatível.
- Microsoft PowerPoint desktop para abrir arquivos PPTX. PDFs são renderizados pelo Windows.
- Para atualizar a miniatura do clip automaticamente, habilite o Webserver/REST API do Arena e mantenha o endereço local `127.0.0.1` e a porta configurada no plugin. O padrão do OpenDeck é `8080`.

Consulte a documentação da [configuração do Webserver](https://resolume.com/support/en/restapi) e da [API do Arena](https://resolume.com/docs/restapi/).

## Instalar

1. Feche o Arena.
2. Extraia `OpenDeck-*-win-x64.zip` para uma pasta própria dentro da pasta de plugins FFGL configurada no Arena.
3. Abra o Arena e adicione **OpenDeck** a um clip.
4. Use **File** para selecionar um PDF ou PPTX. A miniatura do clip é solicitada após o OpenDeck receber o primeiro quadro.

Se a porta do Webserver for diferente de 8080, informe o número no parâmetro **REST API Port**. Use `0` para desabilitar a chamada. Com a API desligada ou indisponível, a apresentação continua funcionando e o Arena não recebe a atualização de miniatura.

O OpenDeck atualiza a miniatura do clip selecionado no Arena. Deixe selecionado o clip que contém a Source ao abrir o arquivo. O endpoint é chamado em `127.0.0.1`; nenhuma conexão externa é necessária para essa função.

## Compilar e validar

Com MSVC v143 e Windows SDK instalados:

```cmd
scripts\test.cmd
scripts\build-source.cmd
powershell -ExecutionPolicy Bypass -File scripts\package-release.ps1 -Version 1.0.0
```

O ZIP final aparece em `out\release`. O workflow do GitHub Actions executa os testes, compila a Source e publica o ZIP como artefato de execução do workflow.
