#include "app/Application.hpp"

#include <exception>
#include <filesystem>
#include <iostream>
#include <system_error>

namespace {

std::filesystem::path executablePath(const char* argv0)
{
    std::error_code ec;
#ifdef __linux__
    auto path = std::filesystem::canonical("/proc/self/exe", ec);
    if (!ec)
        return path;
#endif
    auto fallback = std::filesystem::absolute(argv0, ec);
    return ec ? std::filesystem::path(argv0) : fallback;
}

} // namespace

// Usage: dungeon-generator [seed]
int main(int argc, char* argv[])
{
    try {
        dg::Application(executablePath(argv[0]), argc > 1 ? argv[1] : "").run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
