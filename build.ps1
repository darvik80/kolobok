<#
.SYNOPSIS
    Clean Windows build of the game: tools from scoop, libraries from Conan, MSVC compiler.

.EXAMPLE
    .\build.ps1                 # Release -> build\windows\Release\kolobok.exe
    .\build.ps1 -Debug          # Debug   -> build\windows\Debug\kolobok.exe
    .\build.ps1 -Clean -Run     # wipe the build folder first, start the game afterwards
#>
param(
    [switch]$Debug,
    [switch]$Clean,
    [switch]$Run
)
$ErrorActionPreference = 'Stop'
Set-Location -Path $PSScriptRoot
$type = if ($Debug) { 'Debug' } else { 'Release' }
$out = Join-Path $PSScriptRoot "build\windows\$type"

function Step($text) { Write-Host "=== $text ===" -ForegroundColor Cyan }
function Have($cmd) { [bool](Get-Command $cmd -ErrorAction SilentlyContinue) }
function Check($what) { if ($LASTEXITCODE -ne 0) { throw "$what failed (exit code $LASTEXITCODE)" } }
# Windows PowerShell turns the stderr of a native tool into an error under 'Stop' once the output is redirected
function Native($what, [scriptblock]$block) {
    $saved = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try {
        & $block 2>&1 | ForEach-Object { if ($_ -is [System.Management.Automation.ErrorRecord]) { "$($_.TargetObject)" } else { "$_" } }
    } finally { $ErrorActionPreference = $saved }
    Check $what
}

Step 'Tools (scoop)'
if (-not (Have scoop)) {
    Write-Host 'scoop is missing, installing it for the current user' -ForegroundColor Yellow
    Set-ExecutionPolicy -ExecutionPolicy RemoteSigned -Scope CurrentUser -Force
    Invoke-RestMethod -Uri https://get.scoop.sh | Invoke-Expression
}
foreach ($app in 'git', 'python', 'conan') {
    $cmd = if ($app -eq 'python') { 'python' } else { $app }
    if (-not (Have $cmd)) {
        Native "scoop install $app" { scoop install $app }
    }
}

Step 'Compiler (Visual Studio C++)'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = if (Test-Path $vswhere) {
    & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property displayName
}
if (-not $vs) {
    throw "No Visual Studio with C++ tools. Install the free Build Tools, then run the script again:`n" +
          "  winget install Microsoft.VisualStudio.2022.BuildTools --override `"--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended`""
}
Write-Host $vs

Step 'Conan profile'
Native 'conan profile detect' { conan profile detect --exist-ok } | Out-Null

$platform = Join-Path $PSScriptRoot 'build\windows'
if ($Clean -and (Test-Path $platform)) {
    Step "Clean $platform"
    Remove-Item -Recurse -Force $platform
}

Step "Libraries and game ($type)"
# CMake and Ninja come from Conan too (tool_requires), the MSVC environment is set up by Conan
Native 'conan build' { conan build . -s build_type=$type -s compiler.cppstd=20 --build=missing }

$exe = Join-Path $out 'kolobok.exe'
if (-not (Test-Path $exe)) { throw "No $exe after the build" }
Step 'Done'
Write-Host $exe -ForegroundColor Green
if ($Run) {
    Push-Location $out
    try { & $exe } finally { Pop-Location }
}
