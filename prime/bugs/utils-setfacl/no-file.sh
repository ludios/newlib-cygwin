rm -rf a; touch a; e=$(setfacl -f nonexistent a 2>&1); s=$?
[[ $e == *"No such file"* ]] && echo "ok: $e" || echo "BUG: setfacl -f nonexistent prints \"$e\", expected \"No such file or directory\""
