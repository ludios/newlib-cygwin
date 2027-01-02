# A message file without $set must go to the default set.
rm -f ns.cat; printf '1 hello\n' > ns.msg
err=$(gencat ns.cat ns.msg 2>&1); st=$?
if [ $st = 0 ] && grep -aq hello ns.cat; then echo "ok: message is in the catalog"
else echo "BUG: gencat ns.cat ns.msg: exit status $st (expected 0): ${err%%$'\n'*}"; fi
