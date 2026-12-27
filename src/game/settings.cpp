#include "game/settings.hpp"
#include "game/files.hpp"

#include <utility>

#include <windows.h>

namespace realdeath {

namespace {

constexpr wchar_t section[] = L"RealDeath";
constexpr const wchar_t* options[] = {L"hospital"};

}

std::filesystem::path Settings::place()
{
    const auto folder = data_folder();
    return folder.empty() ? folder : folder.parent_path() / L"RealDeath.ini";
}

Settings::Settings(std::filesystem::path place) : file(std::move(place))
{
    if (file.empty())
        return;
    for (const auto* option : options)
        if (GetPrivateProfileIntW(section, option, -1, file.c_str()) == static_cast<UINT>(-1))
            WritePrivateProfileStringW(section, option, L"1", file.c_str());
}

bool Settings::on(const wchar_t* option) const
{
    return file.empty() || GetPrivateProfileIntW(section, option, 1, file.c_str()) != 0;
}

}
