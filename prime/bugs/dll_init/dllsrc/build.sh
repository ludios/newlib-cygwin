CC="x86_64-pc-cygwin-gcc -std=gnu17 -w -g -O1 -D_GNU_SOURCE -isystem /src/winsup/cygwin/include -isystem /build/x86_64-pc-cygwin/newlib/targ-include -isystem /src/newlib/libc/include -L/build/x86_64-pc-cygwin/winsup/cygwin"
d=$(mktemp -d); cd $d; tar xf -
$CC -shared -o fail.dll fail.c >&2
$CC -shared -o dep.dll dep.c >&2
$CC -shared -o user.dll user.c dep.dll >&2
$CC -shared -nostdlib -Wl,-e,DllMain -Wl,--image-base=0x180000000 -Wl,--disable-dynamicbase -o nat1.dll native.c >&2
cp nat1.dll nat2.dll
$CC -shared -o detach0.dll detach0.c >&2
$CC -shared -o atex.dll atex.c >&2
tar cf - *.dll; rm -rf $d
