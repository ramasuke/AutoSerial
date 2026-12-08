vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO ramasuke/AutoSerial
    REF "v${VERSION}"
    SHA512 bae625d5164f414350c6caf68887226d1498da1c42c59fe92fe3b5e59e3a1b985e59f78a002e3c726b30cc7865a5bcea43c6608078d97c191a223157068f0265
    HEAD_REF main
)

# The library is header-only. The only binary is the generator tool.
set(VCPKG_BUILD_TYPE release)

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -DAUTO_SERIAL_BUILD_TESTS=OFF
        -DAUTO_SERIAL_INSTALL=ON
)
vcpkg_cmake_install()
vcpkg_cmake_config_fixup(PACKAGE_NAME AutoSerial CONFIG_PATH lib/cmake/AutoSerial)
vcpkg_copy_tools(TOOL_NAMES auto_serial_gen AUTO_CLEAN)

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/lib" "${CURRENT_PACKAGES_DIR}/share/licenses")
file(INSTALL "${CMAKE_CURRENT_LIST_DIR}/usage" DESTINATION "${CURRENT_PACKAGES_DIR}/share/${PORT}")
vcpkg_install_copyright(FILE_LIST "${SOURCE_PATH}/LICENSE")
