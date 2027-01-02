mount -c /mnt/drives
name=$(ls / | grep mnt)
mount -c /cygdrive
if [[ $name == */* ]]; then echo "BUG: ls / shows a file named '$name'; expected 'mnt' or nothing"
else echo "ok: ls / shows '$name'"; fi
