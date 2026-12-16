#pragma once

#include <expected>
#include <filesystem>
#include <future>
#include <string>
#include <vector>

namespace star::skybox::io
{
/// @brief One skybox discovered by the root scan; its sidecar is resolved lazily.
struct SkyboxLibraryScanEntry
{
    /// @brief Display name: the source image's base file name (no extension).
    std::string displayName;
    /// @brief Resolved absolute path of the source image.
    std::filesystem::path texturePath;
};

/// @brief Result of a library scan: the discovered entries or a human-readable failure reason.
using SkyboxLibraryResult = std::expected<std::vector<SkyboxLibraryScanEntry>, std::string>;

/// @brief Scans a resolved directory for `*.skyboxinfo.json` sidecars and pairs each with its sibling `.exr`.
class SkyboxLibraryReader
{
  public:
    /// @brief Scans `directory` (already resolved by the payload) and stores the result.
    /// @return 0 always; failures travel through the future.
    int operator()(const std::filesystem::path &directory);

    /// @brief Future resolving once the scan task runs. Call before moving the reader.
    [[nodiscard]] std::future<SkyboxLibraryResult> getFuture()
    {
        return m_result.get_future();
    }

  private:
    /// @brief Enumerates the directory. Throws on filesystem errors; operator() publishes the failure.
    [[nodiscard]] std::vector<SkyboxLibraryScanEntry> scan(const std::filesystem::path &directory) const;

    std::promise<SkyboxLibraryResult> m_result;
};
} // namespace star::skybox::io
