# A gid beyond 32 bits is cut off: 4294967841 = 2^32 + 545 (Users).
got=$(newgrp 4294967841 /bin/id -g 2>&1)
case $got in *"does not exist"*) r=ok;; *) r=BUG;; esac
echo "$r: \"newgrp 4294967841 id -g\" prints \"$got\", expected \"group '4294967841' does not exist\""
