# Install ONLY the independent POCSAG relay on the existing central PC.
# Run on Windows as administrator after lab qualification. Does not edit Caddy, DuckDNS or SDR-Relais.
#Requires -RunAsAdministrator
[CmdletBinding()]
param([string]$Destination = 'E:\POCSAG-DEV\RELAIS-POCSAG')
$ErrorActionPreference = 'Stop'
$root = [System.IO.Path]::GetFullPath($Destination)
if (-not $root.StartsWith('E:\',[StringComparison]::OrdinalIgnoreCase) -or $root -eq 'E:\') { throw 'Destination dédiée sur E: obligatoire.' }
if (-not (Test-Path 'E:\')) { throw 'Disque E: indisponible.' }
$task = 'POCSAG-Relais'
if (Get-ScheduledTask -TaskName $task -ErrorAction SilentlyContinue) { throw 'Relais POCSAG déjà installé. Sauvegarder et vérifier avant toute mise à jour.' }
if (Test-Path $root) { throw 'Destination déjà existante. Aucune modification effectuée.' }
if (Get-NetTCPConnection -LocalPort 18446 -State Listen -ErrorAction SilentlyContinue) { throw 'Port local 18446 déjà utilisé.' }
$node = (Get-Command node.exe -ErrorAction Stop).Source
$source = Join-Path $PSScriptRoot 'pocsag-relay.mjs'
if (-not (Test-Path $source)) { throw 'Fichier du relais manquant.' }
$registered = $false
try {
    New-Item -ItemType Directory -Path $root | Out-Null
    Copy-Item $source (Join-Path $root 'pocsag-relay.mjs')
    $action = New-ScheduledTaskAction -Execute $node -Argument ('"' + (Join-Path $root 'pocsag-relay.mjs') + '"') -WorkingDirectory $root
    $principal = New-ScheduledTaskPrincipal -UserId 'NT AUTHORITY\LOCAL SERVICE' -LogonType ServiceAccount
    $trigger = New-ScheduledTaskTrigger -AtStartup
    $settings = New-ScheduledTaskSettingsSet -RestartCount 3 -RestartInterval (New-TimeSpan -Minutes 1) -ExecutionTimeLimit ([TimeSpan]::Zero) -MultipleInstances IgnoreNew -StartWhenAvailable
    Register-ScheduledTask -TaskName $task -Action $action -Trigger $trigger -Settings $settings -Principal $principal | Out-Null
    $registered = $true
    Start-ScheduledTask -TaskName $task
    $ready = $false
    for ($i=0; $i -lt 15; $i++) {
      Start-Sleep -Seconds 1
      try {
        $health = Invoke-RestMethod 'http://127.0.0.1:18446/pocsag/v2/capabilities' -TimeoutSec 2
        if ($health.protocol -eq 2 -and $health.passwordLogin -eq $true) {$ready = $true; break}
      } catch {}
    }
    if (-not $ready) { throw 'Le relais local n’a pas confirmé le protocole 2.' }
    Write-Host 'Relais POCSAG local validé. Configurer séparément la seule route /pocsag/* du site HTTPS existant.'
} catch {
    if ($registered) { Stop-ScheduledTask -TaskName $task -ErrorAction SilentlyContinue; Unregister-ScheduledTask -TaskName $task -Confirm:$false -ErrorAction SilentlyContinue }
    # Keep a failed candidate for inspection; never recursively delete an arbitrary E: directory.
    throw
}
