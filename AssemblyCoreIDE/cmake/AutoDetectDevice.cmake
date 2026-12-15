# The AutoDetectDevice library (USB-to-I2C adapters: CH341 CH347 FT2232H/FT4232H FT4222 CP2112 MCP2221 FT260), used as released and
# never modified. It is proprietary and private: it is NOT in this (public) repository. Point ACIDE_ADM_ROOT at a copy of its 0.3.1 release
# package (third_party/README.md says which parts); without one everything builds, and the adapter types it serves say they need it.
# Included from AssemblyCoreIDE/CMakeLists.txt after acide_services exists.
#
#   ACIDE_ADM_ROOT   the package folder (default: a local, untracked copy in third_party/AutoDetectDevice-0.3.1)
#   ACIDE_WITH_ADM   ON (default) = use the library where it can be: Windows, 64-bit MSVC, a configuration that links the /MD runtime (the
#                    package has the Release library only; a Debug build leaves it out)
#   Headers found (any platform): the link code adapters/adm/adm_link.* and its contract tests are built (ACIDE_HAVE_ADM_HEADERS).
#   Library usable: also the providers adapters/adm/adm_provider.* (ACIDE_WITH_ADM), after every file of the package matched the SHA256
#   list of its MANIFEST.txt.
#   acide_copy_adm_dlls(<target>)  copies the vendor DLLs next to the target after each build.
set(ACIDE_ADM_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../third_party/AutoDetectDevice-0.3.1" CACHE PATH "AutoDetectDevice release package")
option(ACIDE_WITH_ADM "Reach USB-I2C adapters through the AutoDetectDevice library (Windows, MSVC)" ON)

# The headers are plain C++17 (no <windows.h>): the link code builds and is tested on every platform that has them.
if(EXISTS "${ACIDE_ADM_ROOT}/include/adm/Adapter.h")
  target_include_directories(acide_services PUBLIC "${ACIDE_ADM_ROOT}/include")
  target_sources(acide_services PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../services/adapters/adm/adm_link.cpp)
  target_compile_definitions(acide_services PUBLIC ACIDE_HAVE_ADM_HEADERS)
endif()

set(ACIDE_ADM_USABLE OFF)
set(_adm_why "")
if(NOT ACIDE_WITH_ADM)
  set(_adm_why "switched off (ACIDE_WITH_ADM=OFF)")
elseif(NOT WIN32 OR NOT MSVC OR NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(_adm_why "it is a 64-bit Windows/MSVC library")
elseif(NOT EXISTS "${ACIDE_ADM_ROOT}/MANIFEST.txt")
  set(_adm_why "no package at ${ACIDE_ADM_ROOT}")
elseif(CMAKE_BUILD_TYPE STREQUAL "Debug")
  set(_adm_why "the package has the Release library only (/MD); a Debug build cannot link it")
else()
  # integrity: every file the copy has must be in MANIFEST.txt with the same SHA256
  file(STRINGS "${ACIDE_ADM_ROOT}/MANIFEST.txt" _adm_lines REGEX "^[0-9a-f]+ +[0-9]+ +")
  set(_adm_checked 0)
  foreach(_l IN LISTS _adm_lines)
    string(REGEX REPLACE "^([0-9a-f]+) +[0-9]+ +(.*[^ ])[ ]*$" "\\1;\\2" _p "${_l}")
    list(GET _p 0 _sha)
    list(GET _p 1 _rel)
    string(REPLACE "\\" "/" _rel "${_rel}")
    if(EXISTS "${ACIDE_ADM_ROOT}/${_rel}")
      file(SHA256 "${ACIDE_ADM_ROOT}/${_rel}" _got)
      if(NOT _got STREQUAL _sha)
        set(_adm_why "${_rel} differs from the package's MANIFEST.txt (SHA256): the copy was changed")
        break()
      endif()
      math(EXPR _adm_checked "${_adm_checked} + 1")
    endif()
  endforeach()
  set(_adm_lib "${ACIDE_ADM_ROOT}/lib/Release/x64/AutoDetectDeviceLib.lib")
  set(_adm_cy "${ACIDE_ADM_ROOT}/lib/Release/x64/CyAPI.lib")
  if(_adm_why STREQUAL "" AND (NOT EXISTS "${_adm_lib}" OR NOT EXISTS "${_adm_cy}"))
    set(_adm_why "the package has no lib/Release/x64 libraries")
  endif()
  if(_adm_why STREQUAL "")
    set(ACIDE_ADM_USABLE ON)
  endif()
endif()

set(ACIDE_ADM_DLLS CH341DLLA64.DLL CH347DLLA64.DLL ftd2xx.dll FTD2XX64.dll libmpsse.dll LibFT4222-64.dll SLABHIDtoSMBus.dll SLABHIDDevice.dll
    mcp2221_dll_um_x64.dll LibFT260.dll)
if(ACIDE_ADM_USABLE)
  message(STATUS "AutoDetectDevice 0.3.1: used (${_adm_checked} files match MANIFEST.txt)")
  target_sources(acide_services PRIVATE ${CMAKE_CURRENT_LIST_DIR}/../services/adapters/adm/adm_provider.cpp
                                        ${CMAKE_CURRENT_LIST_DIR}/../services/adapters/adm/adm_hotplug.cpp)
  target_compile_definitions(acide_services PUBLIC ACIDE_WITH_ADM)
  target_link_libraries(acide_services PUBLIC "${_adm_lib}" "${_adm_cy}" cfgmgr32 setupapi)
else()
  message(STATUS "AutoDetectDevice: not used -- ${_adm_why}")
endif()

function(acide_copy_adm_dlls target)
  if(NOT ACIDE_ADM_USABLE)
    return()
  endif()
  foreach(_d IN LISTS ACIDE_ADM_DLLS)
    add_custom_command(TARGET ${target} POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ACIDE_ADM_ROOT}/bin/Release/x64/${_d}" "$<TARGET_FILE_DIR:${target}>")
  endforeach()
endfunction()
