#include "updatepaths.h"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#else
#include <cerrno>
#include <csignal>
#include <spawn.h>
#include <unistd.h>
#ifdef __APPLE__
#include <crt_externs.h>
#else
extern char **environ;
#endif
#endif

namespace {
namespace fs = std::filesystem;
using namespace PocketZipUpdate;
using namespace std::chrono_literals;

#ifdef _WIN32
bool WaitForExit(unsigned long pid) {
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!process)
        return GetLastError() == ERROR_INVALID_PARAMETER;
    const bool exited = WaitForSingleObject(process, 120000) == WAIT_OBJECT_0;
    CloseHandle(process);
    return exited;
}

bool Restart(const fs::path &root, const char *error = nullptr) {
    SetEnvironmentVariableA(ErrorEnvironment, error);
    const fs::path executable = root / Executable;
    std::wstring command = L"\"" + executable.native() + L"\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0,
                        nullptr, root.c_str(), &startup, &process))
        return false;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}
#else
bool WaitForExit(unsigned long pid) {
    const auto deadline = std::chrono::steady_clock::now() + 120s;
    while (std::chrono::steady_clock::now() < deadline) {
        if (kill(static_cast<pid_t>(pid), 0) < 0 && errno == ESRCH)
            return true;
        std::this_thread::sleep_for(100ms);
    }
    return false;
}

bool Restart(const fs::path &root, const char *error = nullptr) {
    if (error)
        setenv(ErrorEnvironment, error, 1);
    else
        unsetenv(ErrorEnvironment);
    std::string executable = (root / Executable).native();
    char *args[] = {executable.data(), nullptr};
    pid_t pid;
#ifdef __APPLE__
    char **environment = *_NSGetEnviron();
#else
    char **environment = environ;
#endif
    return posix_spawn(&pid, executable.c_str(), nullptr, nullptr, args, environment) == 0;
}
#endif

bool SameVersion(const fs::path &root, const std::string &expected) {
    std::string version;
    return std::getline(std::ifstream(root / VersionFile), version) && version == expected;
}

int Install(const fs::path &stage, const fs::path &target, const std::string &oldVersion) {
    const auto replacement = stage / "replacement";
    const auto previous = stage / "previous";
    auto lock = target;
    lock += ".pocketzip-update-lock";
    std::error_code error;
    if (!fs::create_directory(lock, error)) {
        Restart(target, "busy");
        return 1;
    }

    if (!SameVersion(target, oldVersion)) {
        fs::remove(lock, error);
        Restart(target, "busy");
        return 1;
    }

    // Keep the previous package available for recovery, including any files
    // the user placed next to the executable in a portable installation.
    fs::rename(target, previous, error);
    if (error) {
        fs::remove(lock, error);
        Restart(target, "replace");
        return 1;
    }
    fs::rename(replacement, target, error);
    if (!error && Restart(target)) {
        fs::remove(lock, error);
        return 0;
    }

    // Move the new copy aside before restoring the original if launch failed.
    if (!error)
        fs::rename(target, replacement, error);
    fs::rename(previous, target, error);
    std::error_code cleanupError;
    fs::remove(lock, cleanupError);
    if (error)
        Restart(previous, "restore");
    else
        Restart(target, "replace");
    return 1;
}

template<class Char>
int RunUpdater(int argc, Char **argv) {
    if (argc != 5)
        return 2;
    try {
        const auto pid = std::stoul(argv[1]);
        const fs::path stage(argv[2]);
        const fs::path target(argv[3]);
        const auto oldVersion = fs::path(argv[4]).string();
        if (pid <= 1 || !WaitForExit(pid))
            return 1;
        return Install(stage, target, oldVersion);
    } catch (const std::exception &) {
        return 1;
    }
}
}

#ifdef _WIN32
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    auto **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
        return 2;
    const auto status = RunUpdater(argc, argv);
    LocalFree(argv);
    return status;
}
#else
int main(int argc, char **argv) { return RunUpdater(argc, argv); }
#endif
