# Cross toolchain for the handheld port. HANDHELD_SYSROOT: the unpacked arm64 packages (see BUILDING.md).
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER aarch64-linux-gnu-gcc)
set(CMAKE_CXX_COMPILER aarch64-linux-gnu-g++)

if(DEFINED ENV{HANDHELD_SYSROOT})
	set(HANDHELD_SYSROOT "$ENV{HANDHELD_SYSROOT}" CACHE PATH "Unpacked arm64 packages")
endif()
if(NOT EXISTS "${HANDHELD_SYSROOT}/usr/include/GLES3/gl3.h")
	message(FATAL_ERROR "Set HANDHELD_SYSROOT to the folder with the unpacked arm64 packages")
endif()
# try_compile projects need it as well
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES HANDHELD_SYSROOT)

# Only the sysroot and the cross compiler's own folder, never the build machine's packages
set(CMAKE_FIND_ROOT_PATH "${HANDHELD_SYSROOT}" /usr/aarch64-linux-gnu)
set(CMAKE_LIBRARY_ARCHITECTURE aarch64-linux-gnu)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(ENV{PKG_CONFIG_LIBDIR} "${HANDHELD_SYSROOT}/usr/lib/aarch64-linux-gnu/pkgconfig")
set(ENV{PKG_CONFIG_PATH} "")
include_directories(SYSTEM "${HANDHELD_SYSROOT}/usr/include/aarch64-linux-gnu" "${HANDHELD_SYSROOT}/usr/include")
