#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ProjectFile,
    [string]$UnrealEditor='C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe',
    [string]$VideosFolder=[Environment]::GetFolderPath('MyVideos')
)
$ErrorActionPreference='Stop'
$project=(Get-Item -LiteralPath $ProjectFile).FullName
$test=Split-Path -Parent $project
$editor=(Get-Item -LiteralPath $UnrealEditor).FullName
$audio=(Get-Item -LiteralPath (Join-Path $test 'Saved\Lazarus01\LazarusScore.wav')).FullName
if ((Get-FileHash -Algorithm SHA256 -LiteralPath $audio).Hash -ne 'e463403d4c94997d9b3fcbb539cbdefa611cfce9cdbb11041af9540a95044a61') {throw 'Need the Lazarus 01 stereo track.'}
$meta=(Get-Item -LiteralPath (Join-Path $PSScriptRoot 'Lazarus.ffmeta')).FullName
$ff=(Get-Command ffmpeg.exe -CommandType Application -ErrorAction Stop | Select-Object -First 1).Source
$probe=(Get-Command ffprobe.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1).Source
if (!$VideosFolder) {throw 'Specify a local VideosFolder.'}
$videos=[IO.Path]::GetFullPath($VideosFolder)
if ([IO.DriveInfo]::new([IO.Path]::GetPathRoot($videos)).AvailableFreeSpace -lt 3221225472) {throw 'Allow 3 GB free on the video drive.'}
$stamp=Get-Date -Format 'yyyyMMdd-HHmmss-fff'
$outDir=Join-Path $videos "Lazarus-UHD-$stamp"
New-Item -ItemType Directory -Path $outDir | Out-Null
$logFolder=$outDir
$movie=Join-Path $outDir 'Lazarus-4K.mp4'
$partial=Join-Path $outDir 'incomplete.mp4'
$maps=@('/Engine/Maps/Entry')
$flags='?game=/Script/ParagonWorld.PWLazarusMode -game -PWNoCityLife -PWLazarus -windowed -NoSplash'
$enc=$null
try {
    $info=[Diagnostics.ProcessStartInfo]::new()
    $info.FileName=$ff
    $info.UseShellExecute=$false
    $info.CreateNoWindow=$true
    $info.RedirectStandardInput=$true
    $info.RedirectStandardError=$true
    $info.Arguments='-nostdin -v error -n -f rawvideo -pixel_format bgra -video_size 3840x2160 -framerate 30 -i pipe:0 -i "'+$audio+'" -f ffmetadata -i "'+$meta+'" -map 0:v:0 -map 1:a:0 -map_chapters 2 -map_metadata 2 -c:v libx264 -preset veryfast -threads 4 -b:v 36000k -maxrate 50000k -bufsize 80000k -vf scale=out_color_matrix=bt709 -x264-params colorprim=bt709:transfer=bt709:colormatrix=bt709 -pix_fmt yuv420p -colorspace bt709 -color_primaries bt709 -color_trc bt709 -c:a aac -b:a 192k -t 180 -movflags +faststart "'+$partial+'"'
    # Windows PowerShell can prefix raw BGRA with an encoding preamble.
    $oldEncoding=[Console]::InputEncoding
    try {
        $plain=[Text.UTF8Encoding]::new($false)
        [Console]::InputEncoding=$plain
        if ($info.PSObject.Properties['StandardInputEncoding']) { $info.StandardInputEncoding=$plain }
        $enc=[Diagnostics.Process]::Start($info)
    } finally {
        [Console]::InputEncoding=$oldEncoding
    }
    $errTask=$enc.StandardError.ReadToEndAsync()
    $buf=[byte[]]::new(1048576)
    $shot=1
    $stream=$enc.StandardInput.BaseStream
    $proof=Join-Path $outDir 'Module-report.txt'
    foreach ($map in $maps) {
        $sessionId=[guid]::NewGuid().ToString('N')
        $gameLog=Join-Path $logFolder "Lazarus-$stamp-$sessionId.log"
        $launch='"'+$project+'" '+$map+$flags+' -ResX=3840 -ResY=2160 -ForceRes'
        Write-Host "Recording the nine rooms of Lazarus. Leave the window open. Alt+F4 cancels."
        $launch+=' -PWRecordLazarus -PWTourPipe='+$sessionId+' -NoScreenMessages -nosound -unattended -ExecCmds="r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,r.ScreenshotDelegate 1,r.HDR.EnableHDROutput 0" -abslog="'+$gameLog+'"'
        Write-Host "Unreal log: $gameLog"
        Write-Host "Saving to $outDir. Leave Unreal open and visible. Alt+F4 cancels."
        $pipe=[IO.Pipes.NamedPipeServerStream]::new(('PWLazarus-'+$sessionId),[IO.Pipes.PipeDirection]::In,1,[IO.Pipes.PipeTransmissionMode]::Byte,[IO.Pipes.PipeOptions]::Asynchronous,4194304,0)
        $game=$null
        [long]$bytes=0
        try {
            $pending=$pipe.BeginWaitForConnection($null,$null)
            $game=Start-Process -FilePath $editor -ArgumentList $launch -WorkingDirectory $test -PassThru
            $deadline=[datetime]::UtcNow.AddMinutes(30)
            while (!$pending.AsyncWaitHandle.WaitOne(250)) {
                if ($game.HasExited -or [datetime]::UtcNow -gt $deadline) {
                    if (Test-Path -LiteralPath $gameLog) {Select-String -LiteralPath $gameLog -Pattern 'Lazarus 01|Failed to load|Error:' | Select-Object -Last 12 | ForEach-Object {Write-Host $_.Line}}
                    throw "No capture connection. Check $gameLog"
                }
            }
            $pipe.EndWaitForConnection($pending)
            Write-Host 'Lazarus level and cameras ready. Warming up...'
            while ($true) {
                $read=$pipe.ReadAsync($buf,0,$buf.Length)
                if (!$read.Wait(180000)) {throw 'Unreal stopped sending frames for three minutes.'}
                $n=$read.Result
                if (!$n) {break}
                if ($bytes + $n -gt 179159040000) {throw 'Unexpected extra frame data.'}
                $stream.Write($buf,0,$n)
                $bytes+=$n
                if ($bytes -ge 9953280000*$shot) {Write-Host "Finished camera $shot / 18"; $shot++}
            }
        } finally {
            $pipe.Dispose()
            if ($game -and !$game.WaitForExit(15000)) {
                Write-Host 'Please close the preview with Alt+F4 to release its asset links.'
                throw 'Unreal did not exit. Leave the checkout intact until closed.'
            }
        }
        if ($bytes -ne 179159040000 -or $game.ExitCode -ne 0) {throw "Incomplete pass for $map ($bytes bytes). See $gameLog"}
        $native=Select-String -LiteralPath $gameLog -SimpleMatch "Lazarus 01 ready=1 props=18/18" | Select-Object -First 1
        if (!$native) {throw "Missing modular build confirmation for $map. See $gameLog"}
        Select-String -LiteralPath $gameLog -Pattern 'Lazarus 01 ready|Lazarus installed|Lazarus tour' | ForEach-Object {$_.Line} | Set-Content -LiteralPath $proof
    }
} finally {
    if ($enc) {
        $enc.StandardInput.Close()
        $enc.WaitForExit()
        if ($errTask.Result) {Write-Warning $errTask.Result}
    }
}
if ($enc.ExitCode -ne 0 -or $shot -ne 19) {throw 'Encoder stopped early.'}
Write-Host 'Checking video and audio...'
$stats=& $ff -v error -xerror -i $partial -map 0:v:0 -map 0:a:0 -progress "pipe:1" -f null "-"
if ($LASTEXITCODE -ne 0 -or $stats -notcontains 'frame=5400') {throw 'Movie validation failed.'}
if ($probe) {
$json = & $probe -v error -show_streams -show_chapters -of json $partial
if ($LASTEXITCODE) {throw 'Probe failed.'}
$report = ($json -join [Environment]::NewLine) | ConvertFrom-Json
$video = $report.streams | Where-Object codec_type -eq video
$sound = $report.streams | Where-Object codec_type -eq audio
if ($video.width -ne 3840 -or $video.height -ne 2160 -or $video.avg_frame_rate -ne '30/1' -or $video.nb_frames -ne 5400 -or [double]$video.duration -ne 180 -or $sound.channels -ne 2 -or [math]::Abs([double]$sound.duration-180) -gt .1 -or $video.color_transfer -ne 'bt709' -or $report.chapters.Count -ne 9) {throw 'UHD stream or chapter mismatch.'}
$json | Set-Content (Join-Path $outDir 'Media.json')
} else {
    # The full decode and frame count above are required in both cases.
    $inspect=[Diagnostics.ProcessStartInfo]::new()
    $inspect.FileName=$ff
    $inspect.UseShellExecute=$false
    $inspect.RedirectStandardError=$true
    $inspect.Arguments='-hide_banner -i "'+$partial+'" -frames:v 1 -f null -'
    $check=[Diagnostics.Process]::Start($inspect)
    $header=$check.StandardError.ReadToEnd()
    $check.WaitForExit()
    $header | Set-Content (Join-Path $outDir 'Media.txt')
    $source=($header -split 'Stream mapping:')[0]
    if ($check.ExitCode -or $source -notmatch 'Duration: 00:03:00\.0' -or
        $source -notmatch 'Video: .*bt709.*3840x2160.*30 fps' -or
        $source -notmatch 'Audio: .*stereo' -or [regex]::Matches($source,'Chapter #0:').Count -ne 9) {
        throw 'Check duration, SDR, resolution, frame rate, stereo and chapters.'
    }
}
foreach ($sec in 6,46,106,166) {
    $sample=Join-Path $outDir "check-$sec.rgb"
    & $ff -loglevel error -n -ss $sec -i $partial -frames:v 1 -vf 'scale=1:1,format=rgb24' -f rawvideo $sample
    if ($LASTEXITCODE) { throw 'Colour sample failed.' }
    $rgb=[IO.File]::ReadAllBytes($sample)
    if ($rgb.Length -ne 3 -or ($rgb[0] -gt 230 -and $rgb[0] -gt 1.35*[math]::Max([int]$rgb[1],[int]$rgb[2])) -or
        ($rgb[0]+$rgb[1]+$rgb[2] -lt 6)) { throw "Inspect colour or exposure near $sec seconds before accepting." }
}
Move-Item -LiteralPath $partial -Destination $movie
Write-Host "Stream checks complete. Review assets, colour and sound in $movie"
