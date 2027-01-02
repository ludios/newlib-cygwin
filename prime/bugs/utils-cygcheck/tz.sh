# cygcheck -s must print the local time, as date does. In a login shell, TZ is set by /etc/profile.d/tzset.sh.
for TZ in America/New_York Asia/Tokyo; do
	export TZ
	t=$(cygcheck -s -d 2>/dev/null | sed -n 's/^Current System Time: //p')
	s=$(TZ=UTC0 date -d "$t" +%s) n=$(TZ=UTC0 date -d "$(date '+%F %T')" +%s)
	if (( s - n > -300 && s - n < 300 )); then r=ok; else r=BUG; fi
	echo "$r: TZ=$TZ: cygcheck -s prints '$t', date prints '$(date '+%a %b %d %T %Y')'"
done
