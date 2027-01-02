# regtool -e get doesn't know the environment if a Cygwin program starts it
K=/HKCU/Software/winsup-bugs/utils-regtool
regtool add /HKCU/Software/winsup-bugs; regtool add $K 2>/dev/null; export FOOBAR='C:\some\directory'
regtool -e set $K/exp '%FOOBAR%\x'; a=$(regtool -e get $K/exp)
case $a in C:*) echo "ok: $a";; *) echo "BUG: regtool -e get: '$a', expected '$FOOBAR\\x'";; esac
printf 'set FOOBAR=C:\\some\\directory\r\nregtool -e get %s/exp\r\n' $K > x.bat; /cygdrive/c/Windows/System32/cmd.exe /c x.bat
