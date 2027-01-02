# If cygcheck -s can't open a DLL, it mustn't print a random date.
unset CYGWIN; mkdir -p q2; ln -sf /bin/cygintl-8.dll q2/cygbar.dll
line=$(PATH=/test/q2:$PATH cygcheck -s -d 2> /dev/null | grep -a 'q2.cygbar.dll')
if [[ $line =~ [0-9]k\ [0-9/]+ && ! $line =~ k\ 20[0-9][0-9]/[01][0-9]/[0-3][0-9]\  ]]; then echo "BUG: cygcheck -s prints '$line'"; else echo "ok: '$line'"; fi
