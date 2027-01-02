cd /test; rm -f se1 se2 se3
for m in lnk native nativestrict; do CYGWIN=winsymlinks:$m ln -s nodir/../foo se1 2>&1 | tee se.out; [ -L se1 ] && echo "ok: winsymlinks:$m" || echo "BUG: with winsymlinks:$m, symlink(\"nodir/../foo\") = -1, EFAULT, expected a dangling symlink (or ENOENT with nativestrict)"; rm -f se1; done
