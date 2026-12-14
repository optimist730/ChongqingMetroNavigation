$ErrorActionPreference = 'Stop'
$previousJava = $env:JAVA_HOME
$previousPath = $env:Path
$previousPassword = $env:METRO_DB_PASSWORD
$previousUser = $env:METRO_DB_USER
Push-Location -LiteralPath $PSScriptRoot
try {
    if (!$env:JAVA_HOME) { $env:JAVA_HOME = [Environment]::GetEnvironmentVariable('JAVA_HOME', 'Machine') }
    if (!$env:JAVA_HOME) { $env:JAVA_HOME = [Environment]::GetEnvironmentVariable('JAVA_HOME', 'User') }
    $maven = $env:MAVEN_HOME
    if (!$maven) { $maven = [Environment]::GetEnvironmentVariable('MAVEN_HOME', 'Machine') }
    if (!$maven) { $maven = [Environment]::GetEnvironmentVariable('MAVEN_HOME', 'User') }
    if ($maven) { $env:Path = "$maven\bin;$env:Path" }
    if ($env:JAVA_HOME) { $env:Path = "$env:JAVA_HOME\bin;$env:Path" }
    if (!(Get-Command mvn.cmd -ErrorAction SilentlyContinue) -or !(Get-Command javac.exe -ErrorAction SilentlyContinue) -or !(Get-Command npm.cmd -ErrorAction SilentlyContinue)) {
        $env:Path += ';' + [Environment]::GetEnvironmentVariable('Path','Machine') + ';' + [Environment]::GetEnvironmentVariable('Path','User')
    }
    if (!(Get-Command mvn.cmd -ErrorAction SilentlyContinue)) { throw 'Maven is required.' }
    if (!(Get-Command javac.exe -ErrorAction SilentlyContinue)) { throw 'JDK 27 is required.' }
    $metroJavac = (& javac -version 2>&1 | Out-String).Trim()
    if ($metroJavac -notmatch 'javac\s+(2[7-9]|[3-9]\d)') { throw "JDK 27 is required; found $metroJavac." }
    if (!(Test-Path 'frontend/node_modules/axios') -or !(Test-Path 'frontend/node_modules/element-plus') -or !(Test-Path 'frontend/node_modules/echarts')) {
        npm.cmd --prefix frontend ci --no-audit --no-fund
        if ($LASTEXITCODE) { throw 'Frontend installation failed.' }
    }
    npm.cmd --prefix frontend run build
    if ($LASTEXITCODE) { throw 'Frontend build failed.' }
    & .\database\mysql.ps1 Start
    $account = (Import-Clixml -LiteralPath '.\database\runtime\accounts.xml').App
    $env:METRO_DB_USER = $account.UserName
    $env:METRO_DB_PASSWORD = $account.GetNetworkCredential().Password
    mvn.cmd -f backend/pom.xml -B -ntp spring-boot:run
    if ($LASTEXITCODE) { throw "Maven exited with code $LASTEXITCODE." }
} finally {
    $env:METRO_DB_PASSWORD = $previousPassword
    $env:METRO_DB_USER = $previousUser
    $env:JAVA_HOME = $previousJava
    $env:Path = $previousPath
    Pop-Location
}
