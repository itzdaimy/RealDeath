#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace realdeath {

std::filesystem::path data_folder();
std::string read_file(const std::filesystem::path& file);
bool write_file(const std::filesystem::path& file, std::string_view text);
std::vector<std::string_view> split(std::string_view text, char separator);

}
