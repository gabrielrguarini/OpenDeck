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
$workRoot = [IO.Path]::GetTempPath()
$work = $null
if ($ControlId) {
    if ($ControlId -notmatch '^Presentation-[0-9a-f-]+$') { throw 'Sessao invalida' }
    $probe = Get-Item -LiteralPath "$PSScriptRoot/spout-source-v3.exe"
    $work = New-Item -ItemType Directory -Path (Join-Path $workRoot "opendeck-probe-$([guid]::NewGuid())")
    try {
        $events = @('stop','prev','next','go') | ForEach-Object { [Threading.EventWaitHandle]::OpenExisting("$ControlId-$_") }
        $pageMap = [IO.MemoryMappedFiles.MemoryMappedFile]::OpenExisting("$ControlId-page")
        $pageView = $pageMap.CreateViewAccessor(0,12,[IO.MemoryMappedFiles.MemoryMappedFileAccess]::ReadWrite)
    } catch { throw }
} else { $probe = Get-Item -LiteralPath "$output/$program" }
if (!$work) { $work = New-Item -ItemType Directory -Path (Join-Path $workRoot "opendeck-probe-$([guid]::NewGuid())") }
$preserveWorkOnError = $false
$ppt = $null
$deck = $null
$show = $null
$powerPointProcess = $null
$ownsPowerPointProcess = $false
$applicationWindowStates = @()
$path = Join-Path $work.FullName "$($work.Name).pptx"
function Restore-ExistingApplicationWindow {
    if (!$script:applicationWindowStates.Count) { return }
    $remainingStates = @()
    foreach ($stateToRestore in $script:applicationWindowStates) {
        if (![Presentation.Window]::IsWindow($stateToRestore.Handle)) { continue }
        try {
            [void][Presentation.Window]::SetWindowLongPtr($stateToRestore.Handle,-20,[IntPtr]$stateToRestore.Style)
            if ($stateToRestore.WasLayered) {
                [void][Presentation.Window]::SetLayeredWindowAttributes($stateToRestore.Handle,$stateToRestore.ColorKey,$stateToRestore.Alpha,$stateToRestore.LayerFlags)
            }
            [void][Presentation.Window]::SetWindowPos($stateToRestore.Handle,[IntPtr]::Zero,0,0,0,0,0x37)
        } catch {
            Write-Warning $_
            $remainingStates += $stateToRestore
        }
    }
    $script:applicationWindowStates = $remainingStates
}
try {
    if ($ControlId) {
        Add-Type -Namespace Presentation -Name Window -MemberDefinition @'
[System.Runtime.InteropServices.DllImport("user32.dll", CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
public static extern int GetClassName(System.IntPtr hwnd,System.Text.StringBuilder name,int count);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern uint GetWindowThreadProcessId(System.IntPtr hwnd,out uint processId);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern System.IntPtr GetWindowLongPtr(System.IntPtr hwnd,int index);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern System.IntPtr SetWindowLongPtr(System.IntPtr hwnd,int index,System.IntPtr value);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern bool SetWindowPos(System.IntPtr hwnd,System.IntPtr after,int x,int y,int width,int height,uint flags);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern bool SetLayeredWindowAttributes(System.IntPtr hwnd,uint key,byte alpha,uint flags);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern bool GetLayeredWindowAttributes(System.IntPtr hwnd,out uint key,out byte alpha,out uint flags);
[System.Runtime.InteropServices.DllImport("user32.dll")]
public static extern bool IsWindow(System.IntPtr hwnd);
'@
        function Set-TransparentToolWindow([IntPtr]$windowHandle) {
            $windowStyle = [Presentation.Window]::GetWindowLongPtr($windowHandle,-20).ToInt64()
            $toolStyle = 0x08000000 -bor 0x80000 -bor 0x80 -bor 0x20
            $newStyle = ($windowStyle -band (-bnot 0x40000)) -bor $toolStyle
            [void][Presentation.Window]::SetWindowLongPtr($windowHandle,-20,[IntPtr]$newStyle)
            if (![Presentation.Window]::SetLayeredWindowAttributes($windowHandle,0,0,2)) { throw 'Falha ao tornar a janela transparente' }
            if (![Presentation.Window]::SetWindowPos($windowHandle,[IntPtr]::Zero,0,0,0,0,0x37)) { throw 'Falha ao atualizar a janela técnica' }
        }
        function Hide-PowerPointApplicationWindow([IntPtr]$windowHandle) {
            if (!$windowHandle) { return }
            if (!$script:ownsPowerPointProcess) {
                $alreadySaved = $false
                foreach ($savedState in $script:applicationWindowStates) {
                    if ($savedState.Handle -eq $windowHandle) { $alreadySaved = $true; break }
                }
                if (!$alreadySaved) {
                    $windowStyle = [Presentation.Window]::GetWindowLongPtr($windowHandle,-20).ToInt64()
                    $wasLayered = ($windowStyle -band 0x80000) -ne 0
                    $colorKey = [uint32]0
                    $alpha = [byte]255
                    $layerFlags = [uint32]0
                    if ($wasLayered -and ![Presentation.Window]::GetLayeredWindowAttributes($windowHandle,[ref]$colorKey,[ref]$alpha,[ref]$layerFlags)) {
                        throw 'Nao foi possivel preservar o estilo da janela do PowerPoint'
                    }
                    $script:applicationWindowStates += [pscustomobject]@{
                        Handle = $windowHandle
                        Style = $windowStyle
                        WasLayered = $wasLayered
                        ColorKey = $colorKey
                        Alpha = $alpha
                        LayerFlags = $layerFlags
                    }
                }
            }
            $null = Set-TransparentToolWindow $windowHandle
        }
        $existingPowerPoint = @(Get-Process POWERPNT -ErrorAction SilentlyContinue)
        if (!$existingPowerPoint.Count) {
            $clsid = 'HKEY_CLASSES_ROOT\CLSID\{91493441-5A91-11CF-8700-00AA0060263B}\LocalServer32'
            $serverKey = Get-Item -LiteralPath "Registry::$clsid"
            $serverCommand = $serverKey.GetValue('')
            $serverMatch = [regex]::Match($serverCommand,'^\s*"?(.+?\.exe)"?(?:\s|$)',[Text.RegularExpressions.RegexOptions]::IgnoreCase)
            if (!$serverMatch.Success) { throw 'Não foi possível localizar o PowerPoint instalado' }
            $powerPointProcess = Start-Process -FilePath $serverMatch.Groups[1].Value -ArgumentList '/EMBEDDING' -WindowStyle Hidden -PassThru
            $ownsPowerPointProcess = $true
            if ($powerPointProcess.HasExited) { throw 'O PowerPoint não iniciou em modo oculto' }
        }
    }
    if ($ownsPowerPointProcess) {
        $comDeadline = [DateTime]::UtcNow.AddSeconds(15)
        do {
            try {
                $ppt = New-Object -ComObject PowerPoint.Application
            } catch {
                if ($powerPointProcess.HasExited -or [DateTime]::UtcNow -ge $comDeadline) { throw }
                Start-Sleep -Milliseconds 250
            }
        } while (!$ppt)
    } else {
        $ppt = New-Object -ComObject PowerPoint.Application
    }
    if ($ownsPowerPointProcess) {
        $applicationWindow = [IntPtr]$ppt.HWND
        if ($applicationWindow) { Hide-PowerPointApplicationWindow $applicationWindow }
        if (!$ppt.Visible) { $ppt.Visible = -1 }
        $applicationWindow = [IntPtr]$ppt.HWND
        if (!$applicationWindow) { throw 'A janela do PowerPoint nao foi criada' }
        Hide-PowerPointApplicationWindow $applicationWindow
    } elseif ($ControlId) {
        $applicationWindow = [IntPtr]$ppt.HWND
        if (!$applicationWindow) { throw 'Janela principal do PowerPoint nao encontrada' }
        Hide-PowerPointApplicationWindow $applicationWindow
    }
    if ($Presentation) {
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
    if ($ControlId) { Hide-PowerPointApplicationWindow ([IntPtr]$ppt.HWND) }
    try {
        $settings = $deck.SlideShowSettings
        $settings.ShowType = if ($ControlId) { 1 } else { 2 }
        $settings.StartingSlide = 1
        $settings.EndingSlide = $deck.Slides.Count
        $show = $settings.Run()
        if ($ControlId) { Hide-PowerPointApplicationWindow ([IntPtr]$ppt.HWND) }
        $lastSlide = [int]$deck.Slides.Count
        function Publish-PageState {
            $current = [int]$show.View.Slide.SlideIndex
            $pageView.Write(4,[int]$current)
            $pageView.Write(8,[int]$lastSlide)
        }
        function Invoke-PresentationNext {
            $slideIndex = [int]$show.View.Slide.SlideIndex
            $clickIndex = [int]$show.View.GetClickIndex()
            $clickCount = [int]$show.View.GetClickCount()
            if ($clickIndex -lt 0) { $clickIndex = 0 }
            if ($slideIndex -ge $lastSlide -and $clickIndex -ge $clickCount) { return $false }
            $show.View.Next()
            return $true
        }
        if ($show.View.CurrentShowPosition -eq 1 -and $show.View.GetClickCount() -gt 0) { $show.View.Next() }
        if ($ControlId) { Publish-PageState }
        try {
            $hwnd = $show.HWND
            if (!$hwnd) {
                $name = [IO.Path]::GetFileNameWithoutExtension($path)
                $windows = @(Get-Process POWERPNT | Where-Object { $_.MainWindowTitle.Contains($name) })
                if ($windows.Count -ne 1) { throw 'Janela do ensaio nao identificada com exclusividade' }
                $hwnd = $windows[0].MainWindowHandle.ToInt64()
            }
            $arguments = @("$hwnd")
            if ($ControlId) {
                $hw = [IntPtr]$hwnd
                $className = New-Object Text.StringBuilder 256
                [void][Presentation.Window]::GetClassName($hw,$className,256)
                $windowPid = 0
                [void][Presentation.Window]::GetWindowThreadProcessId($hw,[ref]$windowPid)
                if (!$windowPid -or [string]$className -ne 'screenClass') { throw 'A janela do slideshow não foi identificada com segurança' }
                if (!(Get-Process -Id $windowPid -ErrorAction SilentlyContinue | Where-Object ProcessName -eq 'POWERPNT')) { throw 'A janela do slideshow não pertence ao PowerPoint' }
                $style = [Presentation.Window]::GetWindowLongPtr($hw,-20).ToInt64()
                # Preserve DWM composition while removing activation, hit testing and the taskbar button.
                $null = Set-TransparentToolWindow $hw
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
                        1 { $show.View.Previous(); Publish-PageState; "previous,$($show.View.CurrentShowPosition),$($show.View.GetClickIndex())" | Add-Content "$work/navigation.csv" }
                        2 {
                            $result = Invoke-PresentationNext
                            Publish-PageState
                            $state = if ($result) { 'next' } else { 'end' }
                            "$state,$($show.View.CurrentShowPosition),$($show.View.GetClickIndex())" | Add-Content "$work/navigation.csv"
                        }
                        3 {
                            $target = $pageView.ReadInt32(0)
                            if ($target -ge 1 -and $target -le $deck.Slides.Count) { $show.View.GotoSlide($target) }
                            Publish-PageState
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
                        if ($command -eq '') { $null = Invoke-PresentationNext; continue }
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
            try { $show.View.Exit() } catch { Write-Warning $_ }
            Restore-ExistingApplicationWindow
            if ($show) { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($show); $show=$null }
            if ($null -ne $style -and [Presentation.Window]::IsWindow($hw)) { [void][Presentation.Window]::SetWindowLongPtr($hw,-20,[IntPtr]$style) }
            if ($Arena -and $process -and !$process.WaitForExit(3000)) { $process.Kill() }
        }
    } finally {
        if ($deck) { try { $deck.Saved = $true } catch {} }
        try { $deck.Close() } catch { Write-Warning $_ }
        if ($deck) { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($deck); $deck=$null }
    }
} catch {
    $preserveWorkOnError = $true
    if ($ControlId) {
        $_ | Out-String | Set-Content -LiteralPath "$work/session-error.txt"
    }
    throw
} finally {
    Restore-ExistingApplicationWindow
    if ($pageView) { $pageView.Dispose() }
    if ($pageMap) { $pageMap.Dispose() }
    foreach ($eventHandle in $events) { if ($eventHandle) { $eventHandle.Dispose() } }
    if ($ownsPowerPointProcess) {
        if ($ppt) { try { $ppt.Quit() } catch {} }
        if ($ppt) { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($ppt) }
        if ($powerPointProcess -and !$powerPointProcess.WaitForExit(5000)) { $powerPointProcess.Kill() }
    } elseif ($ppt) { [void][Runtime.InteropServices.Marshal]::ReleaseComObject($ppt) }
    if ($preserveWorkOnError) {
        Write-Output $work.FullName
    } elseif ($work -and (Test-Path -LiteralPath $work.FullName)) {
        Remove-Item -LiteralPath $work.FullName -Recurse -Force
    }
}
