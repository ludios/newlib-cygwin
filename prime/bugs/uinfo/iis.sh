# See iis.c.
root=$(cygpath -w / | sed 's/\\$//')
S=/cygdrive/c/Windows/System32/schtasks.exe
printf 'export PATH=/bin\ncd /test\n./iis.exe > iis.out 2>&1\necho done >> iis.out\n' > /test/iis_in.sh
printf '%s\\bin\\bash.exe /test/iis_in.sh\r\n' "$root" > /test/iis.cmd; chmod +x /test/iis.cmd
$S /create /f /tn winsup-uinfo /tr "$root\\test\\iis.cmd" /sc once /st 23:59 /ru SYSTEM > /dev/null
$S /run /tn winsup-uinfo > /dev/null
for ((i = 0; i < 40; i++)); do grep -qs ^done /test/iis.out && break; sleep .5; done
$S /delete /f /tn winsup-uinfo > /dev/null
cat /test/iis.out; rm -f /test/iis.out /test/iis_in.sh /test/iis.cmd
