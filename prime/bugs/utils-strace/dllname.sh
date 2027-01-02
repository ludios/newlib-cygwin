# The names of DLLs are cut off at the first character above U+00FF.
export LC_ALL=C.UTF-8; d=/tmp/日本; mkdir -p $d; cp /bin/cygwin1.dll /bin/true.exe $d
echo "cd $d; ./true; :" > /tmp/s; strace -o /tmp/o sh /tmp/s 2> /dev/null
l=$(grep -a -m1 'loaded C:.*strace.tmp' /tmp/o)
case $l in *cygwin1.dll*) echo "ok: $l";; *) echo "BUG: $l, expected $(cygpath -w $d)\\cygwin1.dll";; esac
rm -r $d
