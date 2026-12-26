# SPDX-License-Identifier: GPL-2.0-or-later
# Runs the installer from release/ silently against fake OBS folders and checks where the files go.
# CI only: it installs into the real ProgramData and Program Files of the machine.
$ErrorActionPreference = 'Stop'

if ( $env:CI -eq $null ) {
    throw 'Test-Installer.ps1 requires a CI environment'
}

$ProjectRoot = Resolve-Path "$PSScriptRoot/../.."
$BuildSpec = Get-Content "${ProjectRoot}/buildspec.json" -Raw | ConvertFrom-Json
$Plugin = $BuildSpec.name
$Package = "${ProjectRoot}/release/${Plugin}-$($BuildSpec.version)-windows-x64"
$Setup = "${Package}-setup.exe"

$Modern = "$env:ProgramData\obs-studio\plugins\$Plugin"
$Uninstaller = "$env:ProgramFiles\$Plugin\unins000.exe"
$Work = Join-Path ([IO.Path]::GetTempPath()) 'installer-test'
$ObsKey = 'HKLM:\SOFTWARE\OBS Studio'
$Settings = "$env:APPDATA\obs-studio\plugin_config\$Plugin\settings.json"

function Check([bool] $Condition, [string] $What) {
    if ( ! $Condition ) { throw "FAILED: $What" }
    Write-Host "  ok: $What"
}

function Run([string] $File) {
    $Log = "$Work\$([IO.Path]::GetFileNameWithoutExtension($File)).log"
    $Process = Start-Process $File -Wait -PassThru -ArgumentList '/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', "/LOG=`"$Log`""
    if ( $Process.ExitCode -ne 0 -and (Test-Path $Log) ) { Get-Content $Log | Write-Host }
    return $Process.ExitCode
}

# An OBS folder with an obs64.exe of this version, registered the way the OBS installer does it.
function New-Obs([string] $Name, [string] $Version) {
    $Dir = "$Work\$Name"
    New-Item -ItemType Directory -Force "$Dir\bin\64bit" | Out-Null
    $Source = "$Work\obs.cs"
    "[assembly: System.Reflection.AssemblyFileVersion(`"$Version`")] class P { static void Main() {} }" | Set-Content $Source
    & "$env:windir\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo "/out:$Dir\bin\64bit\obs64.exe" $Source | Out-Host
    if ( $LASTEXITCODE -ne 0 ) { throw 'csc failed' }
    New-Item -Force $ObsKey -Value $Dir | Out-Null
    return $Dir
}

# Every file of $Expected is in $Actual with the same content, and nothing else.
function Test-SameFiles([string] $Expected, [string] $Actual) {
    $List = { param($Dir) Get-ChildItem $Dir -Recurse -File | ForEach-Object {
        "$($_.FullName.Substring((Resolve-Path $Dir).Path.Length)) $((Get-FileHash $_.FullName).Hash)" } | Sort-Object }
    return $null -eq (Compare-Object @(& $List $Expected) @(& $List $Actual))
}

Remove-Item $Work -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory $Work | Out-Null
Expand-Archive "${Package}.zip" "$Work\modern"
Expand-Archive "${Package}-legacy.zip" "$Work\legacy"
# What OBS 30-32 need: the same files with the DLL in bin\64bit
Copy-Item "$Work\modern\$Plugin" "$Work\old" -Recurse
New-Item -ItemType Directory "$Work\old\bin\64bit" | Out-Null
Move-Item "$Work\old\$Plugin.dll" "$Work\old\bin\64bit"
New-Item -ItemType File -Force $Settings -Value '{}' | Out-Null

Write-Host 'OBS is running'
$Obs = New-Obs 'obs33' '33.0.3'
$Mutex = [Threading.Mutex]::new($false, 'OBSStudioCore')
Check ((Run $Setup) -ne 0) 'the installer stops'
Check (! (Test-Path $Modern)) 'nothing is installed'
$Mutex.Dispose()

Write-Host 'OBS 29'
New-Obs 'obs29' '29.1.3' | Out-Null
Check ((Run $Setup) -ne 0) 'the installer stops'
Check (! (Test-Path $Modern)) 'nothing is installed'

Write-Host 'OBS 32'
$Obs = New-Obs 'obs' '32.2.2'
$LegacyDll = "$Obs\obs-plugins\64bit\$Plugin.dll"
$LegacyData = "$Obs\data\obs-plugins\$Plugin"
Copy-Item "$Work\legacy\obs-plugins", "$Work\legacy\data" $Obs -Recurse
Set-Content "$Obs\obs-plugins\64bit\other.dll" 'another plugin'
Check ((Run $Setup) -eq 0) 'installs'
Check (Test-SameFiles "$Work\old" $Modern) 'ProgramData has the files, the DLL is in bin\64bit'
Check (! (Test-Path $LegacyDll) -and ! (Test-Path $LegacyData)) 'the copy in the OBS folder is removed'
Check (Test-Path "$Obs\obs-plugins\64bit\other.dll") 'other plugins stay'
Check ((Run $Uninstaller) -eq 0) 'uninstalls'
Check (! (Test-Path $Modern)) 'the plugin is gone'

Write-Host 'OBS 32 updated to 33'
Check ((Run $Setup) -eq 0) 'installs for OBS 32'
New-Obs 'obs' '33.0.3' | Out-Null
Check ((Run $Setup) -eq 0) 'installs again for OBS 33'
Check (Test-SameFiles "$Work\modern\$Plugin" $Modern) 'ProgramData has the files of the archive'
Check ((Get-Content "$Modern\data\manifest.json" -Raw | ConvertFrom-Json).version -eq $BuildSpec.version) 'the manifest has the version'
Check ((Run $Uninstaller) -eq 0) 'uninstalls'
Check (! (Test-Path $Modern)) 'the plugin is gone'
Check (Test-Path $Settings) 'the settings stay'

Write-Host 'OBS not found'
Remove-Item $ObsKey -Recurse
Check ((Run $Setup) -eq 0) 'installs'
Check (Test-SameFiles "$Work\modern\$Plugin" $Modern) 'ProgramData has the files of the archive'
Check ((Run $Uninstaller) -eq 0) 'uninstalls'
