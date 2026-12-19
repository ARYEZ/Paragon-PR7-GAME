#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ProjectFile,
    [Parameter(Mandatory)][string]$Soundtrack,
    [string]$UnrealEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe',
    [string]$VideosFolder=[Environment]::GetFolderPath('MyVideos')
)
$ErrorActionPreference='Stop'
$project=(Get-Item -LiteralPath $ProjectFile).FullName
$test=Split-Path -Parent $project
$editor=(Get-Item -LiteralPath $UnrealEditor).FullName
$audio=(Get-Item -LiteralPath $Soundtrack).FullName
if ((Get-FileHash -Algorithm SHA256 -LiteralPath $audio).Hash -ne '986cc77f1667d71d8a59c4c24d4d0e75c56959c3cb0af730c8ac61cb38124919') {throw 'Use the original V4.1 or V5 Omega soundtrack.'}
$meta=(Get-Item -LiteralPath (Join-Path $PSScriptRoot 'Omega.ffmeta')).FullName
$ff=(Get-Command ffmpeg.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$probe=(Get-Command ffprobe.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
if (!$VideosFolder) {throw 'Specify a local VideosFolder.'}
$videos=[IO.Path]::GetFullPath($VideosFolder)
if ([IO.DriveInfo]::new([IO.Path]::GetPathRoot($videos)).AvailableFreeSpace -lt 3GB) {throw 'Allow 3 GB free on the video drive.'}
$stamp=Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$outDir=Join-Path $videos "Blacksite-UHD-$stamp"
New-Item -ItemType Directory -Path $outDir | Out-Null
$logFolder=$outDir
$movie=Join-Path $outDir 'Blacksite-4K.mp4'
$partial=Join-Path $outDir 'incomplete.mp4'
$maps=@('/Engine/Maps/Entry')
$flags='?game=/Script/ParagonWorld.PWFractureMode -game -PWNoCityLife -PWPsychicPreview -PWAjax -PWBlacksiteV4 -windowed -NoSplash'
$enc=$null
try {
    $info=[Diagnostics.ProcessStartInfo]::new()
    $info.FileName=$ff
    $info.UseShellExecute=$false
    $info.CreateNoWindow=$true
    $info.RedirectStandardInput=$true
    $info.RedirectStandardError=$true
    $info.Arguments='-nostdin -v error -n -f rawvideo -pixel_format bgra -video_size 3840x2160 -framerate 30 -i pipe:0 -i "'+$audio+'" -f ffmetadata -i "'+$meta+'" -map 0:v:0 -map 1:a:0 -map_chapters 2 -map_metadata 2 -c:v libx264 -preset veryfast -threads 4 -b:v 36000k -maxrate 50000k -bufsize 80000k -pix_fmt yuv420p -c:a copy -t 180 -movflags +faststart "'+$partial+'"'
    $enc=[Diagnostics.Process]::Start($info)
    $errTask=$enc.StandardError.ReadToEndAsync()
    $buf=[byte[]]::new(1048576)
    $shot=1
    $stream=$enc.StandardInput.BaseStream
    $proof=Join-Path $outDir 'Module-report.txt'
    foreach ($map in $maps) {
        $sessionId=[guid]::NewGuid().ToString('N')
        $gameLog=Join-Path $logFolder "Modular-$stamp-$sessionId.log"
        $launch='"'+$project+'" '+$map+$flags+' -PWUHD -ResX=3840 -ResY=2160 -ForceRes'
        Write-Host "Recording the eight sectors of Blacksite V5. Leave the window open. Alt+F4 cancels."
        $launch+=' -PWRecordOmega -PWTourPipe='+$sessionId+' -NoScreenMessages -nosound -unattended -ExecCmds="r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.ScreenshotDelegate 1,r.HDR.EnableHDROutput 0" -abslog="'+$gameLog+'"'
        Write-Host "Unreal log: $gameLog"
        Write-Host "Saving to $outDir. Leave Unreal open and visible. Alt+F4 cancels."
        $pipe=[IO.Pipes.NamedPipeServerStream]::new(('PWBlacksite-'+$sessionId),[IO.Pipes.PipeDirection]::In,1,[IO.Pipes.PipeTransmissionMode]::Byte,[IO.Pipes.PipeOptions]::Asynchronous,4194304,0)
        $game=$null
        [long]$bytes=0
        try {
            $pending=$pipe.BeginWaitForConnection($null,$null)
            $game=Start-Process -FilePath $editor -ArgumentList $launch -WorkingDirectory $test -PassThru
            $deadline=[datetime]::UtcNow.AddMinutes(30)
            while (!$pending.AsyncWaitHandle.WaitOne(250)) {
                if ($game.HasExited -or [datetime]::UtcNow -gt $deadline) {
                    if (Test-Path -LiteralPath $gameLog) {Select-String -LiteralPath $gameLog -Pattern 'Blacksite V5|Failed to load|Error:' | Select-Object -Last 12 | ForEach-Object {Write-Host $_.Line}}
                    throw "No capture connection. Check $gameLog"
                }
            }
            $pipe.EndWaitForConnection($pending)
            Write-Host 'V5 modular level and cameras ready. Warming up...'
            while ($true) {
                $read=$pipe.ReadAsync($buf,0,$buf.Length)
                if (!$read.Wait(180000)) {throw 'Unreal stopped sending frames for three minutes.'}
                $n=$read.Result
                if (!$n) {break}
                if ($bytes + $n -gt 179159040000L) {throw 'Unexpected extra frame data.'}
                $stream.Write($buf,0,$n)
                $bytes+=$n
                if ($bytes -ge 7464960000L*$shot) {Write-Host "Finished camera $shot / 24"; $shot++}
            }
        } finally {
            $pipe.Dispose()
            if ($game -and !$game.WaitForExit(15000)) {
                Write-Host 'Please close the preview with Alt+F4 to release its asset links.'
                throw 'Unreal did not exit. Leave the checkout intact until closed.'
            }
        }
        if ($bytes -ne 179159040000L -or $game.ExitCode -ne 0) {throw "Incomplete pass for $map ($bytes bytes). See $gameLog"}
        $native=Select-String -LiteralPath $gameLog -SimpleMatch "Blacksite V5 assembled " | Select-Object -First 1
        if (!$native) {throw "Missing modular build confirmation for $map. See $gameLog"}
        Select-String -LiteralPath $gameLog -Pattern 'Blacksite V5 assembled|V5 module |Omega5 V5.1 utilities|V5 clearance|Omega5 fitout|Omega5 utility' | ForEach-Object {$_.Line} | Set-Content -LiteralPath $proof
    }
} finally {
    if ($enc) {
        $enc.StandardInput.Close()
        $enc.WaitForExit()
        if ($errTask.Result) {Write-Warning $errTask.Result}
    }
}
if ($enc.ExitCode -ne 0 -or $shot -ne 25) {throw 'Encoder stopped early.'}
Write-Host 'Checking video and audio...'
$stats=& $ff -v error -xerror -i $partial -map 0:v:0 -map 0:a:0 -progress pipe:1 -f null -
if ($LASTEXITCODE -ne 0 -or $stats -notcontains 'frame=5400') {throw 'Movie validation failed.'}
$json = & $probe -v error -show_streams -show_chapters -of json $partial
if ($LASTEXITCODE) {throw 'Probe failed.'}
$report = ($json -join [Environment]::NewLine) | ConvertFrom-Json
$video = $report.streams | Where-Object codec_type -eq video
$sound = $report.streams | Where-Object codec_type -eq audio
if ($video.width -ne 3840 -or $video.height -ne 2160 -or $video.avg_frame_rate -ne '30/1' -or $video.nb_frames -ne 5400 -or [double]$video.duration -ne 180 -or $sound.channels -ne 2 -or [math]::Abs([double]$sound.duration-180) -gt .1 -or $report.chapters.Count -ne 8) {throw 'UHD stream or chapter mismatch.'}
$json | Set-Content (Join-Path $outDir 'Media.json')
Move-Item -LiteralPath $partial -Destination $movie
Write-Host "Verified movie $movie"
