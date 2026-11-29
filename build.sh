#!/bin/bash
# ./build.sh          PC build (build-host/)
# ./build.sh sf3500   handheld build (build-sf3500/), toolchain as for the HCL port
set -e
cd "$(dirname "$0")"
if [ "${1:-}" = sf3500 ]; then
	# SF3500_TC = the "host" folder of the Buildroot (Codescape MIPS) toolchain
	export SF3500_TC=${SF3500_TC:-$HOME/handhelds/sf3000-work/buildroot/output/host}
	TF=$PWD/cmake/sf3500-toolchain.cmake
	cmake -S . -B build-sf3500 -DSF3500=ON -DCMAKE_TOOLCHAIN_FILE="$TF" >/dev/null
	cmake --build build-sf3500 -j"$(nproc)"
	SF3500_BIN=$SF3500_TC/bin
	for p in speedtest ratelab castleofdemon; do "$SF3500_BIN/mips-mti-linux-gnu-strip" -o build-sf3500/$p.mipsel build-sf3500/$p; done
else
	cmake -S . -B build-host >/dev/null
	cmake --build build-host -j"$(nproc)"
fi
