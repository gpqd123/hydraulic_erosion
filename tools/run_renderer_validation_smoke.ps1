[CmdletBinding()]
param(
    [ValidateSet("Debug")]
    [string]$Configuration = "Debug",

    [ValidateRange(1, 100000)]
    [int]$Frames = 240,

    [string]$OutputDirectory = ""
)

$ErrorActionPreference = "Stop"
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$binaryDirectory = Join-Path $projectRoot "build\vs2022\runtime\bin\$Configuration"
$executable = Join-Path $binaryDirectory "hydraulic_erosion.exe"

if (-not (Test-Path -LiteralPath $executable -PathType Leaf)) {
    throw "Renderer is missing: $executable. Build the Debug preset first."
}
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = Get-Date -Format "yyyyMMdd_HHmmss"
    $OutputDirectory = Join-Path $projectRoot "results\renderer_validation_$stamp"
} elseif (-not [System.IO.Path]::IsPathRooted($OutputDirectory)) {
    $OutputDirectory = Join-Path $projectRoot $OutputDirectory
}
if (Test-Path -LiteralPath $OutputDirectory) {
    $existing = Get-ChildItem -LiteralPath $OutputDirectory -Force
    if ($existing.Count -ne 0) {
        throw "Refusing to overwrite non-empty output directory: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

$stdoutPath = Join-Path $OutputDirectory "stdout.txt"
$stderrPath = Join-Path $OutputDirectory "stderr.txt"
$summaryPath = Join-Path $OutputDirectory "SUMMARY.txt"
$start = Get-Date
$env:HYDRAULIC_EROSION_SMOKE_FRAMES = [string]$Frames
try {
    $process = Start-Process `
        -FilePath $executable `
        -WorkingDirectory $binaryDirectory `
        -WindowStyle Hidden `
        -Wait `
        -PassThru `
        -RedirectStandardOutput $stdoutPath `
        -RedirectStandardError $stderrPath
} finally {
    Remove-Item Env:HYDRAULIC_EROSION_SMOKE_FRAMES -ErrorAction SilentlyContinue
}
$end = Get-Date

$diagnosticPattern = '\[ERROR: Validation\]|Validation Error|VUID-'
$diagnostics = @(
    Select-String -LiteralPath $stdoutPath, $stderrPath -Pattern $diagnosticPattern
)
$summary = @(
    "Renderer validation smoke"
    "Start (ISO 8601): $($start.ToString('o'))"
    "End (ISO 8601): $($end.ToString('o'))"
    "Executable: $executable"
    "Working directory: $binaryDirectory"
    "Requested frames: $Frames"
    "Exit code: $($process.ExitCode)"
    "Validation error matches: $($diagnostics.Count)"
    "Acceptance: exit code 0 and zero validation error matches"
)
$summary | Set-Content -LiteralPath $summaryPath -Encoding UTF8

Get-Content -LiteralPath $summaryPath
if ($process.ExitCode -ne 0) {
    throw "Renderer exited with code $($process.ExitCode); see $OutputDirectory"
}
if ($diagnostics.Count -ne 0) {
    $diagnostics | ForEach-Object { Write-Error $_.Line }
    throw "Renderer produced $($diagnostics.Count) Vulkan validation error(s); see $OutputDirectory"
}

Write-Host "Renderer validation smoke passed: $OutputDirectory"

