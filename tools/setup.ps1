# ---------------------------------------------------------------------
# Jednorazova instalace lokalniho toolchainu do tools/ (nezavisle na
# systemovem Arduino IDE): arduino-cli, ESP32 core a knihovny v presne
# overenych verzich. Pak uz staci tools\build.ps1.
#
#   powershell -ExecutionPolicy Bypass -File .\tools\setup.ps1
# ---------------------------------------------------------------------
$ErrorActionPreference = "Stop"
$tools = $PSScriptRoot
$cli = Join-Path $tools "arduino-cli.exe"
$cfg = Join-Path $tools "arduino-cli.yaml"

$CliVersion  = "1.5.1"
$CoreVersion = "3.3.11"
$Libraries = @(
    "Adafruit NeoPixel@1.15.5",
    "ArduinoJson@7.4.3",
    "DShotRMT@0.9.5"
)

if (-not (Test-Path $cli)) {
    $zip = Join-Path $env:TEMP "arduino-cli_$CliVersion.zip"
    $url = "https://downloads.arduino.cc/arduino-cli/arduino-cli_${CliVersion}_Windows_64bit.zip"
    Write-Host "Stahuji arduino-cli $CliVersion ..."
    Invoke-WebRequest $url -OutFile $zip
    Expand-Archive $zip -DestinationPath $tools -Force
}

# arduino-cli.yaml je v repozitari s absolutnimi cestami puvodniho PC -
# prepsat na aktualni umisteni tools/
@"
board_manager:
    additional_urls:
        - https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
directories:
    data: $tools\arduino-data
    downloads: $tools\arduino-data\staging
    user: $tools\arduino-user
"@ | Out-File -Encoding utf8 $cfg

& $cli --config-file $cfg core update-index
& $cli --config-file $cfg core install "esp32:esp32@$CoreVersion"
foreach ($lib in $Libraries) {
    & $cli --config-file $cfg lib install $lib
}
Write-Host "Hotovo. Kompilace: .\tools\build.ps1"
