param([Parameter(Mandatory)][string]$LocalMp4)
$ErrorActionPreference = 'Stop'
if ([Threading.Thread]::CurrentThread.ApartmentState -ne 'STA') { throw 'Execute com powershell -STA' }
$video = Get-Item -LiteralPath $LocalMp4
if ($video.Extension -ine '.mp4' -or $video.FullName.StartsWith('\\')) { throw 'Selecione um MP4 local' }
$root = Split-Path $PSScriptRoot
$probe = Get-Item -LiteralPath "$root/out/capture-probe.exe"
$work = New-Item -ItemType Directory -Path "$root/out/probe-$([guid]::NewGuid())"
$ppt = New-Object -ComObject PowerPoint.Application
$path = Join-Path $work.FullName 'Movimento.pptx'
try {
    $fixture = $ppt.Presentations.Add(0)
    try {
        $slide = $fixture.Slides.Add(1,12)
        foreach ($i in 1..5) {
            $shape = $slide.Shapes.AddTextbox(1,60,(50*$i),450,45)
            $shape.TextFrame.TextRange.Text = "Etapa $i"
            $trigger = if ($i -le 3) { 1 } else { 3 }
            $effect = $slide.TimeLine.MainSequence.AddEffect($shape,10,0,$trigger)
            $effect.Timing.Duration = 0.8
        }
        $movieSlide = $fixture.Slides.Add(2,12)
        $movie = $movieSlide.Shapes.AddMediaObject2($video.FullName,0,-1,10,10,600,340)
        $movie.AnimationSettings.PlaySettings.PlayOnEntry = -1
        $null = $fixture.Slides.Add(3,12)
        $fixture.SaveAs($path,24)
    } finally { $fixture.Close() }
    $deck = $ppt.Presentations.Open($path,-1,0,0)
    try {
        $settings = $deck.SlideShowSettings
        $settings.ShowType = 2
        $show = $settings.Run()
        try {
            $process = Start-Process $probe.FullName -ArgumentList $show.HWND -WorkingDirectory $work.FullName -WindowStyle Hidden -RedirectStandardOutput "$work/frames.csv" -RedirectStandardError "$work/error.log" -PassThru
            foreach ($step in 1..3) {
                Start-Sleep -Seconds 2
                $show.View.Next()
                "$step,$($show.View.CurrentShowPosition),$($show.View.GetClickIndex())" | Add-Content "$work/steps.csv"
            }
            Start-Sleep -Seconds 4
            $show.View.GotoSlide(2)
            Start-Sleep -Seconds 6
            $show.View.GotoSlide(3)
            if (!$process.WaitForExit(10000)) { $process.Kill(); throw 'Timeout de captura' }
            if ($process.ExitCode) { throw "Captura falhou. Consulte $work/error.log" }
        } finally { $show.View.Exit() }
    } finally { $deck.Close() }
} finally {
    [void][Runtime.InteropServices.Marshal]::ReleaseComObject($ppt)
    Write-Output $work.FullName
}
