# In /bin, cygcheck -s mustn't claim that there are several cygwin1.dlls.
cd /bin
out=$(cygcheck -s -d 2> /dev/null); n=$(ls -d ${PATH//://cygwin1.dll }/cygwin1.dll 2> /dev/null | wc -l)
echo "directories in PATH with cygwin1.dll: $n"
if [[ $out == *"multiple cygwin1.dlls"* ]]; then echo "BUG: cygcheck -s prints '$(grep multiple <<< "$out")', and lists these:"; grep 'cygwin1.dll$' <<< "$out"; else echo "ok: no warning"; fi
