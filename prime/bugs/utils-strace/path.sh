# strace lets Windows search for the program, instead of looking into PATH.
mkdir -p /tmp/a /tmp/b; cp /bin/true.exe /tmp/a/zz.exe; cp /bin/false.exe /tmp/b/zz.exe; cp /bin/true.exe /tmp/a/prog-1.2.exe
PATH=/tmp/a:$PATH; cd /tmp/b
prog-1.2; strace -o /dev/null prog-1.2 && echo "ok: found prog-1.2" || echo "BUG: strace can't start prog-1.2, but the shell can"
zz; strace -o /dev/null zz && echo "ok: ran zz from PATH" || echo "BUG: strace ran zz from the current directory, but PATH has /tmp/a"
