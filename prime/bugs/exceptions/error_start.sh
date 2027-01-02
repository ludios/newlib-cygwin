# Needs handled.exe in /test ("./run exceptions/handled.c" puts it there)
rm -f /test/error_start.log
CYGWIN='error_start:C:\b\exceptions\test\handled.exe' timeout -s KILL 5 ./handled > /dev/null 2>&1
if [ -e /test/error_start.log ]; then echo "BUG: error_start runs its command for a SIGSEGV that the program handles; expected: only for fatal errors"; else echo "ok: error_start didn't run its command"; fi
