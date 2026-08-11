[CmdletBinding()]
param(
    [ValidateSet("Release", "Debug")]
    [string]$Configuration = "Release",

    [ValidateRange(1, 1000)]
    [int]$Repetitions = 10,

    [ValidateRange(0, 100)]
    [int]$Warmup = 2,

    [string]$OutputDirectory = ""
)

$ErrorActionPreference = "Stop"
$projectRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$binaryDirectory = Join-Path $projectRoot "build\vs2022\runtime\bin\$Configuration"
$cpuExecutable = Join-Path $binaryDirectory "erosion_cpu_benchmark.exe"
$gpuExecutable = Join-Path $binaryDirectory "erosion_gpu_benchmark.exe"
$shaderPath = Join-Path $binaryDirectory "shaders\erosion_deterministic.comp.spv"

if (-not (Test-Path -LiteralPath $cpuExecutable -PathType Leaf)) {
    throw "CPU benchmark is missing: $cpuExecutable. Build the $Configuration preset first."
}
if (-not (Test-Path -LiteralPath $gpuExecutable -PathType Leaf)) {
    throw "GPU benchmark is missing: $gpuExecutable. Build the $Configuration preset first."
}
if (-not (Test-Path -LiteralPath $shaderPath -PathType Leaf)) {
    throw "GPU shader is missing: $shaderPath. Build the Shaders target first."
}

if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $stamp = Get-Date -Format "yyyyMMdd_HHmmss"
    $OutputDirectory = Join-Path $projectRoot "results\experiment_$stamp"
} elseif (-not [System.IO.Path]::IsPathRooted($OutputDirectory)) {
    $OutputDirectory = Join-Path $projectRoot $OutputDirectory
}

if (Test-Path -LiteralPath $OutputDirectory) {
    $existing = Get-ChildItem -LiteralPath $OutputDirectory -Force
    if ($existing.Count -ne 0) {
        throw "Refusing to overwrite non-empty result directory: $OutputDirectory"
    }
} else {
    New-Item -ItemType Directory -Path $OutputDirectory | Out-Null
}

$metadataPath = Join-Path $OutputDirectory "ENVIRONMENT.txt"
$commandLogPath = Join-Path $OutputDirectory "COMMANDS.txt"
$metadata = @(
    "Experiment start (ISO 8601): $((Get-Date).ToString('o'))"
    "Configuration: $Configuration"
    "Repetitions: $Repetitions"
    "Warm-up repetitions: $Warmup"
    "Computer: $env:COMPUTERNAME"
    "OS: $([System.Environment]::OSVersion.VersionString)"
    "Processor architecture: $env:PROCESSOR_ARCHITECTURE"
    "Processor identifier: $env:PROCESSOR_IDENTIFIER"
    "Logical processors: $env:NUMBER_OF_PROCESSORS"
    "VULKAN_SDK: $env:VULKAN_SDK"
)
$metadata | Set-Content -LiteralPath $metadataPath -Encoding UTF8

try {
    $processor = Get-CimInstance Win32_Processor | Select-Object -First 1
    $computer = Get-CimInstance Win32_ComputerSystem
    $operatingSystem = Get-CimInstance Win32_OperatingSystem
    @(
        "CPU name: $($processor.Name)"
        "CPU physical/logical cores: $($processor.NumberOfCores) / $($processor.NumberOfLogicalProcessors)"
        "System manufacturer/model: $($computer.Manufacturer) / $($computer.Model)"
        "Physical memory bytes: $($computer.TotalPhysicalMemory)"
        "OS caption/version/build: $($operatingSystem.Caption) / $($operatingSystem.Version) / $($operatingSystem.BuildNumber)"
    ) | Add-Content -LiteralPath $metadataPath
} catch {
    "Detailed CIM hardware capture unavailable: $($_.Exception.Message)" | Add-Content -LiteralPath $metadataPath
}

$powerConfig = Get-Command powercfg -ErrorAction SilentlyContinue
if ($null -ne $powerConfig) {
    "Active power scheme:" | Add-Content -LiteralPath $metadataPath
    (& $powerConfig.Source /getactivescheme 2>&1) | Add-Content -LiteralPath $metadataPath
}

$gitCommand = Get-Command git -ErrorAction SilentlyContinue
if ($null -ne $gitCommand) {
    Push-Location $projectRoot
    try {
        $revision = & $gitCommand.Source rev-parse --verify HEAD 2>$null
        if ($LASTEXITCODE -eq 0) {
            "Git revision: $revision" | Add-Content -LiteralPath $metadataPath
        } else {
            "Git revision: unavailable (no valid commit in this project copy)" | Add-Content -LiteralPath $metadataPath
        }
    } finally {
        Pop-Location
    }
}

# Preserve a source snapshot identifier even when the supplied project copy has no
# usable Git history. Generated build trees and result directories are excluded.
$sourceHashPath = Join-Path $OutputDirectory "SOURCE_SHA256.txt"
$sourceFiles = @(
    Get-Item -LiteralPath (Join-Path $projectRoot "CMakeLists.txt"), (Join-Path $projectRoot "CMakePresets.json"), (Join-Path $projectRoot "README.md")
    Get-ChildItem -LiteralPath (Join-Path $projectRoot "src"), (Join-Path $projectRoot "shared"), (Join-Path $projectRoot "benchmarks"), (Join-Path $projectRoot "tools") -Recurse -File
    Get-ChildItem -LiteralPath (Join-Path $projectRoot "shaders") -File | Where-Object { $_.Extension -ne ".spv" }
)
$sourceFiles = $sourceFiles | Sort-Object FullName -Unique
$sourceHashes = Get-FileHash -Algorithm SHA256 -LiteralPath $sourceFiles.FullName
$sourceHashes | ForEach-Object {
    $relative = [System.IO.Path]::GetRelativePath($projectRoot, $_.Path).Replace('\', '/')
    "{0}  {1}" -f $_.Hash, $relative
} | Set-Content -LiteralPath $sourceHashPath -Encoding UTF8

$vulkanInfo = Get-Command vulkaninfo -ErrorAction SilentlyContinue
if ($null -ne $vulkanInfo) {
    "" | Add-Content -LiteralPath $metadataPath
    "vulkaninfo --summary:" | Add-Content -LiteralPath $metadataPath
    (& $vulkanInfo.Source --summary 2>&1) | Add-Content -LiteralPath $metadataPath
}

$commandLog = [System.Collections.Generic.List[string]]::new()

function Invoke-RecordedCommand {
    param(
        [Parameter(Mandatory)] [string]$Executable,
        [Parameter(Mandatory)] [string[]]$Arguments
    )
    $display = '"' + $Executable + '" ' + (($Arguments | ForEach-Object {
        if ($_ -match '\s') { '"' + $_ + '"' } else { $_ }
    }) -join ' ')
    $commandLog.Add($display)
    Write-Host $display
    & $Executable @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed with exit code ${LASTEXITCODE}: $display"
    }
}

# CPU interactive-core scaling matrix. These rows answer CPU scaling only; they
# are not mixed with the matched deterministic CPU/GPU comparison.
$cpuConfigurations = @(
    @{ Size = 64;  MaxDroplets = 256;  SpawnRate = 64  },
    @{ Size = 128; MaxDroplets = 1024; SpawnRate = 256 },
    @{ Size = 256; MaxDroplets = 4096; SpawnRate = 1024 }
)
foreach ($cpuCase in $cpuConfigurations) {
    $output = Join-Path $OutputDirectory ("cpu_{0}_{1}.csv" -f $cpuCase.Size, $cpuCase.MaxDroplets)
    Invoke-RecordedCommand $cpuExecutable @(
        "--size", [string]$cpuCase.Size,
        "--steps", "600",
        "--max-droplets", [string]$cpuCase.MaxDroplets,
        "--spawn-rate", [string]$cpuCase.SpawnRate,
        "--terrain-seed", "2026",
        "--simulation-seed", "7391",
        "--warmup", [string]$Warmup,
        "--repetitions", [string]$Repetitions,
        "--output", $output
    )
}

# One-factor-at-a-time sensitivity around the documented balanced defaults.
# These cases support model-behaviour discussion; they are not mixed with the
# three combined workload-scaling rows above.
$sensitivityCases = @(
    @{ Tag = "baseline";          Extra = @() },
    @{ Tag = "capacity_low";      Extra = @("--capacity-factor", "3") },
    @{ Tag = "capacity_high";     Extra = @("--capacity-factor", "9") },
    @{ Tag = "erosion_low";       Extra = @("--erosion-rate", "0.25") },
    @{ Tag = "erosion_high";      Extra = @("--erosion-rate", "0.85") },
    @{ Tag = "deposition_low";    Extra = @("--deposition-rate", "0.02") },
    @{ Tag = "deposition_high";   Extra = @("--deposition-rate", "0.20") },
    @{ Tag = "evaporation_low";   Extra = @("--evaporation-rate", "0.002") },
    @{ Tag = "evaporation_high";  Extra = @("--evaporation-rate", "0.05") },
    @{ Tag = "radius_low";        Extra = @("--erosion-radius", "0.50") },
    @{ Tag = "radius_high";       Extra = @("--erosion-radius", "2.00") }
)
$sensitivityBase = @(
    "--size", "128",
    "--steps", "600",
    "--max-droplets", "1024",
    "--spawn-rate", "256",
    "--terrain-seed", "2026",
    "--simulation-seed", "7391",
    "--warmup", [string]$Warmup,
    "--repetitions", [string]$Repetitions
)
foreach ($sensitivityCase in $sensitivityCases) {
    $output = Join-Path $OutputDirectory ("sensitivity_{0}.csv" -f $sensitivityCase.Tag)
    $arguments = $sensitivityBase + $sensitivityCase.Extra + @("--output", $output)
    Invoke-RecordedCommand -Executable $cpuExecutable -Arguments $arguments
}

# Matched deterministic comparison: first hold droplet work constant while terrain
# transfer size changes, then hold terrain constant while work increases.
$gpuConfigurations = @(
    @{ Size = 32;  Droplets = 64;   Steps = 120; Seed = 77 },
    @{ Size = 64;  Droplets = 64;   Steps = 120; Seed = 1 },
    @{ Size = 64;  Droplets = 64;   Steps = 120; Seed = 77 },
    @{ Size = 64;  Droplets = 64;   Steps = 120; Seed = 2026 },
    @{ Size = 128; Droplets = 64;   Steps = 120; Seed = 77 },
    @{ Size = 256; Droplets = 64;   Steps = 120; Seed = 77 },
    @{ Size = 128; Droplets = 16;   Steps = 120; Seed = 77 },
    @{ Size = 128; Droplets = 256;  Steps = 120; Seed = 77 },
    @{ Size = 128; Droplets = 1024; Steps = 120; Seed = 77 }
)
foreach ($gpuCase in $gpuConfigurations) {
    $output = Join-Path $OutputDirectory ("gpu_{0}_{1}_{2}_seed{3}.csv" -f $gpuCase.Size, $gpuCase.Droplets, $gpuCase.Steps, $gpuCase.Seed)
    $gpuArguments = @(
        "--size", [string]$gpuCase.Size,
        "--droplets", [string]$gpuCase.Droplets,
        "--steps", [string]$gpuCase.Steps,
        "--warmup", [string]$Warmup,
        "--repetitions", [string]$Repetitions,
        "--seed", [string]$gpuCase.Seed,
        "--shader", $shaderPath,
        "--verify",
        "--csv", $output
    )

    # Retain one representative per-cell comparison for the report's spatial
    # error plot. Export happens after timing, so it cannot bias measurements.
    if ($gpuCase.Size -eq 128 -and $gpuCase.Droplets -eq 256 -and $gpuCase.Seed -eq 77) {
        $fieldOutput = Join-Path $OutputDirectory "heightfield_128_256_seed77.csv"
        $gpuArguments += @("--field-csv", $fieldOutput)
    }

    Invoke-RecordedCommand -Executable $gpuExecutable -Arguments $gpuArguments
}

$commandLog | Set-Content -LiteralPath $commandLogPath -Encoding UTF8
"Experiment end (ISO 8601): $((Get-Date).ToString('o'))" | Add-Content -LiteralPath $metadataPath

$rawHashPath = Join-Path $OutputDirectory "RAW_SHA256.txt"
$rawFiles = @(
    Get-ChildItem -LiteralPath $OutputDirectory -File | Where-Object {
        $_.Extension -eq ".csv" -or $_.Name -in @("COMMANDS.txt", "ENVIRONMENT.txt", "SOURCE_SHA256.txt")
    }
)
Get-FileHash -Algorithm SHA256 -LiteralPath $rawFiles.FullName | Sort-Object Path | ForEach-Object {
    "{0}  {1}" -f $_.Hash, [System.IO.Path]::GetFileName($_.Path)
} | Set-Content -LiteralPath $rawHashPath -Encoding UTF8

Write-Host "Raw experiment data: $OutputDirectory"
Write-Host "Analyse with: python tools\analyze_gpu_results.py `"$OutputDirectory`" --output-dir `"$OutputDirectory\analysis`""
Write-Host "              python tools\analyze_cpu_results.py `"$OutputDirectory`" --output-dir `"$OutputDirectory\analysis`""
Write-Host "              python tools\analyze_sensitivity_results.py `"$OutputDirectory`" --output-dir `"$OutputDirectory\analysis`""
