# Like toolchain-aarch64.cmake, but with Clang and lld, for PPSSPP's Clang profile and ThinLTO (see BUILDING.md).
# HANDHELD_LLVM: the folder with LLVM's bin/. The C++ library and the C startup files stay those of the GCC cross compiler.
include("${CMAKE_CURRENT_LIST_DIR}/toolchain-aarch64.cmake")

if(DEFINED ENV{HANDHELD_LLVM})
	set(HANDHELD_LLVM "$ENV{HANDHELD_LLVM}" CACHE PATH "LLVM folder")
endif()
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES HANDHELD_LLVM)

set(CMAKE_C_COMPILER "${HANDHELD_LLVM}/bin/clang")
set(CMAKE_CXX_COMPILER "${HANDHELD_LLVM}/bin/clang++")
set(CMAKE_ASM_COMPILER "${HANDHELD_LLVM}/bin/clang")
foreach(_lang C CXX ASM)
	set(CMAKE_${_lang}_COMPILER_TARGET aarch64-linux-gnu)
endforeach()
set(CMAKE_AR "${HANDHELD_LLVM}/bin/llvm-ar" CACHE FILEPATH "")
set(CMAKE_RANLIB "${HANDHELD_LLVM}/bin/llvm-ranlib" CACHE FILEPATH "")
# Clang keeps a frame pointer on ARM64 Linux unless told not to
set(CMAKE_C_FLAGS_INIT "-fomit-frame-pointer -fno-plt")
set(CMAKE_CXX_FLAGS_INIT "-fomit-frame-pointer -fno-plt -fno-strict-aliasing")
set(CMAKE_EXE_LINKER_FLAGS_INIT "--ld-path=${HANDHELD_LLVM}/bin/ld.lld")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "--ld-path=${HANDHELD_LLVM}/bin/ld.lld")
