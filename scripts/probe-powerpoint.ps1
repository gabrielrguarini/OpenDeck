param([Parameter(Mandatory)][string]$LocalMp4, [switch]$Arena, [switch]$WaitForClip)
$ErrorActionPreference = 'Stop'
if ([Threading.Thread]::CurrentThread.ApartmentState -ne 'STA') { throw 'Execute com powershell -STA' }
$video = Get-Item -LiteralPath $LocalMp4
if ($video.Extension -ine '.mp4' -or $video.FullName.StartsWith('\\')) { throw 'Selecione um MP4 local' }
$root = Split-Path $PSScriptRoot
$program = if ($Arena) { 'spout-probe.exe' } else { 'capture-probe.exe' }
$probe = Get-Item -LiteralPath "$root/out/$program"
$work = New-Item -ItemType Directory -Path "$root/out/probe-$([guid]::NewGuid())"
$ppt = New-Object -ComObject PowerPoint.Application
$path = Join-Path $work.FullName "$($work.Name).pptx"
try {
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
    $deck = $ppt.Presentations.Open($path,-1,0,0)
    try {
        $settings = $deck.SlideShowSettings
        $settings.ShowType = 2
        $show = $settings.Run()
        try {
            $hwnd = $show.HWND
            if (!$hwnd) {
                # Only the generated deck has this fresh GUID in its window title.
                $windows = @(Get-Process POWERPNT | Where-Object { $_.MainWindowTitle.Contains($work.Name) })
                if ($windows.Count -ne 1) { throw 'Janela do ensaio nao identificada com exclusividade' }
                $hwnd = $windows[0].MainWindowHandle.ToInt64()
            }
            $process = Start-Process $probe.FullName -ArgumentList $hwnd -WorkingDirectory $work.FullName -WindowStyle Hidden -RedirectStandardOutput "$work/frames.csv" -RedirectStandardError "$work/error.log" -PassThru
            if ($Arena) {
                $deadline = [DateTime]::UtcNow.AddSeconds(15)
                while (!(Select-String -LiteralPath "$work/frames.csv" -SimpleMatch 'Spout sender ready' -Quiet)) {
                    if ($process.HasExited -or [DateTime]::UtcNow -gt $deadline) {
                        throw "O emissor Spout nao publicou a primeira textura. Consulte $work/error.log"
                    }
                    Start-Sleep -Milliseconds 200
                }
                Write-Host 'Arena > Sources > Spout Servers > Presentation Source Test. Arraste para um clip vazio.'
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
            if ($Arena -and $process -and !$process.WaitForExit(3000)) { $process.Kill() }
        }
    } finally { try { $deck.Close() } catch { Write-Warning $_ } }
} finally {
    [void][Runtime.InteropServices.Marshal]::ReleaseComObject($ppt)
    Write-Output $work.FullName
}
