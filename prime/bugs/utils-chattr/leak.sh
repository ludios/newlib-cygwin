# chattr -R never calls closedir(). So after about 3200 directories, it has no
# descriptors left, and can't open anything more. Takes about a minute: T=150.
rm -rf /tmp/leak; mkdir -p /tmp/leak; cd /tmp/leak
mkdir -p d/{1000..4300}; touch d/{1000..4300}/f
chattr -R +h d 2> err; status=$?
hidden=$(lsattr d/*/f | grep -c '^.h')
echo "last error: $(tail -n1 err)"
[[ $hidden == 3301 ]] && result=ok || result=BUG
echo "$result: chattr -R +h changed $hidden files in $hidden directories, and ended with status $status (expected: 3301 and 0)"
lsattr -nR d > /dev/null 2> err
echo "lsattr -R: $(wc -l < err) errors, last one: $(tail -n1 err)"
rm -rf /tmp/leak
