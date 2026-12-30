# GIS-Labs 定制：通过 -DCMAKE_PROJECT_INCLUDE=<本文件> 注入，不改上游 CMake 文件。
#
# 上游只在 WITH_BUILD_QT=ON（Qt 也由 vcpkg 编译，耗时数小时）时，才把 vcpkg 依赖的 DLL
# （readline、botan、zlib、minizip、qrencode 等）复制到安装目录。我们用预编译 Qt，
# 所以在这里补上同样的 z-applocal 步骤，让 ZIP/MSI 里的 exe 能直接运行。
include_guard(GLOBAL)

if(WIN32 AND NOT WITH_BUILD_QT AND DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
    function(gis_install_vcpkg_applocal)
        set(_vcpkg_exe "${Z_VCPKG_EXECUTABLE}")
        if(NOT _vcpkg_exe)
            find_program(_vcpkg_exe vcpkg HINTS "$ENV{VCPKG_ROOT}" "$ENV{VCPKG_INSTALLATION_ROOT}")
        endif()
        if(NOT _vcpkg_exe)
            message(FATAL_ERROR "GIS: vcpkg executable not found; cannot deploy vcpkg runtime DLLs.")
        endif()
        message(STATUS "GIS: deploying vcpkg runtime DLLs with ${_vcpkg_exe}")
        install(CODE "
            if(\"\${CMAKE_INSTALL_CONFIG_NAME}\" STREQUAL \"Debug\")
                set(_bin \"${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/debug/bin\")
            else()
                set(_bin \"${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin\")
            endif()
            file(GLOB _exes \"\${CMAKE_INSTALL_PREFIX}/*.exe\")
            foreach(_exe IN LISTS _exes)
                if(_exe MATCHES \"vc_redist\")
                    continue()
                endif()
                execute_process(
                    COMMAND \"${_vcpkg_exe}\" z-applocal \"--target-binary=\${_exe}\" \"--installed-bin-dir=\${_bin}\"
                    RESULT_VARIABLE _r)
                if(NOT _r EQUAL 0)
                    message(FATAL_ERROR \"vcpkg z-applocal failed for \${_exe}: \${_r}\")
                endif()
            endforeach()"
            COMPONENT Runtime)
    endfunction()
    # 推迟到顶层 CMakeLists 末尾执行，保证排在 src/ 的 install 规则（exe 安装、windeployqt）之后
    cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL gis_install_vcpkg_applocal)
endif()
