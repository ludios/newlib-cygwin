# cygcheck -s should report the hook DLL wxvault.dll, which Windows loads into
# every program that uses user32.dll, if AppInit_DLLs in the registry names it.
# Without changing the registry: a copy of cygcheck, in which only the name of an
# imported DLL is changed from SHLWAPI.dll to wxvault.dll, a copy of shlwapi.dll.
mkdir -p /tmp/hook; cd /tmp/hook
LC_ALL=C sed 's/SHLWAPI\.dll/wxvault.dll/' /bin/cygcheck.exe > hook.exe
cp /cygdrive/c/Windows/System32/shlwapi.dll wxvault.dll
chmod +x hook.exe wxvault.dll
mv hook.exe wxvault.dll /bin/; cd /; rm -rf /tmp/hook
/bin/hook.exe -s -v < /dev/null > /tmp/hook.txt 2>&1 & pid=$!
loaded=0
while kill -0 $pid 2>/dev/null; do
  grep -qi 'wxvault\.dll' /proc/$pid/maps 2>/dev/null && loaded=1
done
wait $pid; s=$?
[ $loaded = 1 ] && [ $s = 0 ] || echo "wxvault.dll not loaded, or status $s: the test is useless"
if grep -aq 'Loaded hook DLL' /tmp/hook.txt; then echo "ok: found the loaded wxvault.dll"
else echo "BUG: wxvault.dll is loaded, but cygcheck -s prints no \"Loaded hook DLL\" and no \"Embassy Trust Suite\"; expected: both"; fi
rm -f /bin/hook.exe /bin/wxvault.dll
