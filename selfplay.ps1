# selfplay.ps1 - let the engine play itself over UCI and print the moves.
#   .\selfplay.ps1                   # 200 ms per move, up to 120 plies
#   .\selfplay.ps1 -MoveTime 1000    # 1 second per move
#   .\selfplay.ps1 -MaxPlies 40      # stop after 40 half-moves
#
# Note: keep this file ASCII. Windows PowerShell 5.1 reads .ps1 as ANSI
# unless the file has a UTF-8 BOM, so non-ASCII string literals fail to parse.
param(
    [int]$MoveTime = 200,
    [int]$MaxPlies = 120,
    [string]$Engine = ".\engine.exe",
    [switch]$Pgn          # run topgn.py and print the PGN instead of the move list
)

if (-not (Test-Path $Engine)) { Write-Error "$Engine not found - run .\build.ps1 first"; exit 1 }

$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName               = (Resolve-Path $Engine).Path
$psi.RedirectStandardInput  = $true
$psi.RedirectStandardOutput = $true
$psi.UseShellExecute        = $false
$proc = [System.Diagnostics.Process]::Start($psi)

function Send([string]$s) { $proc.StandardInput.WriteLine($s) }

# Read stdout until a bestmove line shows up, return just the move.
function Get-BestMove {
    while ($true) {
        $line = $proc.StandardOutput.ReadLine()
        if ($null -eq $line) { return $null }
        if ($line -like "bestmove *") { return ($line -split '\s+')[1] }
    }
}

# PowerShell prefixes a BOM to the first write into the child's stdin,
# so send an empty line first and let the BOM land on that instead.
Send ""
Send "uci"; Send "isready"; Send "ucinewgame"

$moves  = @()
$reason = "reached the ply limit"

for ($ply = 0; $ply -lt $MaxPlies; $ply++) {
    $suffix = ""
    if ($moves.Count) { $suffix = " moves " + ($moves -join ' ') }
    Send ("position startpos" + $suffix)
    Send "go movetime $MoveTime"

    $best = Get-BestMove
    # No legal moves left - checkmate or stalemate. The engine reports this
    # as "(none)"; a1a1/0000 are kept as fallbacks for older builds.
    if ($null -eq $best -or $best -eq "(none)" -or $best -eq "a1a1" -or $best -eq "0000") {
        $reason = "game over - no legal moves (checkmate or stalemate)"
        break
    }

    $moves += $best
    $side   = if ($ply % 2 -eq 0) { "White" } else { "Black" }
    $moveNo = [math]::Floor($ply / 2) + 1
    # Write-Host, not output: the pipeline carries only the move list, so
    # `.\selfplay.ps1 | python topgn.py` gets clean input.
    Write-Host ("{0,3}. {1,-5} {2}" -f $moveNo, $side, $best)
}

Send "quit"
$proc.WaitForExit(3000) | Out-Null

Write-Host ""
Write-Host "Finished: $reason  ($($moves.Count) plies)"
Write-Host ""

if ($Pgn) {
    if (-not (Get-Command python -ErrorAction SilentlyContinue)) {
        Write-Error "python not found - run without -Pgn to get the plain move list"
        exit 1
    }
    $converter = Join-Path $PSScriptRoot "topgn.py"
    if (-not (Test-Path $converter)) { Write-Error "$converter not found"; exit 1 }
    # Pass the moves as arguments rather than piping: no stdin encoding, no BOM.
    & python $converter @moves
} else {
    Write-Host "Pipe into 'python topgn.py', or re-run with -Pgn, to get a PGN."
    Write-Host ""
    $moves -join ' '
}
