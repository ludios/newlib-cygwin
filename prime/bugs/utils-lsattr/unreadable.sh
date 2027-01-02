# lsattr without arguments ignores that it couldn't open the current directory.
# On Linux, the exit status is 1.
rm -rf np; mkdir np; cd np; touch f; chmod 0 .
out=$(lsattr 2>&1); status=$?
out2=$(lsattr . 2>&1); status2=$?
chmod 755 .
if [ $status = 0 ]; then
  echo "BUG: lsattr in an unreadable directory exits with $status and prints \"$out\", expected 1; lsattr . exits with $status2 and prints \"$out2\""
else
  echo "ok: lsattr in an unreadable directory exits with $status and prints \"$out\""
fi
