# The DLL turns some names of Windows variables into upper case; "newgrp -l"
# doesn't, although it claims to make the environment of a login.
export PATH=$PATH:/cygdrive/c/Windows/System32
want=$(cmd.exe /c "$(cygpath -w /bin/bash.exe) -c 'echo \$SYSTEMROOT,\$COMSPEC,\$WINDIR,\$PROGRAMFILES'" < /dev/null)
got=$(newgrp -l Users /bin/bash -c 'echo $SYSTEMROOT,$COMSPEC,$WINDIR,$PROGRAMFILES')
[ "$got" = "$want" ] && r=ok || r=BUG
echo "$r: \$SYSTEMROOT,\$COMSPEC,\$WINDIR,\$PROGRAMFILES after \"newgrp -l\": \"$got\", expected \"$want\""
