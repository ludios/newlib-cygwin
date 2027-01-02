# The text of --version is that of getfacl.
text=$(lsattr --version | sed -n 2p)
if [ "$text" = "Get POSIX ACL information" ]; then
  echo "BUG: lsattr --version says \"$text\", expected \"List file attributes\""
else
  echo "ok: $text"
fi
