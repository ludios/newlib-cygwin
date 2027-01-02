# regtool load and unload do nothing for a KEY without SUBKEY, and report success
regtool load /HKLM /nonexistent; s=$?; [ $s != 0 ] && echo ok || echo "BUG: regtool load /HKLM /nonexistent: exit status $s, expected an error"
regtool unload /HKLM; s=$?; [ $s != 0 ] && echo ok || echo "BUG: regtool unload /HKLM: exit status $s, expected an error"
