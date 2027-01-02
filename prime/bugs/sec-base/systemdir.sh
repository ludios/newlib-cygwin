# A service that runs as SYSTEM makes a directory with mode 0700 where SYSTEM,
# CREATOR OWNER and Users have inheritable entries, as in C:\ProgramData.
# Run with ADMIN=1. It makes a scheduled task for a moment, to become SYSTEM.
S=/cygdrive/c/Windows/System32 T=winsup-sec-base
chmod 755 /bin/cygwin1.dll	# SYSTEM must be able to load it
rm -rf /test/sysm; $S/cmd /c 'mkdir sysm'; cd sysm
$S/icacls . /inheritance:r /grant:r '*S-1-5-18:(OI)(CI)F' /grant:r '*S-1-5-32-544:(OI)(CI)F' /grant:r '*S-1-3-0:(OI)(CI)(IO)F' /grant:r '*S-1-5-32-545:(OI)(CI)RX' > /dev/null
cat > run.sh <<'X'
PATH=/bin; cd /test/sysm
umask 077; mkdir dir
e=$(chmod 700 dir 2>&1) && e=success
mkdir done; echo "$e" > chmod.txt
X
$S/schtasks /create /f /tn $T /ru SYSTEM /sc once /st 00:00 /tr "$(cygpath -w /bin/bash.exe) /test/sysm/run.sh" > /dev/null 2>&1
$S/schtasks /run /tn $T > /dev/null
for i in $(seq 60); do [ -s chmod.txt ] && break; sleep 0.5; done
$S/schtasks /delete /f /tn $T > /dev/null
m=$(stat -c %a dir)
[ "$m" = 700 ] && r=ok || r=BUG
echo "$r: mkdir() of $(stat -c %U dir) with umask 077: mode $m, expected 700; $($S/icacls dir | grep Users)"
c=$(cat chmod.txt)
[ "$c" = success ] && r=ok || r=BUG
echo "$r: chmod 700 dir: $c, expected success"
rm -rf /test/sysm
