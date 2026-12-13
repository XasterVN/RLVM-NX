cmake_minimum_required(VERSION 3.13)
project(rlvm C CXX)
set(CMAKE_CXX_STANDARD 20)
add_compile_options(-include /c/rlvm-switch/include_nx/sdl1_compat.h)
add_definitions(-DSWITCH -DENABLE_NLS=0 -DVERSION="0.14-nx")

include_directories("/opt/devkitpro/portlibs/switch/include" 
    src vendor vendor/guichan/include vendor/utf8cpp
    vendor/xclannad vendor/pygame include_nx
    /opt/devkitpro/portlibs/switch/include
    /opt/devkitpro/portlibs/switch/include/SDL2
    /opt/devkitpro/portlibs/switch/include/freetype harfbuzz2
    /opt/devkitpro/libnx/include
)

file(GLOB_RECURSE CORE_SRCS
    "src/base/*.cc" "src/effects/*.cc" "src/encodings/*.cc"
    "src/libreallive/*.cc" "src/long_operations/*.cc" "src/machine/*.cc"
    "src/modules/*.cc" "src/systems/base/*.cc" "src/systems/sdl/*.cc"
    "src/utilities/*.cc" "src/platforms/gcn/*.cc" "src/platforms/switch/*.cc"
    "vendor/guichan/src/*.cpp" "vendor/pygame/*.cc"
    "vendor/xclannad/*.cc" "vendor/xclannad/*.cpp" "vendor/boost_src/*/*.cpp"
)
add_executable(rlvm.elf ${CORE_SRCS})

target_link_directories(rlvm.elf PRIVATE
    /opt/devkitpro/portlibs/switch/lib /opt/devkitpro/libnx/lib
)

target_link_libraries(rlvm.elf -L/opt/devkitpro/portlibs/switch/lib -lavformat -lavcodec -lswscale -lswresample -lavutil -ldav1d -lcurl -lmbedtls -lmbedx509 -lmbedcrypto
    SDL2_mixer  SDL2_image SDL2_ttf SDL2 freetype harfbuzz bz2 png jpeg webp
    vorbisfile vorbis ogg mpg123 modplug opusfile opus
    GLESv2 EGL glapi drm_nouveau z m nx
)

nx_generate_nacp(rlvm.nacp NAME "RLVM-NX" AUTHOR "Xaster" VERSION "1.0")
nx_create_nro(rlvm.elf OUTPUT ${CMAKE_BINARY_DIR}/RLVM-NX.nro NACP rlvm.nacp ICON ${CMAKE_SOURCE_DIR}/build-nx/icon_256.jpg)
