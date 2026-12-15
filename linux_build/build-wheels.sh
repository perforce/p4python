#!/usr/bin/env bash
set -eEx
ARCH=$(arch)

export PATH=$PATH:/work/p4-bin/bin.linux26${ARCH}/

# Extract the p4api and set the P4API path var
mkdir -p /work/p4-api
# Check the condition
if [ "$ARCH" = x86_64 ]; then
    tar xvfz /work/p4-bin/bin.linux26${ARCH}/p4api-glibc2.12-openssl3.5.tgz -C /work/p4-api
else
    tar xvfz /work/p4-bin/bin.linux26${ARCH}/p4api-openssl3.5.tgz -C /work/p4-api
fi

P4API=`echo /work/p4-api/p4api-20*`

cd /work/p4-python
if [ -d repair ]; then
	rm -rf repair
fi

mkdir -p repair

# Compile wheels
for VERSION in $1; do
	PYBIN="/opt/python/$(ls /opt/python/ | grep -E "cp$VERSION-cp$VERSION$")/bin"

	## Set env path for apidir and ssl directories 
	export apidir=$P4API
	export ssl=/openssl/lib

 	## Upgrade pip
	"${PYBIN}/python" -m pip install --upgrade pip

	#Install wheel module and coverage (coverage gates the build; config in pyproject.toml)
	"${PYBIN}/python" -m pip install wheel "coverage[toml]>=7,<8"

	## Build the installer
	"${PYBIN}/python" -m pip wheel . -w dist -v

	# Install the wheel
	"${PYBIN}/python" -m pip install /work/p4-python/dist/$(ls /work/p4-python/dist/ | grep $VERSION | grep \.whl)

	## Test the build under coverage. The threshold lives in pyproject.toml; when
	## coverage falls below it `coverage report` exits non-zero, which aborts
	## this script (set -eEx) before any wheel artifact is produced.
	"${PYBIN}/python" -m coverage run p4test.py
	"${PYBIN}/python" -m coverage report
	echo "Required test coverage reached."

	## Repair wheel with new ABI tag manylinux_2_28_${ARCH}
	#auditwheel repair dist/p4python-*-linux_${ARCH}.whl --plat manylinux_2_28_${ARCH} -w repair

	#Changing wheel platform ABI tag to manylinux_2_28_${ARCH}
	"${PYBIN}/python" -m wheel tags --platform-tag=manylinux_2_28_${ARCH} dist/p4python-*-linux_${ARCH}.whl

  #Move wheel to repair directory
	mv dist/p4python-*-manylinux_2_28_${ARCH}.whl repair

	rm -rf build p4python.egg-info dist
done
