cmake_minimum_required(VERSION 3.25)
project(cube CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_definitions(_CRT_SECURE_NO_WARNINGS)

if(MSVC)
  add_compile_options(
    /W4 /WX
    /wd4244 # conversion from 'type1' to 'type2', possible loss of data
    /wd4267 # conversion from 'size_t' to 'type', possible loss of data
    /wd4309 # 'argument': truncation of constant value
    /wd4456 # declaration of 'i' hides previous local declaration
    /wd4458 # declaration of 'depth' hides class member
    /wd4505 # unreferenced local function has been removed
    /wd4554 # check operator precedence for possible error
    /arch:AVX2
  )
else()
  add_compile_options(
    -Wall -Wextra -Werror -Wpedantic
    -Wno-parentheses
    -Wno-char-subscripts
    -Wno-unused-variable
    -Wno-unused-function
    -Wno-overflow
    -mavx2
    -mbmi2
    -include utility
  )
endif()

add_executable(meta src/meta.cc)

if(NOT MSVC)
  # GCC 16 miscompiles the table generation in meta.cc at -O3 once the
  # auto-vectoriser is enabled, so keep it off for this target only.
  target_compile_options(meta PRIVATE -fno-tree-vectorize)
endif()

set(CONST_CUBES_HH "${CMAKE_CURRENT_SOURCE_DIR}/src/const-cubes.hh")

add_custom_command(
  OUTPUT "${CONST_CUBES_HH}"
  DEPENDS meta
  COMMAND meta
  WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/src"
  VERBATIM
)

set_source_files_properties(src/main.cc PROPERTIES OBJECT_DEPENDS "${CONST_CUBES_HH}")

add_executable(main src/main.cc)
