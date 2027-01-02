# lsattr -R never calls closedir (), so it runs out of descriptors after about
# 3200 directories, and lists nothing of the rest.
rm -rf many; mkdir many; cd many
for i in $(seq 1 3400); do echo d$i; done | xargs mkdir
for i in $(seq 1 3400); do echo d$i/f; done | xargs touch
cd ..
lsattr -Rn many > out 2> err
status=$?
files=$(grep -c '/f$' out)
if [ "$files" = 3400 ]; then
  echo "ok: lsattr -R listed the files in all 3400 directories"
else
  echo "BUG: lsattr -R listed $files of 3400 files, status $status, $(wc -l < err) errors, the first: $(head -1 err)"
fi
rm -rf many
