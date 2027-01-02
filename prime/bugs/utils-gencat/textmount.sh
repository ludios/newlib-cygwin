# The catalog is binary, also on a text mount.
rm -rf tm; mkdir tm; printf '$set 1\n1 abcdefghi\n' > tm.msg
gencat tm/bin.cat tm.msg
mount -f -o text,user "$(cygpath -m /test/tm)" /txt
gencat /txt/txt.cat tm.msg
umount /txt
cmp -s tm/bin.cat tm/txt.cat && echo "ok: same catalog" || echo "BUG: catalog on a text mount has $(stat -c %s tm/txt.cat) bytes (expected $(stat -c %s tm/bin.cat)); gencat itself says: $(gencat tm/txt.cat /dev/null 2>&1)"
