vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO ramasuke/AutoSerial
    REF "v${VERSION}"
    SHA512 df5b4aa46072c609235175fba03554b6d37a5c5991cf5af58734279ba0cba04d6ab244ba96a06d09b33d6e7941849e956c13d2c9da3ee19e3fb163ce9d5ac43f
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
