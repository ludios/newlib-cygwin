# strace shows the argument of getsid() as its result, and garbage as its argument.
cd /test; strace -o gs.txt "$(type -P python3.12).exe" -c 'import os; print(os.getsid(0))'
l=$(grep -a "= getsid(" gs.txt | tail -1 | sed 's/.*getsid: //'); rm -f gs.txt
[[ $l == *"getsid(0)"* ]] && echo "ok: strace shows '$l'" || echo "BUG: strace shows '$l', expected the SID and getsid(0)"
