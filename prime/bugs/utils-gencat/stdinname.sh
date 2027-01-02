# Messages about stdin must not name the catalog or "(null)".
rm -f sn.cat; printf '$set 1\n1 a\n' > sn.msg
a=$(printf '$set 1\nbad\n' | gencat sn.cat - 2>&1 | head -1)
b=$(printf '$set 1\nbad\n' | gencat sn.cat - 2>&1 | head -1)
case "$a$b" in *"(null)"*|*sn.cat*) echo "BUG: '$a', and with an existing catalog '$b' (expected: a name for stdin)";; *) echo "ok: '$a' '$b'";; esac
