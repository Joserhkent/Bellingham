#pragma once

#include <GLFW/glfw3.h>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

namespace grafik
{
    // Dependientes del sistema (Platform.cpp, para no arrastrar windows.h a todo el motor)
    std::filesystem::path executableDir();
    void setupConsole();

    // GLFW 3.4 en Wayland carga libdecor-gtk, que aborta el proceso en GNOME cuando el esquema
    // org.gnome.settings-daemon.plugins.xsettings no tiene la clave 'antialiasing'.
    // Con DISPLAY disponible se usa X11 (XWayland); si no, Wayland sin libdecor.
    inline bool initGlfw()
    {
        setupConsole();
#if defined(__linux__) && (GLFW_VERSION_MAJOR > 3 || (GLFW_VERSION_MAJOR == 3 && GLFW_VERSION_MINOR >= 4))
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
        if (glfwInit() != GLFW_TRUE) return false;
#ifdef __APPLE__
        glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);   // macOS solo da 3.3 Core así
#endif
        return true;
    }

    // Los recursos se resuelven relativos a la raíz del proyecto (assets/, shaders/, models/): la carpeta
    // actual, la del ejecutable o una superior; así se puede copiar o mover la carpeta a otro equipo.
    inline void enterProjectRoot()
    {
        namespace fs = std::filesystem;
        // build/ puede tener copias de assets/ y shaders/, pero no external/espeak-ng-data
        auto isRoot = [](const fs::path& p)
        {
            std::error_code e;
            return fs::exists(p / "assets/data", e) && fs::exists(p / "shaders", e) && fs::exists(p / "external/espeak-ng-data", e);
        };
        std::error_code ec;
        if (isRoot(fs::current_path(ec))) return;
        fs::path p = executableDir();
        for (int i = 0; i < 5 && !p.empty(); ++i, p = p.parent_path())
            if (isRoot(p)) { fs::current_path(p, ec); return; }
#ifdef GRAFIK_SOURCE_DIR
        if (isRoot(GRAFIK_SOURCE_DIR)) fs::current_path(GRAFIK_SOURCE_DIR, ec);
        else ec = std::make_error_code(std::errc::no_such_file_or_directory);
#endif
        if (ec) std::cerr << "[Platform] No se encontro la carpeta del proyecto (assets/, shaders/): " << ec.message() << "\n";
    }
}
