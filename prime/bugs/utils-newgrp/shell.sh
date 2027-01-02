# An empty shell in /etc/passwd means /bin/sh.
export PATH=$PATH:/cygdrive/c/Windows/System32:/cygdrive/c/Windows/System32/WindowsPowerShell/v1.0
sid=$(powershell -NoProfile -Command "[Security.Principal.WindowsIdentity]::GetCurrent().User.Value" | tr -d "\r")
echo "$(id -un):*:$(id -u):$(id -g):,$sid:/home/at:" > /etc/passwd
cat > /test/inner.sh <<'X'
got=$(echo 'echo started' | newgrp Users 2>&1)
[ "$got" = started ] && r=ok || r=BUG
echo "$r: newgrp with an empty shell in /etc/passwd prints \"$got\", expected that it starts /bin/sh"
X
cmd.exe /c "$(cygpath -w /bin/bash.exe) /test/inner.sh" < /dev/null 2>&1
rm -f /etc/passwd /test/inner.sh
