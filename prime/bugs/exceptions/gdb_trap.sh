# Needs gdb_prog.exe in /test (./run exceptions/gdb_prog.c puts it there)
timeout 20 gdb -batch -ex 'handle SIGALRM nostop noprint pass' -ex run -ex continue -ex continue ./gdb_prog > gdb.out 2>&1
n=$(grep -c 'received signal SIGTRAP' gdb.out)
if [ $n -gt 0 ]; then echo "BUG: gdb stopped $n times with SIGTRAP in a program without breakpoints, because SIGALRM hit computing code: $(grep -m1 SIGTRAP gdb.out)"; else echo "ok: no SIGTRAP; $(grep handled gdb.out)"; fi
