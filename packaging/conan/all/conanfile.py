import os

from conan import ConanFile
from conan.tools.build import check_min_cppstd
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout
from conan.tools.files import copy, get, rm, rmdir

required_conan_version = ">=2.0"


class AutoSerialConan(ConanFile):
    name = "autoserial"
    description = (
        "C++20 serialization. Mark a type with AUTO_SERIAL_CLASS and "
        "auto_serial_gen lists its members before each build."
    )
    license = "MIT"
    url = "https://github.com/conan-io/conan-center-index"
    homepage = "https://github.com/ramasuke/AutoSerial"
    topics = ("serialization", "json", "codegen", "header-only")
    # The library is header-only. The package also holds the generator tool,
    # so it still depends on the platform.
    package_type = "header-library"
    settings = "os", "arch", "compiler", "build_type"

    def layout(self):
        cmake_layout(self, src_folder="src")

    def package_id(self):
        del self.info.settings.compiler
        del self.info.settings.build_type

    def validate(self):
        check_min_cppstd(self, 20)

    def source(self):
        get(self, **self.conan_data["sources"][self.version], strip_root=True)

    def generate(self):
        tc = CMakeToolchain(self)
        tc.cache_variables["AUTO_SERIAL_BUILD_TESTS"] = False
        tc.cache_variables["AUTO_SERIAL_INSTALL"] = True
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()

    def package(self):
        copy(self, "LICENSE", self.source_folder, os.path.join(self.package_folder, "licenses"))
        cmake = CMake(self)
        cmake.install()
        rmdir(self, os.path.join(self.package_folder, "share"))
        # Keep only the module that adds the generation step.
        module_dir = os.path.join(self.package_folder, "lib", "cmake", "AutoSerial")
        rm(self, "AutoSerialConfig*.cmake", module_dir)
        rm(self, "AutoSerialTargets*.cmake", module_dir)

    def package_info(self):
        self.cpp_info.set_property("cmake_file_name", "AutoSerial")
        self.cpp_info.set_property("cmake_target_name", "auto_serial::auto_serial")
        self.cpp_info.set_property(
            "cmake_build_modules",
            [os.path.join("lib", "cmake", "AutoSerial", "AutoSerialGenerate.cmake")],
        )
        self.cpp_info.bindirs = ["bin"]
        self.cpp_info.libdirs = []
        self.cpp_info.builddirs = [os.path.join("lib", "cmake", "AutoSerial")]
