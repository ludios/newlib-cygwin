# Any user can end cygserver by asking for the gid 4097 (see badid.c).
/usr/sbin/cygserver > /dev/null 2>&1 & p=$!
sleep 3
/cygdrive/c/Windows/System32/cmd.exe /c "getent.exe passwd SYSTEM" > /dev/null
kill -0 $p || echo "cygserver didn't start"
/cygdrive/c/Windows/System32/cmd.exe /c "getent.exe group 4097"
sleep 1
if kill -0 $p 2> /dev/null; then echo "ok cygserver still runs"; /usr/sbin/cygserver -S; else wait $p; echo "BUG cygserver ended with status $? after \"getent group 4097\", expected that it goes on"; fi
