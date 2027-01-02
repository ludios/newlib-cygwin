# A Windows program starts a Cygwin program with a COM port as its stdout/stdin.
b=$(cygpath -w /bin)
printf '@echo off\r\n%s\\echo.exe hi > COM1\r\n' "$b" > r1.bat
printf '@echo off\r\n%s\\echo.exe hi > COM2\r\n' "$b" > r2.bat
cmd=$(cygpath -S)/cmd.exe
for i in 1 2; do
  out=$("$cmd" /c r$i.bat 2>&1 < /dev/null); s=$?
  if [[ $s$out == 0 ]]; then echo "ok: echo.exe hi > COM$i"; else echo "BUG: echo.exe hi > COM$i: $out (expected: no error)"; fi
done
