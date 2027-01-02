# cygcheck PROGRAM calls cygwin_info() for cygwin1.dll, so it must print its version, as cygcheck -s does.
n=$(cygcheck /bin/ls.exe | grep -c 'Cygwin DLL version info') m=$(cygcheck -s -d 2> /dev/null | grep -c 'Cygwin DLL version info')
if (( n )); then echo ok; else echo "BUG: cygcheck ls.exe prints 'Cygwin DLL version info' $n times, expected 1 (cygcheck -s: $m)"; fi
