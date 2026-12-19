# Builds Gloves.asi and GlovesUI with the same toolchain as Too Much Baggage (Zig, ViceHook SDK, MinHook).
param([string]$Tools = (Join-Path $PSScriptRoot '..\..\tools'), [switch]$Trace)
$ErrorActionPreference = 'Stop'
$zig = Join-Path $tools 'zig-0.17.1\zig-x86_64-windows-0.17.1\zig.exe'
$sdk = Join-Path $tools 'ViceHook-0.3.2\SDK'
$mh = Join-Path $tools 'minhook-v1.3.3'
$build = (New-Item -ItemType Directory -Force -Path (Join-Path $PSScriptRoot 'build')).FullName
$env:ZIG_LOCAL_CACHE_DIR = Join-Path $build 'zig-cache'

$objects = foreach ($unit in 'buffer','hook','trampoline','hde/hde64') {
    $obj = Join-Path $build ((Split-Path $unit -Leaf) + '.obj')
    & $zig cc -target x86_64-windows-gnu -O2 -c (Join-Path $mh "src/$unit.c") -o $obj
    if ($LASTEXITCODE -ne 0) { throw 'MinHook build failed' }
    $obj
}
# 1. Offline checks (no game).
& $zig c++ -std=c++17 -Wall -Wextra -Werror (Join-Path $PSScriptRoot 'tests\fingerprint.cpp') -o (Join-Path $build 'fingerprint-test.exe')
if ($LASTEXITCODE -ne 0) { throw 'fingerprint test build failed' }
& (Join-Path $build 'fingerprint-test.exe')
if ($LASTEXITCODE -ne 0) { throw 'fingerprint fixtures failed' }
& $zig c++ -target x86_64-windows-gnu -std=c++17 -O1 -UNDEBUG -DVICEHOOK_BUILDING -I (Join-Path $mh 'include') -I (Join-Path $sdk 'inc') `
    (Join-Path $PSScriptRoot 'tests\wardrobe.cpp') $objects -luser32 -o (Join-Path $build 'wardrobe-test.exe')
if ($LASTEXITCODE -ne 0) { throw 'wardrobe test build failed' }
& (Join-Path $build 'wardrobe-test.exe')
if ($LASTEXITCODE -ne 0) { throw 'wardrobe checks failed' }

# 2. The ASI and its row art.
$name = if ($Trace) { 'Gloves-trace.asi' } else { 'Gloves.asi' }
$defines = @(if ($Trace) { '-DGLOVES_TRACE_OUTFIT'; '-DWARDROBE_TRACE' })
& $zig c++ -target x86_64-windows-gnu -std=c++17 -shared -O2 -Wall -Wextra -Werror @defines `
    -I (Join-Path $mh 'include') -I (Join-Path $sdk 'inc') (Join-Path $PSScriptRoot 'src\Gloves.cpp') $objects `
    (Join-Path $sdk 'lib\ViceHook.lib') -luser32 -o (Join-Path $build $name)
if ($LASTEXITCODE -ne 0) { throw 'Gloves build failed' }
& (Join-Path $PSScriptRoot 'Rows.ps1') -Destination (Join-Path $build 'GlovesUI')
Get-FileHash -LiteralPath (Join-Path $build $name) | Select-Object -ExpandProperty Hash

