# sort -u drops a line that is different from all others.
n=$(printf 'Strasse\nStra\xc3\x9fe\n' | LC_ALL=de_DE.UTF-8 sort -u | wc -l)
if [ "$n" = 2 ]; then echo "ok sort -u printed 2 lines"; else echo "BUG sort -u printed $n of the lines Strasse and Straße, expected both"; fi
