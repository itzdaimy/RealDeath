#include "game/files.hpp"

#include <fstream>
#include <iterator>

#include <windows.h>

namespace realdeath {

std::filesystem::path data_folder()
{
    static const wchar_t here = 0;
    HMODULE plugin = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, &here, &plugin))
        return {};
    std::wstring name(32768, L'\0');
    const auto length = GetModuleFileNameW(plugin, name.data(), static_cast<DWORD>(name.size()));
    if (!length || length >= name.size())
        return {};
    name.resize(length);
    auto folder = std::filesystem::path(name).parent_path();
    if (folder.filename() == L".vise-hot")
        folder = folder.parent_path();
    return folder / L"RealDeath";
}

std::string read_file(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator(in), {}};
}

bool write_file(const std::filesystem::path& file, std::string_view text)
{
    if (file.empty())
        return false;
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    auto fresh = file;
    fresh += L".new";
    {
        std::ofstream out(fresh, std::ios::binary | std::ios::trunc);
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out.flush())
            return false;
    }
    return MoveFileExW(fresh.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

std::vector<std::string_view> split(std::string_view text, char separator)
{
    std::vector<std::string_view> parts;
    while (true) {
        const auto end = text.find(separator);
        parts.push_back(text.substr(0, end));
        if (end == std::string_view::npos)
            return parts;
        text.remove_prefix(end + 1);
    }
}

}
