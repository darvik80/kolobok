# setup_android.ps1 - Full Android build setup for Dizzy (Kolobok)
# Run this script from the project root: .\setup_android.ps1
Set-Location -Path $PSScriptRoot

Write-Host "=== Dizzy Android Build Setup ===" -ForegroundColor Cyan
Write-Host ""

# Step 1: Clone third-party dependencies
Write-Host "=== Step 1: Cloning dependencies ===" -ForegroundColor Cyan

Write-Host "  SDL2 (release-2.32.x)..." -ForegroundColor Yellow
if (!(Test-Path "third_party/SDL/CMakeLists.txt")) {
    Remove-Item -Recurse -Force "third_party/SDL" -ErrorAction SilentlyContinue
    git clone --depth 1 --branch release-2.32.x https://github.com/libsdl-org/SDL.git third_party/SDL
    if ($LASTEXITCODE -ne 0) { Write-Host "  FAILED to clone SDL2!" -ForegroundColor Red; exit 1 }
} else { Write-Host "  SDL2 already present, skipping" -ForegroundColor Green }

Write-Host "  SDL2_image (release-2.8.x)..." -ForegroundColor Yellow
if (!(Test-Path "third_party/SDL_image/CMakeLists.txt")) {
    Remove-Item -Recurse -Force "third_party/SDL_image" -ErrorAction SilentlyContinue
    git clone --depth 1 --branch release-2.8.x https://github.com/libsdl-org/SDL_image.git third_party/SDL_image
    if ($LASTEXITCODE -ne 0) { Write-Host "  FAILED to clone SDL2_image!" -ForegroundColor Red; exit 1 }
} else { Write-Host "  SDL2_image already present, skipping" -ForegroundColor Green }

Write-Host "  SDL2_mixer (release-2.8.x)..." -ForegroundColor Yellow
if (!(Test-Path "third_party/SDL_mixer/CMakeLists.txt")) {
    Remove-Item -Recurse -Force "third_party/SDL_mixer" -ErrorAction SilentlyContinue
    git clone --depth 1 --branch release-2.8.x https://github.com/libsdl-org/SDL_mixer.git third_party/SDL_mixer
    if ($LASTEXITCODE -ne 0) { Write-Host "  FAILED to clone SDL2_mixer!" -ForegroundColor Red; exit 1 }
} else { Write-Host "  SDL2_mixer already present, skipping" -ForegroundColor Green }

Write-Host "  nlohmann/json (v3.11.3)..." -ForegroundColor Yellow
if (!(Test-Path "third_party/json/CMakeLists.txt")) {
    Remove-Item -Recurse -Force "third_party/json" -ErrorAction SilentlyContinue
    git clone --depth 1 --branch v3.11.3 https://github.com/nlohmann/json.git third_party/json
    if ($LASTEXITCODE -ne 0) { Write-Host "  FAILED to clone nlohmann/json!" -ForegroundColor Red; exit 1 }
} else { Write-Host "  nlohmann/json already present, skipping" -ForegroundColor Green }

Write-Host ""
Write-Host "=== Step 2: Setting up Gradle wrapper ===" -ForegroundColor Cyan

# Download gradle-wrapper.jar if missing
$wrapperJar = "android/gradle/wrapper/gradle-wrapper.jar"
if (!(Test-Path $wrapperJar)) {
    Write-Host "  Downloading gradle-wrapper.jar..." -ForegroundColor Yellow
    $wrapperUrl = "https://raw.githubusercontent.com/gradle/gradle/v8.10.2/gradle/wrapper/gradle-wrapper.jar"
    try {
        Invoke-WebRequest -Uri $wrapperUrl -OutFile $wrapperJar -UseBasicParsing
        Write-Host "  Downloaded gradle-wrapper.jar" -ForegroundColor Green
    } catch {
        Write-Host "  Could not download gradle-wrapper.jar automatically." -ForegroundColor Red
        Write-Host "  Please run in android/ directory: gradle wrapper" -ForegroundColor Yellow
        Write-Host "  Or open android/ in Android Studio - it will set up the wrapper." -ForegroundColor Yellow
    }
} else {
    Write-Host "  gradle-wrapper.jar already present" -ForegroundColor Green
}

Write-Host ""
Write-Host "=== Setup complete! ===" -ForegroundColor Green
Write-Host ""
Write-Host "To build the APK:" -ForegroundColor White
Write-Host "  1. Open 'android' folder in Android Studio (recommended)" -ForegroundColor White
Write-Host "     OR" -ForegroundColor White
Write-Host "  2. Run from command line:" -ForegroundColor White
Write-Host "     cd android" -ForegroundColor White
Write-Host "     .\gradlew.bat assembleDebug" -ForegroundColor White
Write-Host ""
Write-Host "APK will be at: android\app\build\outputs\apk\debug\app-debug.apk" -ForegroundColor Cyan
Write-Host ""
Write-Host "To install on emulator/device:" -ForegroundColor White
Write-Host "  adb install android\app\build\outputs\apk\debug\app-debug.apk" -ForegroundColor White
