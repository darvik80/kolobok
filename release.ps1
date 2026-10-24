<#
.SYNOPSIS
    Builds every version of the game and publishes them to the Cogitor packages on Gitea.

.DESCRIPTION
    1. sets versionName (and bumps versionCode) in android/app/build.gradle
    2. Windows: build.ps1;  Linux: build.sh in WSL;  Android: signed assembleRelease + bundleRelease
    3. archives into build\dist (tools/package.py)
    4. uploads them as the generic package "kolobok" of Cogitor and links it to cogitor-products

    The token (scope write:package) is read from the GITEA_TOKEN variable of the user:
        setx GITEA_TOKEN "<token>"
    Android signing needs android\keystore.properties (see README).

.EXAMPLE
    .\release.ps1 -Version 0.2              # build everything and publish
    .\release.ps1 -Version 0.2 -NoUpload    # build and archive only
#>
param(
    [Parameter(Mandatory)][ValidatePattern('^\d+\.\d+(\.\d+)?$')][string]$Version,
    [switch]$NoUpload
)
$ErrorActionPreference = 'Stop'
Set-Location -Path $PSScriptRoot

$Gitea = 'https://gitea.darvik.synology.me:8443'
$Owner = 'Cogitor'
$Package = 'kolobok'
$Repo = 'cogitor-products'

function Step($text) { Write-Host "=== $text ===" -ForegroundColor Cyan }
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

$token = $env:GITEA_TOKEN
if (-not $token) { $token = [Environment]::GetEnvironmentVariable('GITEA_TOKEN', 'User') }
if (-not $NoUpload) {
    if (-not $token) { throw 'No GITEA_TOKEN: setx GITEA_TOKEN "<token>" (scope write:package)' }
    # a generic package version can't be overwritten: stop before hours of building
    $probe = curl.exe -s -o NUL -w '%{http_code}' -H "Authorization: token $token" `
        "$Gitea/api/v1/packages/$Owner/generic/$Package/$Version"
    if ($probe -eq '200') { throw "Version $Version is already published, pick another one" }
}
if (-not (Test-Path 'android\keystore.properties') -and -not $env:KOLOBOK_STORE_FILE) {
    throw 'No android\keystore.properties: the Android release would be unsigned'
}

Step "Version $Version"
$gradle = 'android\app\build.gradle'
$text = [IO.File]::ReadAllText("$PSScriptRoot\$gradle")
$code = [int]([regex]::Match($text, 'versionCode (\d+)').Groups[1].Value)
$old = [regex]::Match($text, "versionName '([^']*)'").Groups[1].Value
if ($old -ne $Version) {
    $code += 1
    $text = $text -replace 'versionCode \d+', "versionCode $code" -replace "versionName '[^']*'", "versionName '$Version'"
    [IO.File]::WriteAllText("$PSScriptRoot\$gradle", $text)
}
Write-Host "versionName $Version, versionCode $code"

Step 'Windows'
& .\build.ps1
if (-not $?) { throw 'Windows build failed' }

Step 'Linux (WSL)'
# 0xC00000FD = WSL/WSLg crash (often msrdc); fix: guiApplications=false in %UserProfile%\.wslconfig
Native 'Linux build' {
    wsl --cd $PSScriptRoot -e bash -lc "sed -i 's/\r`$//' build.sh && ./build.sh"
    if ($LASTEXITCODE -eq -1073741571) {
        Write-Host 'WSL crashed (0xC00000FD). Set guiApplications=false in %UserProfile%\.wslconfig, then: wsl --shutdown' -ForegroundColor Yellow
    }
}

Step 'Android'
Push-Location android
try { Native 'Android build' { .\gradlew.bat assembleRelease bundleRelease --console=plain -q } } finally { Pop-Location }

Step 'Archives'
Native 'package.py' { python tools\package.py $Version }

if ($NoUpload) {
    Write-Host "Archives are in build\dist (not uploaded)" -ForegroundColor Green
    exit 0
}

Step 'Upload'
foreach ($file in Get-ChildItem build\dist -File) {
    $url = "$Gitea/api/packages/$Owner/generic/$Package/$Version/$($file.Name)"
    $status = curl.exe -s -o NUL -w '%{http_code}' -H "Authorization: token $token" --upload-file $file.FullName $url
    if ($status -ne '201') { throw "Upload of $($file.Name) failed: HTTP $status" }
    Write-Host "$($file.Name)  $url"
}
# linking twice is refused, that's fine
curl.exe -s -o NUL -X POST -H "Authorization: token $token" "$Gitea/api/v1/packages/$Owner/generic/$Package/-/link/$Repo" | Out-Null

Step 'Done'
Write-Host "$Gitea/$Owner/-/packages/generic/$Package/$Version" -ForegroundColor Green
