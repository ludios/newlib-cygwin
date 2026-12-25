# The programs that build Cygwin on Linux, as in .github/workflows/cygwin.yml
FROM fedora:45

RUN dnf install -y --quiet \
	autoconf automake gawk make patch perl findutils diffutils git \
	mingw64-gcc-c++ mingw64-winpthreads-static mingw64-zlib-static \
	dnf-plugins-core \
 && dnf copr enable -y yselkowitz/cygwin \
 && dnf install -y --quiet \
	cygwin64-gcc-c++ cocom \
	cygwin64-gettext cygwin64-libbfd cygwin64-libiconv cygwin64-zlib
