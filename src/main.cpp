#include "app/Application.hpp"
#include "dg/map/MapFile.hpp"

#include <exception>
#include <filesystem>
#include <iostream>
#include <string_view>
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

// Writes the dungeon without opening a window; "-" stands for the standard output.
int exportOnly(const char* file, const char* seedCode)
{
    dg::Seed seed = dg::Seed::parse(seedCode, {});
    if (seed.text.empty())
        seed.text = dg::Seed::randomText();
    const dg::Dungeon dungeon = dg::generate(seed);
    if (std::string_view(file) == "-")
        std::cout << dg::toJson(dungeon);
    else
        dg::exportTo(dungeon, file);
    return 0;
}

} // namespace

// Usage: dungeon-generator [seed]
//        dungeon-generator --export file.json [seed]
int main(int argc, char* argv[])
{
    try {
        if (argc > 1 && std::string_view(argv[1]) == "--export") {
            if (argc < 3) {
                std::cerr << "Usage: dungeon-generator --export file.json [seed]\n";
                return 2;
            }
            return exportOnly(argv[2], argc > 3 ? argv[3] : "");
        }
        dg::Application(executablePath(argv[0]), argc > 1 ? argv[1] : "").run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
