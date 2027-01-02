# A user whose name begins with a digit: here, another name for Guest in an
# /etc/passwd of this private Cygwin. cmd.exe starts programs that read it anew.
sid=$(getent passwd Guest | sed 's/.*,\(S-1-[0-9-]*\).*/\1/')
trap 'rm -f /etc/passwd /test/digit-name2.sh' EXIT
echo "3dprinter:*:197109:197121:U-x\\Guest,$sid:/home/x:/bin/bash" > /etc/passwd
cat > /test/digit-name2.sh <<'END'
export PATH=/bin; cd /test; rm -f digit; touch digit; /bin/setfacl -bk digit
getent passwd 3dprinter
setfacl -m u:3dprinter:r-- digit 2>&1; s=$?
setfacl -m u:197109:r-- digit
getfacl digit | setfacl -f - digit 2>&1; s2=$?
getfacl -c digit | grep 3d
(( s == 0 && s2 == 0 )) && echo "ok: both work" || echo "BUG: setfacl -m u:3dprinter:r-- exits with $s, getfacl FILE | setfacl -f - FILE with $s2, expected 0 and 0"
END
/cygdrive/c/Windows/System32/cmd.exe /c "$(cygpath -w /bin/bash.exe)" /test/digit-name2.sh
