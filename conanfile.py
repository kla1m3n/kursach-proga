from conan import ConanFile
from conan.tools.cmake import cmake_layout

class AchievementsRecipe(ConanFile):
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps", "CMakeToolchain"
    def requirements(self):
        self.requires("boost/1.86.0", options={"header_only": True})
        self.requires("catch2/2.13.10")
    def layout(self):
        cmake_layout(self)
