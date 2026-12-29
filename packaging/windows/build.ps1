# Builds the portable zip and the installer. Run in an MSVC developer shell with qmake (Qt 6), cmake, sh and
# makensis on the PATH. Result in dist\.
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true

$root = (Resolve-Path "$PSScriptRoot\..\..").Path
$version = if ($env:VERSION) { $env:VERSION } else { '0.0.0' }
$build = "$root\build-windows"
$stage = "$build\stage"

Remove-Item -Recurse -Force $build -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force "$build\obj", $stage, "$root\dist" | Out-Null

$xerces = "$build\xerces"
sh "$root/packaging/build-xerces.sh" ($xerces -replace '\\', '/')
$env:INCLUDE = "$xerces\include;$env:INCLUDE"
$env:LIB = "$xerces\lib;$env:LIB"

Set-Location "$build\obj"
qmake "$root\Stitchly2D.pro" CONFIG+=release CONFIG+=noTests
nmake

foreach ($app in 'stitchly2d', 'guider', 'yarnbox') {
    Copy-Item "$build\obj\src\app\$app\bin\$app.exe" $stage
}
foreach ($app in 'stitchly2d', 'guider', 'yarnbox') {
    windeployqt --release --no-compiler-runtime "$stage\$app.exe"
}
Copy-Item "$xerces\bin\*.dll" $stage
# offscreen is needed for --cli, which runs without a display
Copy-Item "$(qmake -query QT_INSTALL_PLUGINS)\platforms\qoffscreen.dll" "$stage\platforms"
# the Visual C++ runtime next to the programs, so that nothing has to be installed first
Copy-Item "$env:VCToolsRedistDir\x64\Microsoft.VC*.CRT\*.dll" $stage
Copy-Item "$root\LICENSE", "$root\NOTICE" $stage

Set-Location $root
Compress-Archive -Path "$stage\*" -DestinationPath "$root\dist\Stitchly2D-$version-windows-x64.zip" -Force
makensis "/DVERSION=$version" "/DSTAGE=$stage" "/DOUTFILE=$root\dist\Stitchly2D-$version-windows-x64-setup.exe" `
    "$root\packaging\windows\installer.nsi"
