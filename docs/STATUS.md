# Estado da implementação

Etapa 0 em andamento. Neste computador foram encontrados Arena 7.21.3, PowerPoint 16.0.20625.20142, MSBuild 17.14 e headers do Windows SDK 22621 e 26100. A revisão do FFGL foi obtida e conferida com git rev-parse. O MSBuild alcançou o projeto Gradient.vcxproj e retornou MSB8020 para PlatformToolset=v143. A busca nas instalações do Visual Studio não encontrou cl.exe. A análise sintática PowerShell do ensaio de automação passou.

Próxima tarefa: disponibilizar o componente de compilação MSVC x64, compilar os dois alvos e executar o ensaio interativo. A DLL, as amostras de captura e a reprodução de áudio ainda não foram verificadas. O emissor Spout de teste, Morph e o ensaio com dois documentos continuam pendentes. A integração de produção depende do resultado da captura com o Arena em primeiro plano.
