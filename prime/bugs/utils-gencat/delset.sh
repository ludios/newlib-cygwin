# Messages after $delset, without a $set of their own, belong to the default set 1.
rm -f ds.cat; printf '$set 1\n1 old\n' > ds1.msg; printf '$delset 1\n1 new\n' > ds2.msg
gencat ds.cat ds1.msg; gencat ds.cat ds2.msg; st=$?
grep -aq new ds.cat && echo "ok: new message is in the catalog" || echo "BUG: gencat exited with $st, but the new message is not in the catalog ($(stat -c %s ds.cat) bytes, expected 48)"
rm -f ds.cat; printf '$set 1\n1 old\n$set 2\n1 two\n' > ds1.msg
gencat ds.cat ds1.msg; gencat ds.cat ds2.msg; st=$?
grep -aq two ds.cat && echo "ok: message 1 of set 2 is still there" || echo "BUG: gencat exited with $st, and the new message has replaced message 1 of set 2"
