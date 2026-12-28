#include "game/settings.hpp"
#include "game/files.hpp"
#include "rescue/hospitals.hpp"

#include <string>
#include <utility>

#include <windows.h>

namespace realdeath {

namespace {

constexpr wchar_t general[] = L"RealDeath";
constexpr wchar_t places[] = L"Hospitals";

std::wstring wide(std::string_view text)
{
    return {text.begin(), text.end()};
}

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
    add(general, L"hospital");
    add(general, L"stretcher");
    for (const auto& hospital : hospitals)
        add(places, wide(hospital.name).c_str());
}

bool Settings::hospital() const
{
    return on(general, L"hospital");
}

bool Settings::stretcher() const
{
    return on(general, L"stretcher");
}

bool Settings::goes_to(std::string_view hospital) const
{
    return on(places, wide(hospital).c_str());
}

void Settings::add(const wchar_t* section, const wchar_t* option) const
{
    if (GetPrivateProfileIntW(section, option, -1, file.c_str()) == static_cast<UINT>(-1))
        WritePrivateProfileStringW(section, option, L"1", file.c_str());
}

bool Settings::on(const wchar_t* section, const wchar_t* option) const
{
    return file.empty() || GetPrivateProfileIntW(section, option, 1, file.c_str()) != 0;
}

}
