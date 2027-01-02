# newgrp without a group crashes if the group of the user in /etc/passwd has no
# entry. 513 is what old versions of mkpasswd wrote for the group "None".
export PATH=$PATH:/cygdrive/c/Windows/System32:/cygdrive/c/Windows/System32/WindowsPowerShell/v1.0
sid=$(powershell -NoProfile -Command "[Security.Principal.WindowsIdentity]::GetCurrent().User.Value" | tr -d "\r")
echo "$(id -un):*:$(id -u):513:,$sid:/home/at:/bin/bash" > /etc/passwd
cat > /test/inner.sh <<'X'
newgrp < /dev/null; s=$?
[ $s -lt 128 ] && r=ok || r=BUG
echo "$r: newgrp, with a primary group 513 in /etc/passwd that doesn't exist: status $s (139 is SIGSEGV), expected an error message or a shell"
X
# cmd starts a new process tree, which reads /etc/passwd
cmd.exe /c "$(cygpath -w /bin/bash.exe) /test/inner.sh" < /dev/null 2>&1
rm -f /etc/passwd /test/inner.sh
