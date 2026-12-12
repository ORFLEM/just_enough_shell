#include "power/power.hpp"

#include <vw/vw.hpp>
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <unistd.h>
#include <cerrno>
#include <iostream>
#include <spawn.h>
#include <sys/wait.h>
#include <string_view>

extern char** environ;

namespace JES {

namespace {

bool call_bus(std::vector<std::string> arguments) {
    std::vector<char*> argv;
    for (auto& arg : arguments) argv.push_back(arg.data());
    argv.push_back(nullptr);
    pid_t pid;
    if (posix_spawnp(&pid, argv.front(), nullptr, nullptr, argv.data(), environ) != 0)
        return false;
    int status;
    pid_t reaped;
    do { reaped = waitpid(pid, &status, 0); } while (reaped < 0 && errno == EINTR);
    return reaped == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

void logout(const std::vector<std::string>& command) {
    if (!command.empty()) {
        vw::spawn(command);
        return;
    }
    const char* desktop_env = std::getenv("XDG_CURRENT_DESKTOP");
    const std::string_view desktop = desktop_env ? desktop_env : "";
    if (desktop.find("GNOME") != desktop.npos) {
        if (!call_bus({"dbus-send", "--session", "--print-reply", "--reply-timeout=2000",
                       "--dest=org.gnome.SessionManager", "/org/gnome/SessionManager",
                       "org.gnome.SessionManager.Logout", "uint32:0"}))
            std::cerr << "[power] GNOME did not accept the logout request\n";
        return;
    }
    if (desktop.find("KDE") != desktop.npos || desktop.find("Plasma") != desktop.npos) {
        if (!call_bus({"dbus-send", "--session", "--print-reply", "--reply-timeout=2000",
                       "--dest=org.kde.LogoutPrompt", "/LogoutPrompt",
                       "org.kde.LogoutPrompt.promptLogout"}))
            std::cerr << "[power] KDE did not accept the logout request\n";
        return;
    }

    if (const char* session = std::getenv("XDG_SESSION_ID"); session && *session &&
        call_bus({"dbus-send", "--system", "--print-reply", "--reply-timeout=2000",
                  "--dest=org.freedesktop.login1", "/org/freedesktop/login1",
                  "org.freedesktop.login1.Manager.TerminateSession", std::string("string:") + session}))
        return;

    std::cerr << "[power] no logout service for this session; set settings.logout_command\n";
}

}

void PowerMenu::toggle() {
    if (open) close();
    else open = true;
}

void PowerMenu::close() {
    open = false;
    selected = -1;
}

void PowerMenu::move(int direction) {
    selected = std::clamp(selected + direction, -1, 4);
}

void PowerMenu::activate(int index, const std::vector<std::string>& logout_command) {
    if (!open || index < 0 || index > 4) return;
    close();
    switch (index) {
    case 0: vw::spawn({"systemctl", "poweroff"}); break;
    case 1: vw::spawn({"systemctl", "reboot"}); break;
    case 2: logout(logout_command); break;
    case 3: vw::spawn({"systemctl", "suspend"}); break;
    case 4: {
        // Use the packaged locker paired with this exact JES build, even
        // when jes-daemon was started through a symlink.
        std::error_code error;
        const auto exe = std::filesystem::read_symlink("/proc/self/exe", error);
        const auto locker = exe.parent_path() / "jes-lock";
        if (!error && access(locker.c_str(), X_OK) == 0) vw::spawn({locker.string()});
        else vw::spawn({"loginctl", "lock-session"});
        break;
    }
    }
}

}
