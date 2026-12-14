param(
    [ValidateSet('Start', 'Stop', 'Status', 'Shell', 'Backup', 'Sql')]
    [string]$Action = 'Start',
    [string]$SqlFile
)

$ErrorActionPreference = 'Stop'
$base = $env:METRO_MYSQL_HOME
if (!$base) { $base = Join-Path $env:ProgramFiles 'MySQL\MySQL Server 8.0' }
$server = Join-Path $base 'bin\mysqld.exe'
$runtime = Join-Path $PSScriptRoot 'runtime'
$dataDir = Join-Path $runtime 'data'
$accounts = Join-Path $runtime 'accounts.xml'
$config = Join-Path $runtime 'my.ini'
$clientOptions = @('--protocol=TCP', '--host=127.0.0.1', '--port=3307', '--ssl-mode=REQUIRED')

function New-MetroCredential([string]$User) {
    $random = [Security.Cryptography.RandomNumberGenerator]::Create()
    $bytes = New-Object byte[] 32
    try { $random.GetBytes($bytes) } finally { $random.Dispose() }
    $secret = ConvertTo-SecureString ([Convert]::ToBase64String($bytes) + 'aA1!') -AsPlainText -Force
    return [PSCredential]::new($User, $secret)
}

function Test-MetroPort {
    $tcp = [Net.Sockets.TcpClient]::new()
    try {
        $tcp.Connect('127.0.0.1', 3307)
        return $true
    } catch [Net.Sockets.SocketException] {
        return $false
    } finally { $tcp.Dispose() }
}

function Invoke-MetroClient([string]$Program, [string[]]$Options, [string]$InputSql) {
    # Use a short-lived option file so no password appears on the command line.
    $file = [IO.Path]::GetTempFileName()
    try {
        $secret = $credentials.Admin.GetNetworkCredential().Password
        [IO.File]::WriteAllText($file, "[client]`nuser=root`npassword=$secret`n")
        $exe = Join-Path $base "bin\$Program.exe"
        if ($InputSql) {
            $OutputEncoding = [Text.UTF8Encoding]::new($false)
            $InputSql | & $exe "--defaults-file=$file" @clientOptions @Options
        } else {
            & $exe "--defaults-file=$file" @clientOptions @Options
        }
        if ($LASTEXITCODE -ne 0) { throw "$Program failed on the project instance." }
    } finally { Remove-Item -LiteralPath $file -Force }
}

if (!(Test-Path -LiteralPath $server)) { throw "MySQL 8.0 not found at $base" }
$running = Test-MetroPort
if (!$running -and $Action -eq 'Status') { Write-Host 'Project MySQL is stopped.'; return }
if (!$running -and $Action -eq 'Stop') { return }
if (!$running -and $Action -ne 'Start') { throw 'Run database\mysql.ps1 Start first.' }
$first = !(Test-Path -LiteralPath $accounts)
if ($first) {
    if ($running) { throw 'Port 3307 is already occupied. No changes made.' }
    if (Test-Path -LiteralPath $dataDir) { throw 'Data directory exists without credentials. Refusing to reinitialize.' }
    $createDatabase = (Get-Content -LiteralPath (Join-Path $PSScriptRoot '00_database.sql') -Raw).Trim()
    New-Item -ItemType Directory -Force -Path $runtime | Out-Null
    $credentials = @{
        Admin = New-MetroCredential 'root'
        App = New-MetroCredential 'metro_app'
    }
    # DPAPI on Windows binds these credentials to this user and computer.
    $credentials | Export-Clixml -Path $accounts -NoClobber
} else {
    $credentials = Import-Clixml -LiteralPath $accounts
}

if (!$running) {
    $options = @"
[mysqld]
basedir="$($base.Replace('\','/'))"
datadir="$($dataDir.Replace('\','/'))"
port=3307
bind-address=127.0.0.1
mysqlx=OFF
require_secure_transport=ON
character-set-server=utf8mb4
collation-server=utf8mb4_0900_ai_ci
secure-file-priv=NULL
local-infile=OFF
skip-log-bin
pid-file=metro.pid
log-error=metro.err
"@
    [IO.File]::WriteAllText($config, $options, [Text.UTF8Encoding]::new($false))
    $arguments = @("--defaults-file=`"$config`"")
    $bootstrap = $null
    try {
        if ($first) {
            & $server "--defaults-file=$config" --initialize
            if ($LASTEXITCODE) { throw "MySQL initialization failed. Check $dataDir\metro.err" }
            $bootstrap = [IO.Path]::GetTempFileName()
            $sql = @"
ALTER USER 'root'@'localhost' IDENTIFIED BY '$($credentials.Admin.GetNetworkCredential().Password)';
$createDatabase
CREATE USER 'metro_app'@'localhost' IDENTIFIED BY '$($credentials.App.GetNetworkCredential().Password)';
GRANT SELECT, INSERT, UPDATE, DELETE, EXECUTE ON chongqing_metro.* TO 'metro_app'@'localhost';
"@
            [IO.File]::WriteAllText($bootstrap, $sql)
            $arguments += "--init-file=`"$bootstrap`""
        } elseif (!(Test-Path -LiteralPath "$dataDir\auto.cnf")) {
            throw "Missing initialized project data in $dataDir. Refusing to initialize over existing files."
        }
        $process = Start-Process -FilePath $server -ArgumentList $arguments -WindowStyle Hidden -PassThru
        for ($i = 0; $i -lt 100; $i++) {
            if ($process.HasExited) { throw "MySQL failed to start. Check $dataDir\metro.err" }
            if (Test-MetroPort) { break }
            Start-Sleep -Milliseconds 300
        }
        if (!(Test-MetroPort)) { throw "Timed out starting MySQL. Check $dataDir\metro.err" }
    } finally {
        if ($bootstrap) { Remove-Item -LiteralPath $bootstrap -Force }
    }
}

# Confirm that the listening server owns this project's files before any operation.
$actual = Invoke-MetroClient 'mysql' @('--batch', '--raw', '--skip-column-names', '--execute=SELECT @@datadir')
if ([IO.Path]::GetFullPath($actual).TrimEnd('\','/') -ne $dataDir) {
    throw 'Port 3307 does not belong to this project.'
}
$batch = @('--batch','--default-character-set=utf8mb4','chongqing_metro')
function Initialize-MetroSchema([string]$Name) {
    foreach ($scriptName in '01_schema','02_indexes','03_seed','04_views','05_functions','06_procedures','07_triggers') {
        Write-Host "Initializing $scriptName"
        $script = Get-Content -LiteralPath "$PSScriptRoot\$scriptName.sql" -Encoding utf8 -Raw
        Invoke-MetroClient 'mysql' @('--batch','--default-character-set=utf8mb4',$Name) ("SET time_zone='+00:00';`n" + $script)
    }
}
if ($Action -eq 'Start') {
    $count = Invoke-MetroClient 'mysql' ($batch + '--skip-column-names') "SELECT COUNT(*) FROM information_schema.tables WHERE table_schema=DATABASE()"
    if ($count -eq '0') {
        Initialize-MetroSchema 'chongqing_metro'
    }
    $ready = Invoke-MetroClient 'mysql' ($batch + '--skip-column-names') "SELECT COUNT(*) FROM information_schema.triggers WHERE trigger_schema=DATABASE()"
    if ([int]$ready -lt 21) { throw 'Incomplete schema. Inspect the database before continuing. No automatic reset.' }
}
switch ($Action) {
    'Sql' {
        $script = Get-Content -LiteralPath $SqlFile -Encoding utf8 -Raw
        Invoke-MetroClient 'mysql' $batch ("SET time_zone='+00:00';`n" + $script)
    }
    'Stop' {
        Invoke-MetroClient 'mysqladmin' @('shutdown')
        Write-Host 'Project MySQL stopped.'
    }
    'Shell' { Invoke-MetroClient 'mysql' @('--default-character-set=utf8mb4', 'chongqing_metro') }
    'Backup' {
        $dir = Join-Path $PSScriptRoot 'backups'
        New-Item -ItemType Directory -Force -Path $dir | Out-Null
        $backup = Join-Path $dir "metro-$(Get-Date -Format yyyyMMdd-HHmmss-fff).sql"
        Invoke-MetroClient 'mysqldump' @('--single-transaction', '--routines', '--triggers', '--events', "--result-file=$backup.partial", 'chongqing_metro')
        Rename-Item -LiteralPath "$backup.partial" -NewName ([IO.Path]::GetFileName($backup))
        Write-Host "Backup saved to $backup"
    }
    default {
        Invoke-MetroClient 'mysql' @('--batch', 'chongqing_metro', '--execute=SELECT VERSION() AS mysql_version, DATABASE() AS db, @@port AS port, @@datadir AS data_directory')
    }
}
