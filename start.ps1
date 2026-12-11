param(
    [ValidateRange(1, 65535)][int]$Port = 8080,
    [switch]$Build
)

$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    $metroBuild = Join-Path $PSScriptRoot 'build/windows'
    $metroServer = Join-Path $metroBuild 'metro_server.exe'
    $metroReleaseServer = Join-Path $metroBuild 'Release/metro_server.exe'
    if ($Build -or !(Test-Path 'frontend/dist/index.html' -PathType Leaf)) {
        if (!(Get-Command npm.cmd -ErrorAction SilentlyContinue)) { throw 'Node.js and npm are required to build the frontend.' }
        if (!(Test-Path 'frontend/node_modules' -PathType Container)) {
            npm.cmd --prefix frontend ci --no-fund --no-audit
            if ($LASTEXITCODE -ne 0) { throw 'Frontend dependency installation failed.' }
        }
        npm.cmd --prefix frontend run build
        if ($LASTEXITCODE -ne 0) { throw 'Frontend build failed.' }
    }
    if ($Build -or (!(Test-Path $metroServer -PathType Leaf) -and !(Test-Path $metroReleaseServer -PathType Leaf))) {
        if (!(Get-Command cmake -ErrorAction SilentlyContinue)) { throw 'CMake 3.20 or later is required.' }
        $metroGenerator = @()
        if (!(Test-Path (Join-Path $metroBuild 'CMakeCache.txt')) -and (Get-Command mingw32-make -ErrorAction SilentlyContinue)) {
            $metroGenerator = @('-G', 'MinGW Makefiles')
        }
        cmake -S . -B $metroBuild @metroGenerator -DCMAKE_BUILD_TYPE=Release
        if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
        cmake --build $metroBuild --config Release --parallel
        if ($LASTEXITCODE -ne 0) { throw 'C++ build failed.' }
    }
    if (!(Test-Path $metroServer -PathType Leaf)) { $metroServer = $metroReleaseServer }
    & $metroServer $Port
    if ($LASTEXITCODE -ne 0) { throw 'The metro server stopped with an error.' }
} finally {
    Pop-Location
}
