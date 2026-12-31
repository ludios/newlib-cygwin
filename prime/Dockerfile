# The programs that build Cygwin on Linux, as in .github/workflows/cygwin.yml, but
# without those that only its utilities and its documentation need
FROM fedora:45

RUN dnf install -y --quiet \
	autoconf automake gawk make patch perl findutils diffutils git \
	dnf-plugins-core \
 && dnf copr enable -y yselkowitz/cygwin \
 && dnf install -y --quiet cygwin64-gcc-c++ cocom

# With a Docker that runs as root, /src belongs to someone else, and git would
# refuse to tell the commit, which becomes part of the DLL's version
RUN git config --system --add safe.directory /src

# To compile the tests for Linux, too
RUN dnf install -y --quiet gcc
