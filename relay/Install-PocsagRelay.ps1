# Install ONLY the independent POCSAG relay on the existing central PC.
# Run on Windows as administrator after lab qualification. Does not edit Caddy, DuckDNS or SDR-Relais.
#Requires -RunAsAdministrator
[CmdletBinding()]
param([switch]$MaintenanceApproved)
$ErrorActionPreference = 'Stop'
if(!$MaintenanceApproved){throw 'Autorisation explicite de maintenance requise.'}
$root = 'C:\Program Files\POCSAG-Relais'
foreach($dir in @('C:\Program Files',$root)){
    if((Test-Path -LiteralPath $dir) -and ((Get-Item -LiteralPath $dir -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)){
        throw 'Dossier redirigé interdit.'
    }
}
$task = 'POCSAG-Relais'
if (Get-ScheduledTask -TaskName $task -ErrorAction SilentlyContinue) { throw 'Relais POCSAG déjà installé. Sauvegarder et vérifier avant toute mise à jour.' }
if (Test-Path $root) { throw 'Destination déjà existante. Aucune modification effectuée.' }
if (Get-NetTCPConnection -LocalPort 18446 -State Listen -ErrorAction SilentlyContinue) { throw 'Port local 18446 déjà utilisé.' }
$node = 'C:\Program Files\nodejs\node.exe'
if(!(Test-Path -LiteralPath $node -PathType Leaf)){throw 'Node.js local requis.'}
foreach($entry in @((Split-Path $node -Parent),$node)){
    if((Get-Item -LiteralPath $entry).Attributes -band [IO.FileAttributes]::ReparsePoint){throw 'Node.js doit être autonome sur C:.'}
}
if([Environment]::GetEnvironmentVariable('POCSAG_PORT','Machine') -notin @($null,'','18446')){throw 'Port du relais incompatible.'}
$source = Join-Path $PSScriptRoot 'pocsag-relay.mjs'
if (-not (Test-Path $source)) { throw 'Fichier du relais manquant.' }
$registered = $false
try {
    New-Item -ItemType Directory -Path $root | Out-Null
    Copy-Item $source (Join-Path $root 'pocsag-relay.mjs')
    if((Get-FileHash $source).Hash -ne (Get-FileHash (Join-Path $root 'pocsag-relay.mjs')).Hash){throw 'Copie du relais non conforme.'}
    $action = New-ScheduledTaskAction -Execute $node -Argument 'pocsag-relay.mjs' -WorkingDirectory $root
    # Resolve the built-in LocalService SID on the target Windows language.
    $serviceUser = ([Security.Principal.SecurityIdentifier]::new('S-1-5-19')).Translate([Security.Principal.NTAccount]).Value
    $principal = New-ScheduledTaskPrincipal -UserId $serviceUser -LogonType ServiceAccount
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
    if (-not $ready) { throw 'Protocole 2 non confirmé par le relais local.' }
    Write-Host 'Relais POCSAG local validé. Configurer séparément la seule route /pocsag/* du site HTTPS existant.'
} catch {
    if ($registered) { Stop-ScheduledTask -TaskName $task -ErrorAction SilentlyContinue; Unregister-ScheduledTask -TaskName $task -Confirm:$false -ErrorAction SilentlyContinue }
    # Keep a failed candidate for inspection; never recursively delete the destination.
    throw
}
