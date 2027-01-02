# Runs usrbin.exe (compile it first with ./run mount/usrbin.c) as SYSTEM with a scheduled
# task, in a second Cygwin in /tmp/r2, where the user has no process.
# ADMIN=1 is necessary.
s=/cygdrive/c/Windows/System32/schtasks.exe
r=/tmp/r2; rm -rf $r; mkdir -p $r/bin $r/etc $r/lib $r/tmp; cp /bin/cygwin1.dll /bin/ls.exe /test/usrbin.exe $r/bin
$s /create /f /tn winsup-bugs-mount /sc once /st 00:00 /ru SYSTEM /tr "$(cygpath -w $r/bin/usrbin.exe) 197608" > /dev/null
$s /run /tn winsup-bugs-mount
for i in 1 2 3 4 5 6 7 8 9 10; do sleep 1; grep -qE '^(ok|BUG)' $r/usrbin.out 2>/dev/null && break; done
cat $r/usrbin.out
$s /delete /f /tn winsup-bugs-mount
