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
/// @details A throwaway record: consume it under the owning SkyboxQueryResult and copy out anything kept.
class SkyboxRegistration
{
  public:
    SkyboxRegistration() = default;
    explicit SkyboxRegistration(std::filesystem::path texturePath)
        : m_texturePath(std::move(texturePath)), m_displayName(m_texturePath.stem().string())
    {
    }

    star::Handle handle{};
    /// @brief Sidecar content when its sidecar read succeeded; nullopt otherwise.
    std::optional<SkyboxInfo> info;
    /// @brief Why this entry's sidecar could not be read, if any; separate from lookup failure, so one bad entry
    /// cannot fail the whole query.
    std::string error;

    /// @brief Human-readable label: the source image's base file name (no extension).
    /// @details Captured once at registration, so every-frame consumers borrow the string instead of building one.
    [[nodiscard]] const std::string &getDisplayName() const noexcept
    {
        return m_displayName;
    }

    /// @brief Resolved absolute path of the source image, ready for MakeSkybox::setTexture.
    [[nodiscard]] const std::filesystem::path &getTexturePath() const noexcept
    {
        return m_texturePath;
    }

  private:
    std::filesystem::path m_texturePath;
    std::string m_displayName;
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

/// @brief Ordered view over a contiguous range of matched library entries.W
class SkyboxRegistrationView
{
  public:
    using Accessor = const SkyboxRegistration &(*)(const void *owner, std::size_t index) noexcept;

    SkyboxRegistrationView() = default;
    SkyboxRegistrationView(const void *owner, Accessor accessor, std::size_t begin, std::size_t count) noexcept
        : m_owner(owner), m_accessor(accessor), m_begin(begin), m_count(count)
    {
    }

    [[nodiscard]] bool empty() const noexcept
    {
        return m_count == 0;
    }

    [[nodiscard]] std::size_t size() const noexcept
    {
        return m_count;
    }

    [[nodiscard]] const SkyboxRegistration &operator[](std::size_t index) const noexcept
    {
        return m_accessor(m_owner, m_begin + index);
    }

  private:
    const void *m_owner{nullptr};
    Accessor m_accessor{nullptr};
    std::size_t m_begin{0};
    std::size_t m_count{0};
};

/// @brief Fill payload of a skybox lookup: the matched range plus the failure, if any.
using SkyboxLookupResult = std::expected<SkyboxRegistrationView, SkyServiceException>;
} // namespace star::skybox::command
