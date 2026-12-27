[CmdletBinding()]
param(
    [string]$Sdk = "$env:LOCALAPPDATA\Android\Sdk",
    [string]$Jdk = "C:\Program Files\Android\Android Studio\jbr",
    [string]$ToolsVersion = '36.0.0',
    [string]$PreviewKey
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$public = Join-Path (Split-Path $root) 'public'
$dist = Join-Path (Split-Path $root) 'dist'
$out = Join-Path $root 'out'
$tools = Join-Path $Sdk "build-tools\$ToolsVersion"
$jar = Join-Path $Sdk 'platforms\android-36\android.jar'
$java = Join-Path $Jdk 'bin\java.exe'
# ZXing Core, Apache 2.0. QR decoding runs entirely on the phone.
$qr = Join-Path $out 'core.jar'
$aapt = Join-Path $tools 'aapt2.exe'
$signer = Join-Path $tools 'lib\apksigner.jar'
function Invoke-BuildTool([string]$executable) {
    & $executable @args
    if ($LASTEXITCODE -ne 0) { throw "$executable failed with exit code $LASTEXITCODE" }
}
foreach ($dir in @($dist, $out, "$out\res\drawable", "$out\classes", "$out\tests", "$out\dex")) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}
if (!(Test-Path -LiteralPath $qr)) {
    Invoke-WebRequest -UseBasicParsing 'https://repo.maven.apache.org/maven2/com/google/zxing/core/3.5.3/core-3.5.3.jar' -OutFile $qr
}
if ((Get-FileHash -LiteralPath $qr).Hash -ne '8D8064C1636FDAEF7189DD9055C7D59950A8940A12F2293956446EC3C109FD82') {throw 'Unexpected ZXing Core library'}
# Derive the launcher vector from the in-app backpack artwork.
[xml]$icon = Get-Content "$public\art\backpack.svg" -Raw
$paths = foreach ($path in $icon.svg.path) {
    '<path android:fillColor="' + $path.fill + '" android:pathData="' + $path.d + '"/>'
}
$vector = '<vector xmlns:android="http://schemas.android.com/apk/res/android" android:width="108dp" android:height="108dp" android:viewportWidth="38" android:viewportHeight="38">
    <path android:fillColor="#1B2335" android:pathData="M0 0h38v38H0z"/>
    <group android:translateX="7" android:translateY="7">' + ($paths -join '') + '</group></vector>'
Set-Content -Path "$out\res\drawable\backpack.xml" -Encoding Ascii -Value $vector
Invoke-BuildTool $aapt compile --dir "$out\res" -o "$out\res.zip"
Invoke-BuildTool $aapt link -o "$out\base.apk" -I $jar --manifest "$root\AndroidManifest.xml" "$out\res.zip"
Invoke-BuildTool "$Jdk\bin\javac.exe" -encoding UTF-8 --release 8 '-Xlint:-options' -classpath "$jar;$qr" -d "$out\classes" "$root\Scanner.java" "$root\Companion.java" "$root\HomeAddress.java"
Invoke-BuildTool "$Jdk\bin\javac.exe" -encoding UTF-8 -classpath "$out\classes" -d "$out\tests" "$root\HomeAddressTest.java"
Invoke-BuildTool $java -cp "$out\classes;$out\tests" local.couch.companion.HomeAddressTest
$classes = (Get-ChildItem "$out\classes" -Recurse -Filter *.class).FullName
Invoke-BuildTool $java -cp "$tools\lib\d8.jar" com.android.tools.r8.D8 --min-api 26 --lib $jar --output "$out\dex" $qr @classes
Add-Type -AssemblyName System.IO.Compression.FileSystem
$package = [System.IO.Compression.ZipFile]::Open("$out\base.apk", 'Update')
try {
    function Add-PackageFile($file, $name) {
        [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($package, $file, $name) | Out-Null
    }
    Add-PackageFile "$root\ZXing-LICENSE.txt" 'assets/ZXing-LICENSE.txt'
    Add-PackageFile "$out\dex\classes.dex" 'classes.dex'
    Add-PackageFile "$root\ui\connect.html" 'assets/connect.html'
    Add-PackageFile "$root\ui\connect.js" 'assets/connect.js'
    foreach ($asset in (Get-ChildItem $public -Recurse -File)) {
        if ($asset.Extension -eq '.mjs') { continue }
        $relative = $asset.FullName.Substring($public.Length+1).Replace('\','/')
        Add-PackageFile $asset.FullName "assets/$relative"
    }
} finally { $package.Dispose() }
Invoke-BuildTool "$tools\zipalign.exe" -f 4 "$out\base.apk" "$out\aligned.apk"
$key = "$out\preview-key.p12"
if ($PreviewKey) { $key = (Resolve-Path -LiteralPath $PreviewKey -ErrorAction Stop).Path }
if (!(Test-Path -LiteralPath $key)) {
    Invoke-BuildTool "$Jdk\bin\keytool.exe" -genkeypair -storetype PKCS12 -keystore $key -storepass android -alias couchpreview -keyalg RSA -keysize 2048 -validity 3650 -dname 'CN=Couch Companion Local Preview'
}
Invoke-BuildTool $java -jar $signer sign --ks $key --ks-pass pass:android --out "$out\signed.apk" "$out\aligned.apk"
Invoke-BuildTool $java -jar $signer verify --verbose "$out\signed.apk"
Copy-Item -LiteralPath "$out\signed.apk" -Destination "$dist\CouchCompanion.apk" -Force
Get-Item "$dist\CouchCompanion.apk" | Select-Object FullName,Length | Format-List
