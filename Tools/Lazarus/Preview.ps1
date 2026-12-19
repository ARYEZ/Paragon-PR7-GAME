#requires -Version 5.1
[CmdletBinding()]
param(
    [ValidateSet('Prepare','Check','Play')][string]$Mode='Play',
    [string]$Kit,
    [string]$EngineRoot=(Join-Path $env:ProgramFiles 'Epic Games\UE_5.8')
)
$ErrorActionPreference='Stop'
$root=(Get-Item -LiteralPath (Join-Path $PSScriptRoot '..\..')).FullName
$project=(Get-Item -LiteralPath (Join-Path $root 'ParagonWorld.uproject')).FullName
$editor=(Get-Item -LiteralPath (Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor.exe')).FullName
$saved=Join-Path $root 'Saved'
$kitFolder=Join-Path $saved 'Lazarus01'
$content=Get-Item -LiteralPath (Join-Path $root 'Content')
if ($content.Attributes -band [IO.FileAttributes]::ReparsePoint) {throw 'Preview requires its own Content root.'}
if (Test-Path -LiteralPath $saved) {
    if ((Get-Item -LiteralPath $saved).Attributes -band [IO.FileAttributes]::ReparsePoint) {throw 'Use independent preview Saved data.'}
}
$branch=git -C $root branch --show-current
if ($LASTEXITCODE -or ($branch -and $branch -notlike 'codex/lazarus*')) {throw 'Use a dedicated detached checkout at the requested Lazarus revision.'}
function Invoke-LazarusEditor([string]$options) {
    $proc=Start-Process -FilePath $editor -ArgumentList ('"'+$project+'" '+$options) -WorkingDirectory $root -PassThru -Wait
    if ($proc.ExitCode -ne 0) {throw "Unreal returned $($proc.ExitCode). Inspect the local preview log."}
}
if ($Mode -eq 'Prepare') {
    if (Test-Path -LiteralPath (Join-Path $content.FullName 'PWLazarus01')) {throw 'Use a fresh preview. No overwrite.'}
    if ($Kit) {
        if ((Get-FileHash -Algorithm SHA256 -LiteralPath $Kit).Hash -ne 'eef7bef74dc9858643c667dd661d74159b3b2ea628762b3426f165e8d208cd2f') {throw 'Wrong or incomplete Lazarus 01 archive.'}
        if (Test-Path -LiteralPath $kitFolder) {throw 'Kit folder already present. Omit -Kit to use it.'}
        Expand-Archive -LiteralPath $Kit -DestinationPath $saved
    }
    if (!(Test-Path -LiteralPath (Join-Path $kitFolder 'Institute.bin'))) {throw 'Provide the private Lazarus 01 archive with -Kit.'}
    $build=Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
    & $build ParagonWorldEditor Win64 Development "-Project=$project" -WaitMutex
    if ($LASTEXITCODE) {throw 'Preview build failed.'}
    $script=Join-Path $PSScriptRoot 'Prepare.py'
    Invoke-LazarusEditor ('/Engine/Maps/Entry -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -NoSplash -ExecutePythonScript="'+$script+'"')
    if (!(Test-Path -LiteralPath (Join-Path $kitFolder 'LocalCandidates.txt'))) {throw 'Preparation did not finish. Check the preview log.'}
    Write-Host 'Prepared. Inspect local mesh candidates, then run Check.'
    return
}
if (!(Test-Path -LiteralPath (Join-Path $kitFolder 'LocalCandidates.txt'))) {throw 'Prepare this checkout first.'}
$options='/Engine/Maps/Entry?game=/Script/ParagonWorld.PWLazarusMode -game -PWNoCityLife -PWLazarus -windowed -NoSplash'
if ($Mode -eq 'Check') {
    if (Test-Path -LiteralPath (Join-Path $saved 'SelfTest')) {throw 'Preserve the previous test report before checking again.'}
    $options+=' -PWSelfTest -unattended'
}
Invoke-LazarusEditor $options
if ($Mode -eq 'Check') {Get-Content -LiteralPath (Join-Path $saved 'SelfTest\report.txt')}
