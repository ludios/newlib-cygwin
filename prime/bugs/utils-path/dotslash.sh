# cygcheck and strace take ".//x" for "/x".
cd $(mktemp -d); cp /bin/ls.exe prog.exe
.//prog.exe -d . > /dev/null && echo ".//prog.exe runs"
out=$(cygcheck .//prog.exe 2>&1) && echo "ok: cygcheck .//prog.exe" || echo "BUG: cygcheck .//prog.exe prints '${out%$'\n'}', expected the list of DLLs"
strace -o .//trace-$$ /bin/ls.exe -d / > /dev/null
[[ -s ./trace-$$ ]] && echo "ok: strace -o .//trace-$$" || echo "BUG: strace -o .//trace-$$ writes to $(ls /trace-$$), expected $PWD/trace-$$"
