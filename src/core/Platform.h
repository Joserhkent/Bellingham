#pragma once

#include <GLFW/glfw3.h>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace grafik
{
    // GLFW 3.4 en Wayland carga libdecor-gtk, que aborta el proceso en GNOME cuando el esquema
    // org.gnome.settings-daemon.plugins.xsettings no tiene la clave 'antialiasing'.
    // Con DISPLAY disponible se usa X11 (XWayland); si no, Wayland sin libdecor.
    inline bool initGlfw()
    {
#if GLFW_VERSION_MAJOR > 3 || (GLFW_VERSION_MAJOR == 3 && GLFW_VERSION_MINOR >= 4)
        const char* forced = std::getenv("GRAFIK_GLFW_PLATFORM");
        if (forced && std::string(forced) == "wayland")
        {
            glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_WAYLAND);
        }
        else if (std::getenv("DISPLAY"))
        {
            glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
        }
        glfwInitHint(GLFW_WAYLAND_LIBDECOR, GLFW_WAYLAND_DISABLE_LIBDECOR);
#endif
        return glfwInit() == GLFW_TRUE;
    }

    // Los recursos se resuelven relativos a la raíz del proyecto (assets/, shaders/, models/).
    inline void enterProjectRoot()
    {
        namespace fs = std::filesystem;
        // La raíz es la del repositorio (build/ puede tener copias de assets/ y shaders/ pero no tests/ ni docs/)
        if (fs::exists("assets/data") && fs::exists("shaders") && fs::exists("CMakeLists.txt")) return;
#ifdef GRAFIK_SOURCE_DIR
        std::error_code ec;
        fs::current_path(GRAFIK_SOURCE_DIR, ec);
        if (ec) std::cerr << "[Platform] No se pudo entrar a " << GRAFIK_SOURCE_DIR << ": " << ec.message() << "\n";
#endif
    }
}
