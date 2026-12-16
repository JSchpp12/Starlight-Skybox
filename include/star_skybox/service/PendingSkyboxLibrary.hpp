#pragma once

#include "star_skybox/command/SkyboxTypes.hpp"
#include "star_skybox/struct/SkyboxInfo.hpp"

#include <star_common/Handle.hpp>

#include <exception>
#include <filesystem>
#include <future>
#include <string>
#include <utility>

namespace star::skybox::service
{
/// @brief Pending skybox library entry: owns the entry metadata and the in-flight sidecar read.
class PendingSkyboxLibrary
{
  public:
    PendingSkyboxLibrary(std::filesystem::path texturePath, std::future<SkyboxInfo> infoFuture)
        : m_texturePath(std::move(texturePath)), m_displayName(m_texturePath.stem().string()),
          m_future(std::move(infoFuture))
    {
    }
    PendingSkyboxLibrary(const PendingSkyboxLibrary &) = delete;
    PendingSkyboxLibrary &operator=(const PendingSkyboxLibrary &) = delete;
    PendingSkyboxLibrary(PendingSkyboxLibrary &&) noexcept = default;
    PendingSkyboxLibrary &operator=(PendingSkyboxLibrary &&) noexcept = default;
    ~PendingSkyboxLibrary() = default;

    star::Handle handle{};

    [[nodiscard]] const std::string &getDisplayName() const noexcept
    {
        return m_displayName;
    }

    [[nodiscard]] const std::filesystem::path &getTexturePath() const noexcept
    {
        return m_texturePath;
    }

    [[nodiscard]] command::SkyboxRegistration real()
    {
        command::SkyboxRegistration registration{std::move(m_texturePath)};
        registration.handle = handle;
        try
        {
            registration.info = m_future.get();
        }
        catch (const std::exception &e)
        {
            registration.error = registration.getTexturePath().string() + ": " + e.what();
        }
        catch (...)
        {
            registration.error = registration.getTexturePath().string() + ": unknown skybox sidecar read failure";
        }
        return registration;
    }

  private:
    std::filesystem::path m_texturePath;
    std::string m_displayName;
    std::future<SkyboxInfo> m_future;
};
} // namespace star::skybox::service
