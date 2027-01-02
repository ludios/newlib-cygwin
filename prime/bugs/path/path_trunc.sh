C=/cygdrive/c/Windows/System32/cmd.exe; echo > /test/file
p=$(PATH="/usr/bin:/nodir/../foo:/cygdrive/c/Windows" $C /c "echo %PATH%"); echo "/usr/bin:/nodir/../foo:/cygdrive/c/Windows -> $p"
q=$(PATH="/usr/bin:/test/file/x:/cygdrive/c/Windows" $C /c "echo %PATH%"); echo "/usr/bin:/test/file/x:/cygdrive/c/Windows -> $q"
cygpath -pw "/usr/bin:/nodir/../foo:/cygdrive/c/Windows"
case "$p" in *Windows*) echo ok;; *) echo "BUG: Windows programs get '$p' as %PATH%, without C:\\Windows, expected all elements that can be converted";; esac
