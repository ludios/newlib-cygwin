export LANG=C.UTF-8
mkdir /tmp/gi; cd /tmp/gi
echo hello > "$(printf 'r\xe9sum\xe9.txt')"; echo hello > ok.txt
n=$(grep -r --include='*.txt' hello . | wc -l); 
if [ $n = 2 ]; then echo "ok: grep --include='*.txt' searched $n files, expected 2"; else echo "BUG: grep --include='*.txt' searched $n files, expected 2"; fi
n=$(dash -c 'for f in *; do case $f in *.txt) echo x;; esac; done' | wc -l); echo "dash: $n"
cd /; rm -r /tmp/gi
