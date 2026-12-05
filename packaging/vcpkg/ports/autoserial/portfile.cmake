vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO ramasuke/AutoSerial
    REF "v${VERSION}"
    SHA512 3d6e6b6f8bea65706a90b092f58fa1d5bb8f13cace2f5d69d5c23c0a4138ba19195180aa8b6fb197eca446ce39dadeb0453535e8f1c55396efa68c783b625394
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
