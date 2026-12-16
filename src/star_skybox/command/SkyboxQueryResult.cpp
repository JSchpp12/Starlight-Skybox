#include "star_skybox/command/SkyboxQueryResult.hpp"

#include <utility>

namespace star::skybox::command
{
SkyboxQueryResult::operator bool() const noexcept
{
    return std::holds_alternative<SkyboxRegistrationView>(m_result);
}

bool SkyboxQueryResult::operator!() const noexcept
{
    return !std::holds_alternative<SkyboxRegistrationView>(m_result);
}

const SkyServiceException &SkyboxQueryResult::error() const noexcept
{
    assert(!*this && "SkyboxQueryResult::error() on a successful lookup");
    static const SkyServiceException neverFulfilled{"Skybox lookup was never fulfilled"};
    if (const SkyServiceException *failure = std::get_if<SkyServiceException>(&m_result))
        return *failure;
    return neverFulfilled;
}

bool SkyboxQueryResult::empty() const noexcept
{
    assert(static_cast<bool>(*this) && "SkyboxQueryResult::empty() on a failed lookup");
    return entries().empty();
}

std::size_t SkyboxQueryResult::size() const noexcept
{
    assert(static_cast<bool>(*this) && "SkyboxQueryResult::size() on a failed lookup");
    return entries().size();
}

const SkyboxRegistration &SkyboxQueryResult::front() const noexcept
{
    assert(static_cast<bool>(*this) && !empty() && "SkyboxQueryResult::front() on an empty lookup");
    return entries()[0];
}

const SkyboxRegistration &SkyboxQueryResult::at(std::size_t index) const noexcept
{
    assert(static_cast<bool>(*this) && "SkyboxQueryResult::at() on a failed lookup");
    // The view's operator[] is unchecked; guard it here.
    assert(index < entries().size() && "SkyboxQueryResult::at() index out of range");
    return entries()[index];
}

const SkyboxRegistrationView &SkyboxQueryResult::entries() const noexcept
{
    return std::get<SkyboxRegistrationView>(m_result);
}

void SkyboxQueryResult::set(SkyboxLookupResult result)
{
    if (result.has_value())
        m_result = *std::move(result);
    else
        m_result = std::move(result.error());
}
} // namespace star::skybox::command
