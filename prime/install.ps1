<#
Replaces the cygwin1.dll, cygserver.exe, cygpath.exe and setfacl.exe of an
installed Cygwin with those next to this script. Start this with install.cmd or
undo.cmd; README.md describes how.

-Root  The directory that Cygwin is installed in, e.g. C:\cygwin64. If this is
       empty, the script looks for it.
-Undo  Put back the files that the last installation replaced.
#>
param([string] $Root, [switch] $Undo)

$ErrorActionPreference = 'Stop'

# What this script installs, and where it belongs
$Files = 'bin\cygwin1.dll', 'bin\cygpath.exe', 'bin\setfacl.exe', 'usr\sbin\cygserver.exe'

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
        return (Resolve-Path -LiteralPath $given.TrimEnd('\', '/', '"')).ProviderPath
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

# Throws if programs that work with the DLL at $installed might not work with the
# one at $new.
function Assert-Replaceable([string] $installed, [string] $new) {
    $oldInfo = Read-Dll $installed
    $newInfo = Read-Dll $new
    if (-not $oldInfo.Is64) {
        throw "$installed is not for x86-64, but $new is."
    }
    if ($newInfo.Api -lt $oldInfo.Api) {
        throw ("$installed is newer (API $($oldInfo.Api)) than $new (API $($newInfo.Api)), " +
               'so some programs might not start with it.')
    }
}

# Tells whether the files at $a and $b have the same contents.
function Test-Same([string] $a, [string] $b) {
    (Get-FileHash $a).Hash -eq (Get-FileHash $b).Hash
}

# Returns a new name for the file at $path, which Remove-Unused recognizes.
function Get-UnusedName([string] $path) {
    $path -replace '(\.\w+)$', "-unused-$([Guid]::NewGuid())`$1"
}

# Renames the file at $from, if there is one. Windows allows that even while
# programs use it, but not to delete it.
function Rename-File([string] $from, [string] $to) {
    if (Test-Path $from) {
        [IO.File]::Move($from, $to)
    }
}

# Deletes the files in $root whose names are from Get-UnusedName. Those that
# programs still use stay until this script runs again.
function Remove-Unused([string] $root) {
    $Files | ForEach-Object { "$root\$_" -replace '(\.\w+)$', '-unused-*$1' } |
        Get-ChildItem -ErrorAction SilentlyContinue |
        Remove-Item -ErrorAction SilentlyContinue
}

# Puts our version of each of $files in place of the installed one, which becomes
# the backup. Programs that use that one go on with it.
function Install-Ours($files) {
    foreach ($file in $files) {
        Write-Host "Installing $($file.Ours) as $($file.Installed)"
        $new = Get-UnusedName $file.Installed
        [IO.File]::Copy($file.Ours, $new)
        # This also copies the permissions of the installed file: Windows doesn't
        # load a DLL that isn't executable.
        [IO.File]::Replace($new, $file.Installed, $file.Backup)
    }
}

# Puts back the backup of each of $files that has one. It isn't copied, because
# programs that still use it can only call fork() if they find the same file.
function Restore-Files($files) {
    foreach ($file in $files | Where-Object { Test-Path $_.Backup }) {
        Write-Host "Putting back $($file.Installed)"
        $unused = Get-UnusedName $file.Installed
        Rename-File $file.Installed $unused
        try {
            [IO.File]::Move($file.Backup, $file.Installed)
        } catch {
            Rename-File $unused $file.Installed
            throw
        }
    }
}

# Tells which of $programs, those that used our files before we replaced them, are
# still running, and ends them if the user wants that.
function Show-OldPrograms($programs) {
    while ($programs = @($programs | Where-Object { -not $_.HasExited })) {
        Write-Host ''
        Write-Host 'These programs were running already, so they may still use the files from before:'
        foreach ($program in $programs) {
            Write-Host "  $($program.ProcessName) (process $($program.Id))"
        }
        Write-Host 'You can go on using them, e.g. to save your work. But most of them can''t start'
        Write-Host 'other programs until you restart them. New terminals work.'
        if ((Read-Host 'Press Enter to let them run. Or type k and press Enter to end them all') -ne 'k') {
            return
        }
        $programs | Stop-Process -Force -ErrorAction SilentlyContinue
        $programs | Wait-Process -Timeout 5 -ErrorAction SilentlyContinue
    }
}

# Returns the version that uname.exe in $bin prints. Throws if it doesn't.
function Get-RunningVersion([string] $bin) {
    # Otherwise, a warning on stderr would count as an error.
    $ErrorActionPreference = 'Continue'
    $output = @(& "$bin\uname.exe" -srv 2>&1 | ForEach-Object { "$_" })
    $version = $output -cmatch '^CYGWIN_NT'
    if ($LASTEXITCODE -ne 0 -or -not $version) {
        throw "Cygwin programs do not start with this DLL. $output"
    }
    $version
}

# Installs our $Files in $root, or with $undo, puts back those that the last
# installation replaced.
function Install-Files([string] $root, [bool] $undo) {
    $all = foreach ($file in $Files) {
        $installed = "$root\$file"
        $backup    = $installed -replace '(\.\w+)$', '-previous$1'
        $ours      = "$PSScriptRoot\$(Split-Path -Leaf $file)"
        [pscustomobject] @{
            Installed = $installed
            Backup    = $backup
            OldBackup = Get-UnusedName $installed
            Ours      = $ours
            New       = if ($undo) { $backup } else { $ours }
        }
    }
    $dll = $all[0]
    foreach ($file in @($dll.Installed) + @(if (-not $undo) { $all.Ours })) {
        if (-not (Test-Path $file)) {
            throw "$file does not exist."
        }
    }
    if ($undo -and -not ($all.Backup | Where-Object { Test-Path $_ })) {
        throw "$root has no previous files, such as $($dll.Backup)."
    }
    # Leave programs alone that aren't installed, or weren't back then.
    $present = $all | Where-Object { Test-Path $(if ($undo) { $_.Backup } else { $_.Installed }) }
    $changed = @($present | Where-Object {
        -not (Test-Path $_.Installed) -or -not (Test-Same $_.Installed $_.New) })
    if (-not $changed) {
        Write-Host "$root has these files already."
        return
    }

    if (-not $undo) {
        Assert-Replaceable $dll.Installed $dll.Ours
    } elseif ((Test-Path $dll.Backup) -and -not (Test-Same $dll.Installed $dll.Ours)) {
        Write-Host "$($dll.Installed) isn't the DLL in $PSScriptRoot. Maybe Cygwin's setup has updated it."
        if ((Read-Host 'Type y and press Enter to put back the previous one anyway') -ne 'y') {
            return
        }
    }
    # While we have the handle of a program, no other one can get its number.
    $programs = @(Get-Process | Where-Object {
        $_.Modules.FileName | Where-Object { $_ -in $changed.Installed }
    } | Where-Object { try { $_.Handle } catch {} })
    $moved = @()
    try {
        if ($undo) {
            Restore-Files $changed
        } else {
            # Move all backups away, so that undoing only undoes this installation.
            foreach ($file in $all) {
                Rename-File $file.Backup $file.OldBackup
                $moved += $file
            }
            Install-Ours $changed
        }
        $version = Get-RunningVersion "$root\bin"
    } catch {
        if ($undo) {
            throw "$_ Try again, or reinstall the package `"cygwin`" with Cygwin's setup."
        }
        Restore-Files $moved
        foreach ($file in $moved) {
            Rename-File $file.OldBackup $file.Backup
        }
        Remove-Unused $root
        throw "$_ So the previous files are back."
    }
    Write-Host "Done. This Cygwin is now: $version" -ForegroundColor Green
    Show-OldPrograms $programs
}

function Main {
    $Root = Select-Root $Root

    $me = [Security.Principal.WindowsPrincipal] [Security.Principal.WindowsIdentity]::GetCurrent()
    if (-not $me.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
        # Do it all again in a new window, as an administrator.
        $arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`" -Root `"$Root`""
        if ($Undo) {
            $arguments += ' -Undo'
        }
        Start-Process powershell -Verb RunAs -ArgumentList $arguments
        exit
    }

    Install-Files $Root $Undo
    Remove-Unused $Root
}

try {
    Main
} catch {
    Write-Host "Failed: $_" -ForegroundColor Red
}
Read-Host 'Press Enter to close this window' | Out-Null
