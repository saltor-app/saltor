# Run from PowerShell on x64 Windows. No IDE, out-of-tree package manager or admin rights needed.
[CmdletBinding()]
param([switch]$Test, [switch]$Installer)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$build = Join-Path $root '.build\windows'
$dist = Join-Path $root 'dist\Saltor-Windows-x64'
$target = 'x86_64-pc-windows-msvc'

function Invoke-BuildTool($Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed ($LASTEXITCODE)" }
}

function New-WindowsInstaller {
    # Use the .NET Framework build of WiX locally, without installing an SDK.
    $sdk = 'wixtoolset.sdk.5.0.2'
    $archive = "$build\$sdk.zip"
    if (!(Test-Path -LiteralPath $archive)) {
        Invoke-BuildTool curl.exe @('-fsSL', "https://api.nuget.org/v3-flatcontainer/wixtoolset.sdk/5.0.2/$sdk.nupkg",
            '-o', "$archive.part")
        Move-Item -LiteralPath "$archive.part" -Destination $archive
    }
    if ((Get-FileHash -LiteralPath $archive).Hash -ne 'e0f1f6003babb38772e5791b0f41705dd324c74dced9da5f6e67d20a411867d8') {
        throw "Unexpected WiX SDK checksum. Check the cached archive at $archive"
    }
    $tools = Join-Path $build $sdk
    $wix = Join-Path $tools 'tools\net472\x64\wix.exe'
    if (!(Test-Path -LiteralPath $wix)) {
        New-Item -ItemType Directory -Force $tools | Out-Null
        Invoke-BuildTool tar.exe @('-xf', $archive, '-C', $tools, 'tools/net472')
    }
    $version = (Get-Item "$build\Saltor.exe").VersionInfo.ProductVersion
    Invoke-BuildTool $wix @('build', '-nologo', '-arch', 'x64', '-d', "Version=$version", '-b', "$root\Resources",
        '-pdbtype', 'none', '-o', 'Saltor.msi', "$root\Windows\Saltor.wxs")
    if ($Test) {
        # Same-version rebuilds replace prior builds (ICE61). Installation is per-user only (ICE91).
        Invoke-BuildTool $wix @('msi', 'validate', '-nologo', '-sice', 'ICE61', '-sice', 'ICE91', 'Saltor.msi')
    }
    Copy-Item -LiteralPath 'Saltor.msi' -Destination "$dist.msi" -Force
    Write-Host "Created $dist.msi"
}

function Write-Fixtures {
    $fixtures = "$root\Tests\NavigationTests\Fixtures"
    $cases = Get-Content "$fixtures\navigation.json" -Raw -Encoding UTF8 | ConvertFrom-Json
    $lines = foreach ($case in $cases) {
        $text = ConvertTo-Json -InputObject $case.text -Compress
        "stops(L$text, {" + ($case.stops -join ',') + '});'
        foreach ($check in $case.checks) {
            "check(L$text, " + ($check -join ',') + ');'
        }
    }
    $lines += foreach ($row in [IO.File]::ReadAllLines("$fixtures\segmentation.txt")) {
        if ($row) { 'segment(L' + (ConvertTo-Json -InputObject $row -Compress) + ');' }
    }
    Set-Content -Path 'Fixtures.inc' -Value $lines -Encoding UTF8
}

function Write-AppIcon {
    Add-Type -AssemblyName System.Drawing
    $image = [Drawing.Image]::FromFile("$root\Resources\AppIcon.png")
    $writer = [IO.BinaryWriter]::new([IO.File]::Create("$build\Saltor.ico"))
    try {
        # ICO directory followed by one PNG for each display scale.
        $sizes = 16, 20, 24, 32, 40, 48, 64, 128, 256
        $writer.Write([uint16]0)
        $writer.Write([uint16]1)
        $writer.Write([uint16]$sizes.Count)
        $offset = 6 + 16 * $sizes.Count
        $pngs = foreach ($size in $sizes) {
            $bitmap = [Drawing.Bitmap]::new($size, $size, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
            $graphics = [Drawing.Graphics]::FromImage($bitmap)
            $stream = [IO.MemoryStream]::new()
            try {
                $graphics.CompositingQuality = [Drawing.Drawing2D.CompositingQuality]::HighQuality
                $graphics.InterpolationMode = [Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                $graphics.PixelOffsetMode = [Drawing.Drawing2D.PixelOffsetMode]::HighQuality
                $graphics.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::HighQuality
                $graphics.DrawImage($image, 0, 0, $size, $size)
                $bitmap.Save($stream, [Drawing.Imaging.ImageFormat]::Png)
                $writer.Write([byte]($size % 256))
                $writer.Write([byte]($size % 256))
                $writer.Write([uint16]0)
                $writer.Write([uint16]1)
                $writer.Write([uint16]32)
                $writer.Write([uint32]$stream.Length)
                $writer.Write([uint32]$offset)
                $offset += $stream.Length
                ,$stream.ToArray()
            } finally {
                $stream.Dispose()
                $graphics.Dispose()
                $bitmap.Dispose()
            }
        }
        foreach ($png in $pngs) { $writer.Write([byte[]]$png) }
    } finally {
        $writer.Dispose()
        $image.Dispose()
    }
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Install Visual Studio Build Tools with Desktop development with C++.' }
& "$vs\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64 -HostArch amd64 -SkipAutomaticLocation

if ((Get-FileHash "$root\Segmenter\model.bin").Hash -ne 'dcfe1bfebc4b654ede8188150f43af25e224ef3bc47b1fa5210126172c8fcf2e') {
    throw 'Model checksum mismatch'
}
New-Item -ItemType Directory -Force $build, $dist | Out-Null
Push-Location $build
$oldFlags = $env:RUSTFLAGS
try {
    $env:RUSTFLAGS = "$oldFlags -C target-feature=+crt-static"
    $cargo = '--locked', '--manifest-path', "$root\Segmenter\Cargo.toml", '--target', $target, '--target-dir', "$root\Segmenter\target"
    if ($Test) { Invoke-BuildTool cargo (@('test') + $cargo) }
    Invoke-BuildTool cargo (@('build', '--release') + $cargo)
    $options = @('/nologo', '/std:c++20', '/utf-8', '/permissive-', '/EHsc', '/MT', '/O2', '/Gy', '/Gw', '/W4',
        '/DUNICODE', '/D_UNICODE', '/DNOMINMAX', '/D_WIN32_WINNT=0x0A00', '/I.',
        "/I$root\Sources\CSegmenter\include", "/I$root\Windows")
    $libs = @("$root\Segmenter\target\$target\release\saltor_segmenter.lib",
        'kernel32.lib', 'ntdll.lib', 'userenv.lib', 'ws2_32.lib', 'dbghelp.lib', 'synchronization.lib',
        'user32.lib', 'advapi32.lib', 'shell32.lib', 'gdi32.lib', 'ole32.lib', 'oleaut32.lib', 'imm32.lib', 'icu.lib')
    $common = "$root\Windows\Navigation.cpp", "$root\Windows\Field.cpp"
    Invoke-BuildTool cl ($options + '/c' + $common)
    $libs += 'Navigation.obj', 'Field.obj'
    if ($Test) {
        Write-Fixtures
        Invoke-BuildTool cl ($options + @("$root\Tests\Windows\Tests.cpp", '/Fe:Tests.exe') + $libs)
        Invoke-BuildTool '.\Tests.exe'
    }
    Write-AppIcon
    Invoke-BuildTool rc @('/nologo', '/c65001', '/i.', '/foSaltor.res', "$root\Windows\Saltor.rc")
    Invoke-BuildTool cl ($options + @("$root\Windows\App.cpp", "$root\Windows\Focus.cpp", "$root\Windows\Keyboard.cpp",
        'Saltor.res', '/Fe:Saltor.exe') + $libs +
        @('/link', '/SUBSYSTEM:WINDOWS', '/OPT:REF', '/OPT:ICF', '/MANIFEST:EMBED', "/MANIFESTINPUT:$root\Windows\Saltor.manifest"))
    $files = @("$build\Saltor.exe") + (Get-ChildItem "$root\Resources\*.txt").FullName
    Copy-Item -LiteralPath $files -Destination $dist -Force
    Compress-Archive -LiteralPath $files -DestinationPath "$dist.zip" -Force
    Write-Host "Created $dist.zip"
    if ($Installer) {
        New-WindowsInstaller
        $checksums = foreach ($file in "$dist.msi", "$dist.zip") {
            $hash = (Get-FileHash -LiteralPath $file).Hash.ToLowerInvariant()
            "$hash  $(Split-Path -Leaf $file)"
        }
        Set-Content -LiteralPath "$root\dist\SHA256SUMS-Windows.txt" -Value $checksums -Encoding ASCII
    }
} finally {
    $env:RUSTFLAGS = $oldFlags
    Pop-Location
}
