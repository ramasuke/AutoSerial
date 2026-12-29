vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO ramasuke/AutoSerial
    REF "v${VERSION}"
    SHA512 5301b497786811f155148804254b744558d19f24bb963ff62d10819d6d350a32ef6c60908667741a1590455ffe0b3c80c5b8fd20338c6e73f516b7eb1cc5f995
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
