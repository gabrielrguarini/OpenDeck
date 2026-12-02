param([string]$LocalMp4, [switch]$Arena, [switch]$WaitForClip, [switch]$ChooseFile, [string]$Presentation, [string]$ControlId)
$ErrorActionPreference = 'Stop'
if ([Threading.Thread]::CurrentThread.ApartmentState -ne 'STA') { throw 'Execute com powershell -STA' }
if ($ChooseFile -and !$Presentation) {
    Add-Type -AssemblyName System.Windows.Forms
    $picker = New-Object Windows.Forms.OpenFileDialog
    try {
        $picker.Filter = 'PowerPoint (*.pptx)|*.pptx'
        if ($picker.ShowDialog() -ne 'OK') { return }
        $Presentation = $picker.FileName
    } finally { $picker.Dispose() }
}
if ($Presentation) {
    $inputFile = Get-Item -LiteralPath $Presentation
    if ($inputFile.Extension -ine '.pptx' -or $inputFile.FullName.StartsWith('\\')) { throw 'Selecione um PPTX local' }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip = [IO.Compression.ZipFile]::OpenRead($inputFile.FullName)
    try {
        foreach ($entry in $zip.Entries) {
            if ($entry.FullName -match 'vbaProject|/activeX/|/embeddings/') { throw 'Objeto incorporado ou macro fora do escopo deste teste' }
            if ($entry.Name -like '*.rels') {
                $reader = [Xml.XmlReader]::Create($entry.Open(),(New-Object Xml.XmlReaderSettings -Property @{CloseInput=$true}))
                try {
                    while ($reader.Read()) {
                        if ($reader.LocalName -eq 'Relationship' -and $reader.GetAttribute('TargetMode') -eq 'External') { throw 'Este ensaio aceita somente arquivos sem vinculos externos' }
                    }
                } finally { $reader.Dispose() }
            }
        }
    } finally { $zip.Dispose() }
} else {
    $video = Get-Item -LiteralPath $LocalMp4
    if ($video.Extension -ine '.mp4' -or $video.FullName.StartsWith('\\')) { throw 'Selecione um MP4 local' }
}
$root = Split-Path $PSScriptRoot
$program = if ($Arena) { 'spout-probe.exe' } else { 'capture-probe.exe' }
$output = "$root/out"
if ($ControlId) {
    if ($ControlId -notmatch '^Presentation-[0-9a-f-]+$') { throw 'Sessao invalida' }
    $probe = Get-Item -LiteralPath "$PSScriptRoot/$program"
    $output = [IO.Path]::GetTempPath()
    $events = @('stop','prev','next','go') | ForEach-Object { [Threading.EventWaitHandle]::OpenExisting("$ControlId-$_") }
    $pageMap = [IO.MemoryMappedFiles.MemoryMappedFile]::OpenExisting("$ControlId-page")
    $pageView = $pageMap.CreateViewAccessor(0,4,[IO.MemoryMappedFiles.MemoryMappedFileAccess]::Read)
} else { $probe = Get-Item -LiteralPath "$output/$program" }
$work = New-Item -ItemType Directory -Path "$output/probe-$([guid]::NewGuid())"
$ppt = New-Object -ComObject PowerPoint.Application
$path = Join-Path $work.FullName "$($work.Name).pptx"
try {
    if ($Presentation) {
        if ($ControlId -and $ppt.Presentations.Count -gt 0) { throw 'Feche outras apresentacoes antes de iniciar esta sessao de teste' }
        $path = $inputFile.FullName
        foreach ($openDeck in $ppt.Presentations) {
            if ($openDeck.FullName -eq $path) { throw 'Feche este arquivo no PowerPoint antes do teste' }
        }
    } else {
    $fixture = $ppt.Presentations.Add(0)
    try {
        $slide = $fixture.Slides.Add(1,12)
        if ($Arena) {
            $title = $slide.Shapes.AddTextbox(1,60,8,600,42)
            $title.TextFrame.TextRange.Text = 'Presentation Source - teste no Arena'
        }
        foreach ($i in 1..5) {
            $shape = $slide.Shapes.AddTextbox(1,60,(50*$i),450,45)
            $shape.TextFrame.TextRange.Text = "Etapa $i"
            $trigger = if ($i -le 3) { 1 } else { 3 }
            $effect = $slide.TimeLine.MainSequence.AddEffect($shape,10,0,$trigger)
            $effect.Timing.Duration = 0.8
        }
        $movieSlide = $fixture.Slides.Add(2,12)
        $movie = $movieSlide.Shapes.AddMediaObject2($video.FullName,0,-1,10,10,600,340)
        # msoAnimEffectMediaPlay, msoAnimTriggerWithPrevious at slide entry.
        $null = $movieSlide.TimeLine.MainSequence.AddEffect($movie,83,0,2)
        $null = $fixture.Slides.Add(3,12)
        $fixture.SaveAs($path,24)
    } finally { $fixture.Close() }
    }
    $previousSecurity = $ppt.AutomationSecurity
    try {
        $ppt.AutomationSecurity = 3 # msoAutomationSecurityForceDisable
        $deck = $ppt.Presentations.Open($path,-1,0,0)
    } finally { $ppt.AutomationSecurity = $previousSecurity }
    try {
        $settings = $deck.SlideShowSettings
        $settings.ShowType = 2
        $show = $settings.Run()
        try {
            $hwnd = $show.HWND
            if (!$hwnd) {
                $name = [IO.Path]::GetFileNameWithoutExtension($path)
                $windows = @(Get-Process POWERPNT | Where-Object { $_.MainWindowTitle.Contains($name) })
                if ($windows.Count -ne 1) { throw 'Janela do ensaio nao identificada com exclusividade' }
                $hwnd = $windows[0].MainWindowHandle.ToInt64()
            }
            if ($Presentation) {
                Add-Type -AssemblyName System.Windows.Forms
                $bounds = [Windows.Forms.SystemInformation]::VirtualScreen
                $originalLeft = $show.Left
                $show.Left = (2 * [Math]::Max(1,$bounds.Right)) + 1024
            }
            $arguments = @("$hwnd")
            if ($ControlId) {
                Add-Type -Namespace Presentation -Name Window -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern IntPtr GetWindowLongPtr(IntPtr hwnd, int index);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern IntPtr SetWindowLongPtr(IntPtr hwnd, int index, IntPtr value);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern bool SetWindowPos(IntPtr hwnd, IntPtr after, int x, int y, int width, int height, uint flags);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern bool SetLayeredWindowAttributes(IntPtr hwnd,uint key,byte alpha,uint flags);
'@
                $hw = [IntPtr]$hwnd
                $style = [Presentation.Window]::GetWindowLongPtr($hw,-20).ToInt64()
                # Keep DWM composing the slideshow without intercepting clicks or showing a taskbar button.
                $extended = 0x08000000 -bor 0x80000 -bor 0x80 -bor 0x20 # NOACTIVATE, LAYERED, TOOLWINDOW, TRANSPARENT
                [void][Presentation.Window]::SetWindowLongPtr($hw,-20,[IntPtr](($style -band (-bnot 0x40000)) -bor $extended))
                if (![Presentation.Window]::SetLayeredWindowAttributes($hw,0,0,2)) { throw 'Falha ao tornar a janela transparente' }
                if (![Presentation.Window]::SetWindowPos($hw,[IntPtr]1,$bounds.Left,$bounds.Top,1280,720,0x30)) { throw 'Falha ao posicionar janela tecnica' }
                $arguments += $ControlId
            }
            $process = Start-Process $probe.FullName -ArgumentList $arguments -WorkingDirectory $work.FullName -WindowStyle Hidden -RedirectStandardOutput "$work/frames.csv" -RedirectStandardError "$work/error.log" -PassThru
            if ($ControlId) {
                $deadline = [DateTime]::UtcNow.AddSeconds(15)
                while (!(Select-String -LiteralPath "$work/frames.csv" -SimpleMatch 'Spout sender ready' -Quiet)) {
                    if ($process.HasExited -or [DateTime]::UtcNow -ge $deadline) { throw 'A captura nao recebeu a primeira textura' }
                    Start-Sleep -Milliseconds 100
                }
                while (!$process.HasExited) {
                    switch ([Threading.WaitHandle]::WaitAny($events,200)) {
                        0 { return }
                        1 { $show.View.Previous(); "previous,$($show.View.CurrentShowPosition),$($show.View.GetClickIndex())" | Add-Content "$work/navigation.csv" }
                        2 { $show.View.Next(); "next,$($show.View.CurrentShowPosition),$($show.View.GetClickIndex())" | Add-Content "$work/navigation.csv" }
                        3 {
                            $target = $pageView.ReadInt32(0)
                            if ($target -ge 1 -and $target -le $deck.Slides.Count) { $show.View.GotoSlide($target) }
                        }
                    }
                }
                throw "Captura terminou com codigo $($process.ExitCode)"
            }
            if ($Arena) {
                $deadline = [DateTime]::UtcNow.AddSeconds(15)
                while (!(Select-String -LiteralPath "$work/frames.csv" -SimpleMatch 'Spout sender ready' -Quiet)) {
                    if ($process.HasExited -or [DateTime]::UtcNow -gt $deadline) {
                        throw "O emissor Spout nao publicou a primeira textura. Consulte $work/error.log"
                    }
                    Start-Sleep -Milliseconds 200
                }
                Write-Host 'Arena > Sources > Spout Servers > Presentation Source Test. Arraste para um clip vazio.'
                if ($Presentation) {
                    $total = $deck.Slides.Count
                    while (!$process.HasExited) {
                        $command = Read-Host "Slide $($show.View.Slide.SlideIndex)/$total. Numero = ir ao slide, Enter = avancar etapa, P = voltar etapa, Q = fechar"
                        if ($null -eq $command -or $command -eq 'q') { return }
                        if ($command -eq '') { $show.View.Next(); continue }
                        if ($command -eq 'p') { $show.View.Previous(); continue }
                        $target = 0
                        if ([int]::TryParse($command,[ref]$target) -and $target -ge 1 -and $target -le $total) {
                            $show.View.GotoSlide($target)
                            "$target,$($show.View.Slide.SlideIndex)" | Add-Content "$work/navigation.csv"
                        }
                    }
                    throw 'Emissor encerrado'
                }
                if ($WaitForClip) {
                    $null = Read-Host 'Com o titulo visivel no clip, pressione Enter aqui e volte ao Arena'
                    if ($process.HasExited) { throw 'Emissor encerrado antes de iniciar o teste' }
                    Start-Sleep -Seconds 3
                } else { Start-Sleep -Seconds 45 }
            }
            foreach ($step in 1..3) {
                Start-Sleep -Seconds 2
                $show.View.Next()
                "$step,$($show.View.CurrentShowPosition),$($show.View.GetClickIndex())" | Add-Content "$work/steps.csv"
            }
            Start-Sleep -Seconds 4
            $show.View.GotoSlide(2)
            Start-Sleep -Seconds 2
            $player = $show.View.Player($show.View.Slide.Shapes.Item(1).Id)
            "auto_position_ms=$($player.CurrentPosition)" | Set-Content "$work/media.txt"
            if ($player.CurrentPosition -eq 0) { $player.Play() }
            Start-Sleep -Seconds 4
            "play_position_ms=$($player.CurrentPosition)" | Add-Content "$work/media.txt"
            $show.View.GotoSlide(3)
            if ($Arena) {
                if ($process.HasExited) { throw "Emissor encerrou antes do fim. Codigo $($process.ExitCode)" }
            } else {
                if (!$process.WaitForExit(10000)) { $process.Kill(); throw 'Timeout de captura' }
                if ($process.ExitCode) { throw "Captura falhou. Consulte $work/error.log" }
            }
        } finally {
            if ($null -ne $originalLeft) { try { $show.Left = $originalLeft } catch { Write-Warning $_ } }
            try { $show.View.Exit() } catch { Write-Warning $_ }
            if ($null -ne $style) { [void][Presentation.Window]::SetWindowLongPtr($hw,-20,[IntPtr]$style) }
            if ($Arena -and $process -and !$process.WaitForExit(3000)) { $process.Kill() }
        }
    } finally { try { $deck.Close() } catch { Write-Warning $_ } }
} catch {
    if ($ControlId) { $_ | Out-String | Set-Content -LiteralPath "$work/session-error.txt" }
    throw
} finally {
    [void][Runtime.InteropServices.Marshal]::ReleaseComObject($ppt)
    Write-Output $work.FullName
}
