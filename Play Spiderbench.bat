@echo off
rem Starts Spiderbench as a standalone game window (no editor). Any Spiderbench game window still open is closed first,
rem so the window you play is always the latest build (the editor and other Unreal projects are left alone).
rem The build time shows bottom-left in the game. Add -NoLimbPhysics after -windowed to compare without the physics body layer.
powershell -NoProfile -Command "Get-CimInstance Win32_Process | Where-Object { $_.Name -like 'UnrealEditor*' -and $_.CommandLine -like '*Spiderbench.uproject*' -and $_.CommandLine -like '* -game*' } | ForEach-Object { Stop-Process -Id $_.ProcessId -Force }"
start "" "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0Spiderbench.uproject" -game -windowed -ResX=1600 -ResY=900
