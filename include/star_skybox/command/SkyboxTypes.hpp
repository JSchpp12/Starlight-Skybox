#pragma once

#include "star_skybox/struct/SkyboxInfo.hpp"

#include <star_common/Handle.hpp>

#include <expected>
#include <filesystem>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>

namespace star::skybox::command
{
/// @brief Error raised by the skybox file service commands for scan/read failures.
class SkyServiceException : public std::runtime_error
{
  public:
    explicit SkyServiceException(std::string message) : std::runtime_error(std::move(message))
    {
    }
};

/// @brief One library entry surfaced to callers/GUI.
/// @details The description is returned by value, so callers never hold a pointer into service storage.
struct SkyboxRegistration
{
    star::Handle handle{};
    std::string displayName;
    std::filesystem::path texturePath;
    std::optional<SkyboxInfo> info;
    std::string error;
};

/// @brief Lookup key selecting the whole library.
struct AllSkyboxes
{
    [[nodiscard]] std::string Describe() const
    {
        return "the skybox library";
    }
};

/// @brief Lookup key selecting the entry with a specific handle.
struct ByHandle
{
    star::Handle handle{};

    [[nodiscard]] std::string Describe() const
    {
        return "handle " + std::to_string(handle.id);
    }
};

/// @brief Lookup key selecting the entries whose display name matches exactly.
struct ByDisplayName
{
    std::string name;

    [[nodiscard]] std::string Describe() const
    {
        return "display name '" + name + "'";
    }
};

/// @brief Lookup key selecting the entry whose texture path matches (exact path first, then filename).
struct ByTexturePath
{
    std::filesystem::path path;

    [[nodiscard]] std::string Describe() const
    {
        return "texture path '" + path.string() + "'";
    }
};

/// @brief A typed lookup key; exactly one alternative is active.
using SkyboxKey = std::variant<AllSkyboxes, ByHandle, ByDisplayName, ByTexturePath>;

/// @brief Result of a skybox lookup: a view over the service's cached registrations.
/// @details The span points into the service's pre-built, stable registration vector.
/// It stays valid for the lifetime of the service: lookups return subranges and do not invalidate earlier spans.
/// Callers that need the data after the service is gone must copy out of it.
using SkyboxLookupResult = std::expected<std::span<const SkyboxRegistration>, SkyServiceException>;
} // namespace star::skybox::command
