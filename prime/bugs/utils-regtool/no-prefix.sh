# If KEY has no backslash where one is expected, regtool searches for one in the memory behind KEY
printf 'regtool check foo x\\HKCU\\Software\r\n' > x.bat
a=$(/cygdrive/c/Windows/System32/cmd.exe /c x.bat 2>&1 | grep -iE 'error|unknown')
case $a in Error*) echo "BUG: from cmd.exe, 'regtool check foo x\\HKCU\\Software': '$a', because it has taken \\HKCU\\Software from the next argument; expected an error about the key 'foo'";; *) echo "ok: $a";; esac
