# match.ps1 - play two engine builds against each other with fastchess and report the Elo difference.
#   .\match.ps1                                  # bin\new.exe vs bin\base.exe, SPRT [0, 10]
#   .\match.ps1 -New bin\killers.exe             # test a specific build against base
#   .\match.ps1 -Games 100 -NoSprt               # fixed number of games instead of SPRT
#   .\match.ps1 -Tc 20+0.2                       # longer time control
#
# Workflow: build the current code as bin\base.exe, change the engine, build it as bin\new.exe,
# run this script. If new wins, commit and copy new.exe over base.exe.
#
# Note: keep this file ASCII. Windows PowerShell 5.1 reads .ps1 as ANSI
# unless the file has a UTF-8 BOM, so non-ASCII string literals fail to parse.
param(
    [string]$New       = "bin\new.exe",
    [string]$Base      = "bin\base.exe",
    [string]$Tc        = "8+0.08",
    [int]$Games        = 2000,          # upper bound; SPRT usually stops much earlier
    [int]$Concurrency  = [Math]::Max(1, [Environment]::ProcessorCount / 2),
    [string]$Book      = "books\openings.epd",
    [string]$Fastchess = "..\fastchess-windows-x86-64\fastchess-windows-x86-64\fastchess.exe",
    [switch]$NoSprt
)

foreach ($f in @($New, $Base, $Book, $Fastchess)) {
    if (-not (Test-Path $f)) { Write-Error "$f not found"; exit 1 }
}

$newName  = [IO.Path]::GetFileNameWithoutExtension($New)
$baseName = [IO.Path]::GetFileNameWithoutExtension($Base)
if ($newName -eq $baseName) { $newName = "$newName-new" }

New-Item -ItemType Directory -Force "matches" | Out-Null
$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$pgn   = "matches\$newName-vs-$baseName-$stamp.pgn"

# -repeat plays every opening twice with colors swapped, so rounds = games / 2.
$fcArgs = @(
    "-engine", "cmd=$((Resolve-Path $New).Path)",  "name=$newName",
    "-engine", "cmd=$((Resolve-Path $Base).Path)", "name=$baseName",
    "-each", "tc=$Tc", "proto=uci",
    "-openings", "file=$Book", "format=epd", "order=random",
    "-rounds", [Math]::Ceiling($Games / 2), "-games", "2", "-repeat",
    "-concurrency", $Concurrency,
    "-recover",
    "-pgnout", "file=$pgn",
    # fastchess autosaves the match state for resuming; keep it out of the repo root
    "-config", "outname=matches\config.json"
)
if (-not $NoSprt) {
    # H0: new is no better than base. H1: new is at least 10 Elo better.
    $fcArgs += @("-sprt", "elo0=0", "elo1=10", "alpha=0.05", "beta=0.05")
}

Write-Host "$newName vs $baseName  tc=$Tc  concurrency=$Concurrency  book=$Book"
Write-Host "games are saved to $pgn"
Write-Host ""
& $Fastchess @fcArgs
