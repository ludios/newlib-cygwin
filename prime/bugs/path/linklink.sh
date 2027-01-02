# needs ADMIN=1, for native symlinks
cd /test; rm -rf lk; mkdir -p lk/real; cd lk; echo hi > real/file; export CYGWIN=winsymlinks:nativestrict; ln -s real l1; ln -s l1 l2; C=/cygdrive/c/Windows/System32/cmd.exe
$C /c dir | grep SYM; a=$($C /c 'type l1\file' 2>&1); b=$($C /c 'type l2\file' 2>&1); echo "type l1\\file: $a"; echo "type l2\\file: $b"
case "$b" in hi*) echo ok;; *) echo "BUG: Windows programs can't follow l2 -> l1 -> real: '$b', expected 'hi'";; esac
