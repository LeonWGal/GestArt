param([Parameter(Mandatory)][string]$Generator)
$ErrorActionPreference = 'Stop'
$root = Join-Path (Split-Path $PSScriptRoot -Parent) '.deps/archive'
$work = Join-Path $root 'work'
New-Item -ItemType Directory -Force -Path $work,"$root/bin" | Out-Null
function Get-ArchiveSource($url, $digest) {
    $file = Join-Path $work ($url.Split('/')[-1])
    if (!(Test-Path $file)) { Invoke-WebRequest $url -OutFile $file }
    if ((Get-FileHash $file -Algorithm SHA256).Hash -ne $digest) { throw "Checksum mismatch for $file" }
    tar -xf $file -C $work
    if ($LASTEXITCODE) { throw "Cannot unpack $file" }
}
Get-ArchiveSource 'https://github.com/madler/zlib/releases/download/v1.4/zlib-1.4.tar.gz' '02dd159783677a749c04adbdd02b55b8a2bcc7e054f51b76b549199a916ad584'
Get-ArchiveSource 'https://github.com/libarchive/libarchive/releases/download/v3.8.12/libarchive-3.8.12.zip' '5e147a7c090cadb9e4750cf943e2e021f4f5fde8fd4bf8e0917d05306445082c'
$arch = if ($Generator.StartsWith('Visual Studio')) { @('-A','x64') } else { @() }
$prefix = "$work/prefix".Replace('\','/')
cmake -S "$work/zlib-1.4" -B "$work/z" -G $Generator @arch -DCMAKE_BUILD_TYPE=Release -DZLIB_BUILD_SHARED=OFF -DZLIB_BUILD_TESTING=OFF "-DCMAKE_INSTALL_PREFIX=$prefix"
if ($LASTEXITCODE) { throw 'Cannot configure zlib' }
cmake --build "$work/z" --config Release --target install --parallel 4
if ($LASTEXITCODE) { throw 'Cannot build zlib' }
$static = Get-ChildItem "$prefix/lib" -File | Where-Object { $_.Extension -in '.lib','.a' } | Select-Object -First 1
if (!$static) { throw 'Missing zlib static library' }
cmake -S "$work/libarchive-3.8.12" -B "$work/lib" -G $Generator @arch -DCMAKE_BUILD_TYPE=Release -DENABLE_TEST=OFF -DENABLE_TAR=OFF -DENABLE_CPIO=OFF -DENABLE_CAT=OFF -DENABLE_UNZIP=OFF "-DZLIB_ROOT=$prefix" "-DZLIB_LIBRARY=$($static.FullName.Replace('\','/'))"
if ($LASTEXITCODE) { throw 'Cannot configure libarchive' }
cmake --build "$work/lib" --config Release --target archive --parallel 4
if ($LASTEXITCODE) { throw 'Cannot build libarchive' }
$dll = Get-ChildItem "$work/lib" -File -Recurse -Filter '*archive.dll' | Select-Object -First 1
if (!$dll) { throw 'Missing libarchive DLL' }
Copy-Item $dll.FullName "$root/bin/archive.dll" -Force
