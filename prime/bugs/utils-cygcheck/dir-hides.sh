# A directory in PATH mustn't hide a program of that name in a later directory.
mkdir -p d/ls; export PATH=/test/d:$PATH
echo "bash finds $(type -P ls)"
out=$(cygcheck ls 2>&1); s=$?
if [[ $s == 0 ]]; then echo "ok: cygcheck ls"; else echo "BUG: cygcheck ls: status $s: $(head -1 <<< "$out")"; fi
