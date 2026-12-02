$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$sdk = Join-Path $root '.deps/ffgl'
$revision = '5b6e07840277df9ec35a228b9eb067636316350f'
if (!(Test-Path $sdk)) {
    git init $sdk
    if ($LASTEXITCODE) { throw 'git init falhou' }
    git -C $sdk fetch --depth 1 https://github.com/resolume/ffgl.git $revision
    if ($LASTEXITCODE) { throw 'Download do FFGL falhou' }
    git -C $sdk checkout --detach FETCH_HEAD
    if ($LASTEXITCODE) { throw 'Checkout do SDK falhou' }
}
if ((git -C $sdk rev-parse HEAD) -ne $revision) { throw 'Revisao inesperada do FFGL' }
$finder = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$msbuild = & $finder -latest -version '[17,18)' -products '*' -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1
if (!$msbuild) { throw 'Instale as Build Tools 2022 com MSVC v143 x64 e Windows SDK.' }
$output = Join-Path $root 'out\gradient\'
& $msbuild "$sdk/build/windows/Gradient.vcxproj" /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=v143 /p:WindowsTargetPlatformVersion=10.0 "/p:OutDir=$output" /v:minimal
exit $LASTEXITCODE
