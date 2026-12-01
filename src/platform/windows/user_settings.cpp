#include <platform/windows/user_settings.hpp>
#include <platform/windows/storage.hpp>

#include <windows.h>
#include <shellapi.h>
#include <cstdint>
#include <fstream>
#include <string>

namespace platform::windows
{
namespace
{
constexpr std::size_t k_max_path_chars = 32767;
constexpr std::size_t k_max_path_bytes = k_max_path_chars * 4;

std::filesystem::path profile_folder_file()
{
    const auto& configs = runtime_storage::paths().configs;
    return configs.empty() ? std::filesystem::path{} : configs / L"profile-folder.txt";
}

bool absolute_folder(const std::filesystem::path& folder)
{
    const auto& native = folder.native();
    return native.size() <= k_max_path_chars && native.find(L'\0') == std::wstring::npos && folder.is_absolute();
}
}

std::optional<std::filesystem::path> read_config_folder() noexcept
{
    try
    {
        const auto marker = profile_folder_file();
        if (marker.empty())
            return std::nullopt;

        std::ifstream input(marker, std::ios::binary | std::ios::ate);
        const auto length = input.tellg();
        if (length <= 0 || static_cast<std::uint64_t>(length) > k_max_path_bytes)
            return std::nullopt;
        std::u8string value(static_cast<std::size_t>(length), u8'\0');
        input.seekg(0);
        if (!input.read(reinterpret_cast<char*>(value.data()), static_cast<std::streamsize>(value.size())) ||
            input.peek() != std::char_traits<char>::eof() || input.bad() || value.find(u8'\0') != std::u8string::npos)
            return std::nullopt;

        auto folder = data_storage::extended_path(std::filesystem::path(value));
        std::error_code error;
        if (!absolute_folder(folder) || !std::filesystem::is_directory(folder, error))
            return std::nullopt;
        return folder;
    }
    catch (...)
    {
        return std::nullopt;
    }
}

bool write_config_folder(const std::filesystem::path& folder) noexcept
{
    try
    {
        const auto marker = profile_folder_file();
        if (marker.empty() || !absolute_folder(folder))
            return false;
        const auto value = data_storage::plain_path(folder).u8string();
        if (value.empty() || value.size() > k_max_path_bytes)
            return false;
        return !write_file_atomically(marker, {reinterpret_cast<const char*>(value.data()), value.size()});
    }
    catch (...)
    {
        return false;
    }
}

std::error_code move_to_recycle_bin(const std::filesystem::path& path) noexcept
{
    try
    {
        std::wstring from = std::filesystem::absolute(path).native();
        from.push_back(L'\0');
        SHFILEOPSTRUCTW operation{};
        operation.wFunc = FO_DELETE;
        operation.pFrom = from.c_str();
        operation.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT | FOF_WANTNUKEWARNING;
        const auto result = ::SHFileOperationW(&operation);
        if (result != 0)
            return {result, std::system_category()};
        if (operation.fAnyOperationsAborted)
            return std::make_error_code(std::errc::operation_canceled);
        return {};
    }
    catch (...)
    {
        return std::make_error_code(std::errc::not_enough_memory);
    }
}
}
