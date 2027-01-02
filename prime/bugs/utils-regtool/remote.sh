# regtool get //HOST/PREFIX/NAME uses the local registry
a=$(regtool get //nosuchhost/HKU/foo 2>&1 | head -1); b=$(regtool get //nosuchhost/HKU/foo/bar 2>&1 | head -1)
case $a in *53*) echo ok;; *) echo "BUG: regtool get //nosuchhost/HKU/foo: '$a', expected '$b', as for //nosuchhost/HKU/foo/bar";; esac
