# Gera sandero-obd.apk só com as ferramentas do Android SDK e o Java do Android Studio (sem Gradle).
# .\build.ps1            -> gera o APK
# .\build.ps1 -Instalar  -> gera e instala no celular ligado por USB
param([switch]$Instalar)

$ErrorActionPreference = 'Stop'
$versionCode = 1
$versionName = '0.1'
$minSdk = 26
$targetSdk = 35

$sdk = "$env:LOCALAPPDATA\Android\Sdk"
$tools = (Get-ChildItem "$sdk\build-tools" | Sort-Object Name | Select-Object -Last 1).FullName
$androidJar = "$sdk\platforms\android-$targetSdk\android.jar"
$env:JAVA_HOME = 'C:\Program Files\Android\Android Studio\jbr'
$java = "$env:JAVA_HOME\bin"
$work = "$env:TEMP\sandero-obd-build"
$apk = "$PSScriptRoot\sandero-obd.apk"
$keystore = "$env:USERPROFILE\.android\debug.keystore"

function Invoke-Step([scriptblock]$Step) {
    & $Step
    if ($LASTEXITCODE -ne 0) { throw "Falhou: $Step" }
}

if (Test-Path $work) { Remove-Item -Recurse -Force $work }
New-Item -ItemType Directory -Force "$work\classes" | Out-Null

$sources = (Get-ChildItem "$PSScriptRoot\src" -Recurse -Filter *.java).FullName
Invoke-Step { & "$java\javac.exe" -encoding utf-8 -source 11 -target 11 -nowarn -classpath $androidJar -d "$work\classes" $sources }
$classes = (Get-ChildItem "$work\classes" -Recurse -Filter *.class).FullName
Invoke-Step { & "$tools\d8.bat" --min-api $minSdk --lib $androidJar --output $work $classes }
Invoke-Step { & "$tools\aapt2.exe" link -o "$work\unsigned.apk" -I $androidJar --manifest "$PSScriptRoot\AndroidManifest.xml" --min-sdk-version $minSdk --target-sdk-version $targetSdk --version-code $versionCode --version-name $versionName }
Invoke-Step { & "$java\jar.exe" uf "$work\unsigned.apk" -C $work classes.dex }
Invoke-Step { & "$tools\zipalign.exe" -f 4 "$work\unsigned.apk" "$work\aligned.apk" }

# Chave de depuração padrão do Android (senha pública): a mesma a cada build, para atualizar por cima.
if (-not (Test-Path $keystore)) {
    Invoke-Step { & "$java\keytool.exe" -genkeypair -keystore $keystore -storepass android -keypass android -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Android Debug,O=Android,C=US" }
}
Invoke-Step { & "$tools\apksigner.bat" sign --ks $keystore --ks-pass pass:android --v4-signing-enabled false --out $apk "$work\aligned.apk" }
Write-Host "APK: $apk"

if ($Instalar) {
    Invoke-Step { & "$sdk\platform-tools\adb.exe" -d install -r $apk }
}
