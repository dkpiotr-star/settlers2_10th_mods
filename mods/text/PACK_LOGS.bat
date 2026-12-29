@echo off
rem Packs the logs of all games played with this copy into one ZIP in this folder. Changes and sends nothing.
setlocal
set "S2DIR=%~dp0"
powershell -NoProfile -Command "$ErrorActionPreference='Stop'; $d=$env:S2DIR; $n='S2_logs_'+(Get-Date -Format 'yyyyMMdd_HHmmss'); $t=Join-Path $env:TEMP $n; [void](New-Item -ItemType Directory $t); $k=0; if (Test-Path -LiteralPath ($d+'ai_logs')) { foreach ($f in Get-ChildItem -LiteralPath ($d+'ai_logs') -Filter *.txt) { Copy-Item -LiteralPath $f.FullName $t; $k++ } }; foreach ($f in 's2mods.log','s2mods.ini') { if (Test-Path -LiteralPath ($d+$f)) { Copy-Item -LiteralPath ($d+$f) $t } }; if ($k -eq 0) { Write-Host 'No logs yet. Play a game first.'; exit 1 }; $z=$d+$n+'.zip'; Add-Type -AssemblyName System.IO.Compression.FileSystem; [IO.Compression.ZipFile]::CreateFromDirectory($t,$z); Write-Host ('Ready: '+$z); Start-Process explorer.exe ('/select,\"'+$z+'\"')"
pause
