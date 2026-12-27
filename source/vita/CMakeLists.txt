cmake_minimum_required(VERSION 3.16)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE)
  set(CMAKE_TOOLCHAIN_FILE "$ENV{VITASDK}/share/vita.toolchain.cmake" CACHE PATH "toolchain")
endif()

project(AssaultCubeVita C CXX)
include("${VITASDK}/share/vita.cmake" REQUIRED)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_C_FLAGS_RELEASE "-O2")
set(CMAKE_CXX_FLAGS_RELEASE "-O2")

set(AC_VITA_BUILD "v0.64" CACHE STRING "build name written to the log")
set(AC_VITA_VERSION "00.64" CACHE STRING "VPK version")
set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(SRC "${ROOT}/source/src")
set(ENET "${ROOT}/source/enet")
set(VITA_MKSFOEX_FLAGS "${VITA_MKSFOEX_FLAGS} -d ATTRIBUTE2=12")

set(GAME
  aimassist audiomanager autodownload client clientgame clients2c command console crypto docs editing
  entities http intro log main menus oggstream openal packetqueue physics protocol rendercubes
  rendergl renderhud rendermodel renderparticles rendertext rndmap scoreboard server
  serverbrowser serverms shadow soundlocation soundscheduler stream texture tools water weapon
  wizard world worldio worldlight worldocull worldrender zip
  bot/ac_bot bot/ac_bot_ai bot/bot bot/bot_ai bot/bot_util bot/bot_waypoint bot/botmanager)
list(TRANSFORM GAME PREPEND "${SRC}/")
list(TRANSFORM GAME APPEND ".cpp")

set(ENETSRC callbacks compress host list packet peer protocol unix)
list(TRANSFORM ENETSRC PREPEND "${ENET}/")
list(TRANSFORM ENETSRC APPEND ".c")

add_library(enet STATIC ${ENETSRC})
target_include_directories(enet PUBLIC "${ENET}/include")
target_compile_definitions(enet PRIVATE
  HAS_FCNTL HAS_SOCKLEN_T HAS_INET_PTON HAS_INET_NTOP HAS_MSGHDR_FLAGS SOMAXCONN=128)

add_executable(assaultcube ${GAME} vita_bench.cpp vita_ime.cpp vita_input.cpp vita_net.cpp vita_sys.cpp vita_touch.cpp)
string(REGEX REPLACE "^0([0-9]+)" "\\1" VITA_VERSION "${AC_VITA_VERSION}")
target_compile_definitions(assaultcube PRIVATE VITA_BUILD="${AC_VITA_BUILD}" VITA_VERSION="${VITA_VERSION}")
target_compile_options(assaultcube PRIVATE -fsigned-char -ffast-math -w -g1)
target_include_directories(assaultcube PRIVATE "${SRC}" "${SRC}/bot" "${VITASDK}/arm-vita-eabi/include/SDL2")
target_compile_options(assaultcube PRIVATE "SHELL:-idirafter ${ROOT}/source/include")
target_link_options(assaultcube PRIVATE -Wl,-q -Wl,--wrap=vglInitExtended)
target_link_libraries(assaultcube
  enet SDL2main SDL2_image png16 jpeg webpdemux webp sharpyuv SDL2 vitaGL vitashark SceShaccCgExt
  taihen_stub SceShaccCg_stub mathneon openal vorbisfile vorbis ogg z pthread m
  SceAppMgr_stub SceAppUtil_stub SceAudio_stub SceAudioIn_stub SceCommonDialog_stub SceCtrl_stub
  SceDisplay_stub SceGxm_stub SceHid_stub SceIme_stub SceIofilemgr_stub SceKernelDmacMgr_stub
  SceLibKernel_stub SceMotion_stub SceNet_stub SceNetCtl_stub ScePower_stub SceProcessmgr_stub
  SceSysmodule_stub SceTouch_stub)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(DATA)
function(add_pack name)
  set(files)
  foreach(dir ${ARGN})
    file(GLOB_RECURSE found CONFIGURE_DEPENDS "${ROOT}/${dir}/*")
    list(APPEND files ${found})
  endforeach()
  set(out "${CMAKE_CURRENT_BINARY_DIR}/packs/${name}.zip")
  add_custom_command(OUTPUT "${out}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/packs"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/pack.py" "${out}" "${ROOT}" "${CMAKE_CURRENT_SOURCE_DIR}/mapas.txt" ${ARGN}
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/pack.py" "${CMAKE_CURRENT_SOURCE_DIR}/texturas.py" "${CMAKE_CURRENT_SOURCE_DIR}/mapas.txt" ${files}
    VERBATIM)
  set(DATA ${DATA} FILE "${out}" packs/${name}.zip PARENT_SCOPE)
endfunction()
add_pack(audio packages/audio)
add_pack(bots bot/waypoints)
add_pack(maps packages/maps)
add_pack(misc packages/crosshairs packages/misc)
add_pack(models packages/models)
add_pack(textures packages/textures)

file(GLOB LICENSES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/licencas/*.txt")
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/licenses.txt"
  COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/licencas.py" "${CMAKE_CURRENT_BINARY_DIR}/licenses.txt" "${ROOT}"
  DEPENDS licencas.py licencas.txt pack.py ${LICENSES}
  VERBATIM)
list(APPEND DATA FILE "${CMAKE_CURRENT_BINARY_DIR}/licenses.txt" licenses.txt)

file(GLOB_RECURSE LOOSE CONFIGURE_DEPENDS RELATIVE "${ROOT}" "${ROOT}/config/*.cfg" "${ROOT}/config/*.txt")
list(APPEND LOOSE bot/bot_names.txt bot/bot_skill.cfg bot/bot_teams.txt
  docs/package_copyrights.txt mods/protox_hq_reskin.zip)
foreach(file ${LOOSE})
  list(APPEND DATA FILE "${ROOT}/${file}" ${file})
endforeach()

vita_create_self(assaultcube.self assaultcube UNSAFE)
vita_create_vpk(assaultcube.vpk "ACVT00001" assaultcube.self
  VERSION "${AC_VITA_VERSION}"
  NAME "AssaultCube"
  FILE "${CMAKE_CURRENT_SOURCE_DIR}/config/vita.cfg" config/vita.cfg
  FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/icon0.png" sce_sys/icon0.png
  FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/bg.png" sce_sys/livearea/contents/bg.png
  FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/startup.png" sce_sys/livearea/contents/startup.png
  FILE "${CMAKE_CURRENT_SOURCE_DIR}/sce_sys/livearea/contents/template.xml" sce_sys/livearea/contents/template.xml
  ${DATA})
