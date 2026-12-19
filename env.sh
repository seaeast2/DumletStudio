export GPH_SDK="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/build/sdk/GPH_SDK"
export SDK_HOME="$GPH_SDK"
export TOOLCHAIN="$GPH_SDK/tools/gcc-4.2.4-glibc-2.7-eabi"
export CROSS_COMPILE=arm-gph-linux-gnueabi-
export SYSROOT="$TOOLCHAIN/arm-gph-linux-gnueabi/sys-root"
export PATH="$TOOLCHAIN/bin:$PATH"
export CC="${CROSS_COMPILE}gcc" CXX="${CROSS_COMPILE}g++"
