# cygcheck -s must print each DLL once, whatever other files are next to it.
mkdir -p q; cp /bin/cygintl-8.dll q/cygfoo.dll; touch q/日本.txt q/日.txt
n=$(PATH=/test/q:$PATH cygcheck -s -d 2> /dev/null | grep -a -c 'q.cygfoo.dll')
if [[ $n == 1 ]]; then echo "ok: cygfoo.dll once"; else echo "BUG: cygcheck -s prints cygfoo.dll $n times, expected 1"; fi
