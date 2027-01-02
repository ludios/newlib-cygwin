# cygcheck mustn't crash if symlinks form a loop.
export CYGWIN=winsymlinks:sys; rm -f loop1 loop2; ln -s loop2 loop1; ln -s loop1 loop2
{ cygcheck ./loop1 > loop.out 2>&1; s=$?; } 2> /dev/null
n=$(grep -c -- '->' loop.out)
if (( n > 100 )); then echo "BUG: cygcheck ./loop1 follows $n links, then ends with status $s"; else echo "ok: status $s after $n links"; fi
