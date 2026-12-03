# Decisões da etapa 0

- A Source de teste usa o mesmo parâmetro FFGL de arquivo para PDF e PPTX. PDF usa Windows.Data.Pdf em um auxiliar isolado e rasteriza uma página por vez. Essa escolha permite testar o fluxo do clip sem distribuir outra biblioteca. A avaliação de PDFium e o cache previstos para a versão final seguem pendentes.
- No notebook de teste, ocultar o HWND via ShowWindow antes da captura impediu WGC de iniciar. Ocultar depois do primeiro frame congelou a imagem. Uma janela técnica transparente, sem entrada própria na barra de tarefas, manteve a composição do DWM e produziu movimento no receptor. O PowerPoint ainda precisa de um HWND.

- Enviar a textura D3D11 de WGC pelo SpoutDX ligado estaticamente ao executável de ensaio. O modo de amostragem PPM continua disponível no capturador original. A revisão e a licença da dependência estão no [Spout2 oficial](https://github.com/leadedge/Spout2/tree/2bd42d21cd1825b2fd61224d914c555e59545ab5).

- Usar o projeto Windows do Gradients com a revisão 5b6e07840277df9ec35a228b9eb067636316350f do [SDK oficial](https://github.com/resolume/ffgl/tree/5b6e07840277df9ec35a228b9eb067636316350f). O SDK inclui licença BSD-3-Clause. O exemplo conserva a identidade original durante o ensaio.
- Usar PowerShell STA para montar a apresentação de teste e invocar COM durante a descoberta. O script abre somente a apresentação que acabou de gerar. O executável C++ recebe o HWND devolvido por SlideShowWindow. A captura usa um pool WGC e uma textura D3D11. [Windows Graphics Capture](https://learn.microsoft.com/en-us/windows/uwp/audio-video-camera/screen-capture)
- Medir navegação e foco antes de escolher a política de ativação dos clips. O comando Next será confrontado com os índices de clique e os pixels observados. [SlideShowView.Next](https://learn.microsoft.com/en-us/office/vba/api/powerpoint.slideshowview.next)
