<#
Replaces the cygwin1.dll of an installed Cygwin with the one next to this
script. Start this with install.cmd or undo.cmd; README.md describes how.

-Root  The directory that Cygwin is installed in, e.g. C:\cygwin64. If this is
       empty, the script looks for it.
-Undo  Put back the DLL that the last installation replaced.
#>
param([string] $Root, [switch] $Undo)

$ErrorActionPreference = 'Stop'

# Returns the directories of the installed Cygwins: what Cygwin's setup noted in
# the registry, and the usual ones.
function Find-Roots {
    $noted = 'HKLM:\SOFTWARE\Cygwin\setup', 'HKCU:\SOFTWARE\Cygwin\setup' |
        ForEach-Object { (Get-ItemProperty $_ -ErrorAction SilentlyContinue).rootdir }
    @($noted) + 'C:\cygwin64' + 'C:\cygwin' |
        Where-Object { $_ -and (Test-Path "$_\bin\cygwin1.dll") } |
        ForEach-Object { $_.TrimEnd('\') } |
        Sort-Object -Unique
}

# Returns the root directory to use: $given, or else the only Cygwin that there
# is, or else the one that the user picks.
function Select-Root([string] $given) {
    if ($given) {
        return $given.TrimEnd('\', '"')
    }
    $roots = @(Find-Roots)
    if ($roots.Count -eq 0) {
        throw 'No Cygwin found. Name its directory, e.g.: install.cmd D:\cygwin64'
    }
    if ($roots.Count -eq 1) {
        return $roots[0]
    }
    for ($i = 0; $i -lt $roots.Count; $i++) {
        Write-Host "  $($i + 1): $($roots[$i])"
    }
    $answer = Read-Host 'Which Cygwin? Type its number'
    if ($answer -notin 1..$roots.Count) {
        throw "There is no number '$answer'."
    }
    return $roots[[int] $answer - 1]
}

# Returns what matters about the cygwin1.dll at $path: whether it is for x86-64,
# and the version of the interface that it offers to programs.
function Read-Dll([string] $path) {
    $bytes = [IO.File]::ReadAllBytes($path)
    $text  = [Text.Encoding]::GetEncoding(28591).GetString($bytes)
    if ($text -notmatch '%%% Cygwin api minor: (\d+)') {
        throw "$path is not a Cygwin DLL."
    }
    $api     = [int] $Matches[1]
    $machine = [BitConverter]::ToUInt16($bytes, [BitConverter]::ToInt32($bytes, 0x3c) + 4)
    [pscustomobject] @{ Is64 = $machine -eq 0x8664; Api = $api }
}

# Tells whether some process uses the DLL at $path. Windows doesn't let anyone
# open such a file for writing.
function Test-InUse([string] $path) {
    try {
        [IO.File]::Open($path, 'Open', 'ReadWrite', 'None').Close()
        return $false
    } catch [IO.IOException] {
        return $true
    }
}

# Returns once no process uses the DLL at $path.
function Wait-UntilUnused([string] $path) {
    while (Test-InUse $path) {
        $users = @(Get-Process | Where-Object { $_.Modules.FileName -contains $path })
        Write-Host ''
        Write-Host 'These programs are using Cygwin now:'
        $users | ForEach-Object { Write-Host "  $($_.ProcessName) (process $($_.Id))" }
        $answer = Read-Host 'Close them, then press Enter. Or type k and press Enter to end them all'
        if ($answer -eq 'k') {
            $users | Stop-Process -Force -ErrorAction SilentlyContinue
            Start-Sleep 1
        }
    }
}

# Throws if programs that work with the DLL at $installed might not work with the
# one at $new.
function Assert-Replaceable([string] $installed, [string] $new) {
    $oldInfo = Read-Dll $installed
    $newInfo = Read-Dll $new
    if ($newInfo.Is64 -ne $oldInfo.Is64) {
        throw "$installed is not for x86-64, but $new is. This Cygwin is too old."
    }
    if ($newInfo.Api -lt $oldInfo.Api) {
        throw ("$installed is newer (API $($oldInfo.Api)) than $new (API $($newInfo.Api)), " +
               'so some programs might not start with it.')
    }
}

# Copies the contents of the DLL at $from into the one at $to. If that exists, it
# keeps its permissions: Windows doesn't load a DLL that isn't executable.
function Copy-Dll([string] $from, [string] $to) {
    [IO.File]::Copy($from, $to, $true)
}

# Returns the version that uname.exe in $bin prints, or $null if it doesn't run.
function Get-RunningVersion([string] $bin) {
    $version = & "$bin\uname.exe" -srv
    if ($LASTEXITCODE -eq 0) {
        $version
    }
}

function Main {
    $Root      = Select-Root $Root
    $bin       = "$Root\bin"
    $installed = "$bin\cygwin1.dll"
    $backup    = "$bin\cygwin1-previous.dll"
    $new       = if ($Undo) { $backup } else { "$PSScriptRoot\cygwin1.dll" }
    foreach ($file in $installed, $new) {
        if (-not (Test-Path $file)) {
            throw "$file does not exist."
        }
    }

    $me = [Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()
    if (-not $me.IsInRole('Administrators')) {
        # Do it all again in a new window, as an administrator.
        $arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -Root `"$Root`""
        if ($Undo) {
            $arguments += ' -Undo'
        }
        Start-Process powershell -Verb RunAs -ArgumentList $arguments
        exit
    }

    Write-Host "Installing $new as $installed"
    if (-not $Undo) {
        Assert-Replaceable $installed $new
    }
    Wait-UntilUnused $installed
    if (-not $Undo) {
        Copy-Dll $installed $backup
    }
    Copy-Dll $new $installed

    $version = Get-RunningVersion $bin
    if ($version) {
        Write-Host "Done. This Cygwin is now: $version" -ForegroundColor Green
    } elseif ($Undo) {
        throw 'Cygwin programs do not start. Reinstall the package "cygwin" with Cygwin''s setup.'
    } else {
        Copy-Dll $backup $installed
        throw 'Cygwin programs did not start with the new DLL, so the previous one is back.'
    }
}

try {
    Main
} catch {
    Write-Host "Failed: $_" -ForegroundColor Red
}
Read-Host 'Press Enter to close this window' | Out-Null
