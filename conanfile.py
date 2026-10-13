from conan import ConanFile
from conan.tools.cmake import CMake, CMakeToolchain, cmake_layout


class Kolobok(ConanFile):
    """Desktop build (Windows, Linux): the libraries come from ConanCenter, Android has its own (android/).

    build.ps1 / build.sh run it: conan build . -s build_type=Release --build=missing
    """
    name = 'kolobok'
    settings = 'os', 'arch', 'compiler', 'build_type'
    generators = 'CMakeDeps'

    def requirements(self):
        self.requires('sdl/[>=3.0.0]')
        self.requires('sdl_image/[>=3.0.0]')
        self.requires('sdl_mixer/[>=3.0.0]')
        self.requires('nlohmann_json/3.12.0')

    def build_requirements(self):
        self.tool_requires('cmake/[>=3.25 <4]')
        self.tool_requires('ninja/[>=1.11]')

    def configure(self):
        # the assets are PNG and JPEG only
        image = self.options['sdl_image']
        for fmt in ('bmp', 'gif', 'lbm', 'pcx', 'pnm', 'svg', 'tga', 'qoi', 'xcf', 'xpm', 'xv'):
            setattr(image, fmt, False)
        image.with_libtiff = False
        image.with_libwebp = False
        # music and sounds: OGG, MP3, WAV
        mixer = self.options['sdl_mixer']
        mixer.vorbis = 'stb'
        mixer.minimp3 = True
        mixer.mpg123 = False
        mixer.flac = False
        mixer.opus = False
        mixer.modplug = False
        if self.settings.os == 'Linux':
            mixer.tinymidi = False
            # X11 and PulseAudio/ALSA; Wayland desktops run it through XWayland
            sdl = self.options['sdl']
            sdl.wayland = False
            sdl.libunwind = False
            # PulseAudio only plays sound here: no X11 session bits, D-Bus or OpenSSL in it
            pulse = self.options['pulseaudio']
            pulse.with_x11 = False
            pulse.with_dbus = False
            pulse.with_openssl = False
        if self.settings.os == 'Windows':
            mixer.nativemidi = False

    def layout(self):
        # build/<os>/<build_type>: Windows and WSL share the tree
        cmake_layout(self, generator='Ninja', build_folder=f'build/{str(self.settings.os).lower()}')

    def generate(self):
        tc = CMakeToolchain(self, generator='Ninja')
        # no CMakeUserPresets.json in the root pointing into one platform's folder
        tc.user_presets_path = False
        tc.generate()

    def build(self):
        cmake = CMake(self)
        cmake.configure()
        cmake.build()
