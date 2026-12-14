#pragma once

#include "star_skybox/command/SkyboxTypes.hpp"

#include <star_common/IServiceCommandWithReply.hpp>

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

using GetSkyboxRegistrationResult = SkyboxLookupResult;

/// @brief Resolve the library entries matching @p key.
/// @details A default-constructed command selects the whole library. The reply is a span into the service's cached
/// registrations; see SkyboxLookupResult for its lifetime.
struct GetSkyboxRegistration : public star::common::IServiceCommandWithReply<GetSkyboxRegistrationResult>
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
        : star::common::IServiceCommandWithReply<GetSkyboxRegistrationResult>(type), key(std::move(key))
    {
    }

    SkyboxKey key;
};
} // namespace star::skybox::command
