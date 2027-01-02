# Needs /test/rewinddir.exe (./run fhandler-dev/rewinddir.c).
# fhandler_dev::readdir() writes L"\\Device\\Harddisk0\\Partition0" into a buffer
# of 17 wchar_t. Stops before and after the first __small_swprintf() there, in the
# unchanged DLL (the offsets are only right for that one), where buf is at
# rsp + 0x50 and the variable dev at rsp + 0x80.
text=$(gdb -q -batch -ex 'break main' -ex run -ex 'info sharedlibrary' -ex kill /test/rewinddir.exe 2>&1 | sed -n 's/^\(0x[0-9a-f]*\) .*cygwin1.dll.*/\1/p')
before=$((text - 0x1000 + 0x1801138bc - 0x180040000)) after=$((text - 0x1000 + 0x1801138c1 - 0x180040000))
out=$(gdb -q -batch -ex 'set confirm off' -ex 'break main' -ex run -ex "break *$before" -ex "break *$after" -ex continue \
  -ex 'x/i $pc' -ex 'printf "before: dev = %#lx %#lx\n", *(long*)($rsp+0x80), *(long*)($rsp+0x88)' -ex continue \
  -ex 'printf "length %d\n", $eax' -ex 'x/32hx $rsp+0x50' \
  -ex 'printf "after: dev = %#lx %#lx\n", *(long*)($rsp+0x80), *(long*)($rsp+0x88)' -ex kill /test/rewinddir.exe 2>&1)
echo "$out" | tail -n 15
len=$(echo "$out" | sed -n 's/^length //p')
[ "${len:-0}" -ge 17 ] && echo "BUG: $((len + 1)) wchar_t written into buf, which has 17" || echo "ok: length '$len', buf has 17"
