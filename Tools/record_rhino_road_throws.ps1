$ErrorActionPreference = 'Stop'
$ProjectDir = 'C:\Users\ASUS\spiderbench-ue'
$ProjectFile = Join-Path $ProjectDir 'Spiderbench.uproject'
$Editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'
$Ffmpeg = (Get-Command ffmpeg -ErrorAction Stop).Source
$LogDir = Join-Path $ProjectDir 'Saved\Logs'
$RecordDir = Join-Path $ProjectDir 'Saved\Recordings'
New-Item -ItemType Directory -Force -Path $LogDir, $RecordDir | Out-Null
$LogPath = Join-Path $LogDir 'rhino_road_throws.log'
$VideoPath = Join-Path $RecordDir 'rhino_road_throws.mp4'
Remove-Item -LiteralPath $LogPath -Force -ErrorAction SilentlyContinue
$Game = Start-Process -FilePath $Editor -WorkingDirectory $ProjectDir -PassThru -ArgumentList @(
    $ProjectFile, '-game', '-windowed', '-ResX=1600', '-ResY=900', '-BossNow',
    '-BossTest', '-AutoShots', '-AutoShotEvery=5', '-AutoQuit=140', "-abslog=$LogPath"
)
$Capture = $null
try {
    $RampageSeen = $false
    while (-not $Game.HasExited -and -not $RampageSeen) {
        Start-Sleep -Milliseconds 500
        if (Test-Path -LiteralPath $LogPath) {
            $RampageSeen = [bool](Select-String -LiteralPath $LogPath -SimpleMatch 'SB_FIGHT state Calm -> Rampage' -Quiet)
        }
    }
    if (-not $RampageSeen) { throw 'Game exited before the rampage log marker appeared.' }
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = $Ffmpeg
    $psi.Arguments = '-hide_banner -y -f lavfi -i "gfxcapture=window_title=^Spiderbench:capture_cursor=0:max_framerate=30,hwdownload,format=bgra" -c:v libx264 -preset veryfast -crf 21 -pix_fmt yuv420p "' + $VideoPath + '"'
    $psi.UseShellExecute = $false
    $psi.RedirectStandardInput = $true
    $psi.CreateNoWindow = $true
    $Capture = New-Object System.Diagnostics.Process
    $Capture.StartInfo = $psi
    if (-not $Capture.Start()) { throw 'Could not start ffmpeg capture.' }
    while (-not $Game.HasExited) { Start-Sleep -Seconds 1 }
}
finally {
    if ($Capture -and -not $Capture.HasExited) {
        $Capture.StandardInput.WriteLine('q')
        $Capture.WaitForExit()
    }
}
Write-Output "Game exit code: $($Game.ExitCode)"
Write-Output "Log: $LogPath"
Write-Output "Video: $VideoPath"
