# 3000 entries in the file of -f.
rm -rf a; touch a; setfacl -b a
for ((i = 100000; i < 103000; i++)); do echo u:$i:r--; done > acl
s=$(/cygdrive/c/Windows/System32/cmd.exe /v:on /c "setfacl.exe -f acl a & echo !errorlevel!" 2>&1 | tr -d '\r')
[[ $s == *-1073741819* ]] && echo "BUG: setfacl -f with 3000 entries crashes with status $s (STATUS_ACCESS_VIOLATION), expected an error message" || echo "ok: $s"
