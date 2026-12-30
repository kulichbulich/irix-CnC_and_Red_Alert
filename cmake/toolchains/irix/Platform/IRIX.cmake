# CMake platform file for IRIX 6.5, n32 ABI, GCC and GNU ld.
# Used through ../../irix-n32.cmake.

set(IRIX 1)
set(UNIX 1)

set(CMAKE_DL_LIBS "")   # dlopen() is in libc

foreach(_lang C CXX)
  set(CMAKE_${_lang}_COMPILE_OPTIONS_PIC "-fPIC")
  set(CMAKE_${_lang}_COMPILE_OPTIONS_PIE "")
  set(CMAKE_SHARED_LIBRARY_${_lang}_FLAGS "-fPIC")
  set(CMAKE_SHARED_LIBRARY_CREATE_${_lang}_FLAGS "-shared")
  set(CMAKE_SHARED_LIBRARY_LINK_${_lang}_FLAGS "")
  set(CMAKE_SHARED_LIBRARY_RUNTIME_${_lang}_FLAG "-Wl,-rpath,")
  set(CMAKE_SHARED_LIBRARY_RUNTIME_${_lang}_FLAG_SEP ":")
  set(CMAKE_SHARED_LIBRARY_RPATH_LINK_${_lang}_FLAG "-Wl,-rpath-link,")
  set(CMAKE_SHARED_LIBRARY_SONAME_${_lang}_FLAG "-Wl,-soname,")
  set(CMAKE_EXE_EXPORTS_${_lang}_FLAG "-Wl,--export-dynamic")
  # GCC does not add libc to a shared library here, and with it the library can
  # be linked with --no-undefined. SGI's own libraries name libc.so.1 as well.
  set(CMAKE_${_lang}_STANDARD_LIBRARIES_INIT "-lc")
endforeach()
# With -shared GCC always links libgcc_s.so.1. Only C++ needs it, to throw
# exceptions through a library; a C library then runs on a stock IRIX.
set(CMAKE_SHARED_LIBRARY_CREATE_C_FLAGS "-shared -static-libgcc")

foreach(_type SHARED_LIBRARY SHARED_MODULE EXE)
  set(CMAKE_${_type}_LINK_STATIC_C_FLAGS "-Wl,-Bstatic")
  set(CMAKE_${_type}_LINK_DYNAMIC_C_FLAGS "-Wl,-Bdynamic")
endforeach()

# n32 libraries are in lib32; /usr/lib holds the o32 ones
set_property(GLOBAL PROPERTY FIND_LIBRARY_USE_LIB32_PATHS TRUE)
set(CMAKE_SYSTEM_PREFIX_PATH /usr)
set(CMAKE_SYSTEM_INCLUDE_PATH /usr/include)
set(CMAKE_SYSTEM_LIBRARY_PATH /usr/lib32)
# Only the start value: CMake asks the compiler for the real list. Setting that
# list here would lose it on every run but the first, and usr/include of the
# sysroot would come before the headers of GCC.
set(_CMAKE_C_IMPLICIT_INCLUDE_DIRECTORIES_INIT /usr/include)
set(_CMAKE_CXX_IMPLICIT_INCLUDE_DIRECTORIES_INIT /usr/include)
set(CMAKE_PLATFORM_IMPLICIT_LINK_DIRECTORIES /usr/lib32)
