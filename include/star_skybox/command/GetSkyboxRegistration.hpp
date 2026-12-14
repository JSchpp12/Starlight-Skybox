#pragma once

#include "star_skybox/command/SkyboxQueryResult.hpp"
#include "star_skybox/command/SkyboxTypes.hpp"

#include <star_common/IServiceCommand.hpp>

#include <string_view>
#include <utility>

namespace star::skybox::command
{
namespace get_skybox_registration
{
inline constexpr const char *GetTypeName()
{
    return "skGR";
}
} // namespace get_skybox_registration

/// @brief Resolve the library entries matching @p key.
/// @details A default-constructed command selects the whole library. The reply is a non-copyable, non-moveable
/// SkyboxQueryResult that lives in this command: the service fills it in place during the synchronous dispatch and
/// keeps the registration span private, so callers read entries through the result and cannot hold onto the view.
struct GetSkyboxRegistration : public star::common::IServiceCommand
{
    static constexpr std::string_view GetUniqueTypeName()
    {
        return get_skybox_registration::GetTypeName();
    }

    GetSkyboxRegistration() = default;
    explicit GetSkyboxRegistration(SkyboxKey key) : key(std::move(key))
    {
    }
    GetSkyboxRegistration(SkyboxKey key, uint16_t type)
        : star::common::IServiceCommand(type), key(std::move(key))
    {
    }

    SkyboxKey key;

    /// @brief The reply, valid exactly as long as this command object lives.
    /// @details A caller needing the matched entries later must issue its own lookup command instead of stashing
    /// the view returned here.
    [[nodiscard]] const SkyboxQueryResult &getReply() const noexcept
    {
        return m_queryResult;
    }

  private:
    friend class star::skybox::service::SkyboxFileService;

    SkyboxQueryResult m_queryResult;
};
} // namespace star::skybox::command
