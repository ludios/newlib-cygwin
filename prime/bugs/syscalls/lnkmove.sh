# mv and ln -P turn a .lnk symlink into a regular file.
rm -rf /test/lnkmove; mkdir /test/lnkmove; cd /test/lnkmove
export CYGWIN=winsymlinks:lnk
ln -s target a
mv a b; t=$(readlink b)
[ "$t" = target ] && echo "ok: after mv of a .lnk symlink, readlink says target" || echo "BUG: after mv of a .lnk symlink, readlink says '$t', expected target; it is a $(stat -c %F b)"
ln -s target c
ln -P c d; t=$(readlink d)
[ "$t" = target ] && echo "ok: a hard link to a .lnk symlink is a symlink" || echo "BUG: a hard link to a .lnk symlink is a $(stat -c %F d), expected a symbolic link"
