#pragma once

#include "star_skybox/command/SkyboxTypes.hpp"

#include <cassert>
#include <cstddef>
#include <variant>

namespace star::skybox::service
{
class SkyboxFileService;
} // namespace star::skybox::service

namespace star::skybox::command
{
/// @brief Reply of a skybox lookup: a read-only view over the service's matched registrations.
class SkyboxQueryResult
{
  public:
    SkyboxQueryResult() = default;
    SkyboxQueryResult(const SkyboxQueryResult &) = delete;
    SkyboxQueryResult &operator=(const SkyboxQueryResult &) = delete;
    SkyboxQueryResult(SkyboxQueryResult &&) = delete;
    SkyboxQueryResult &operator=(SkyboxQueryResult &&) = delete;
    ~SkyboxQueryResult() = default;

    /// @brief True when the lookup was resolved; the matching entry list may still be empty.
    [[nodiscard]] explicit operator bool() const noexcept;
    /// @brief True when the lookup failed or was never fulfilled.
    [[nodiscard]] bool operator!() const noexcept;

    /// @brief Failure reason for an unresolved lookup; only meaningful when operator! is true.
    /// @details Also returns a canned message while the result is still unfilled, so a forgotten reply cannot be
    /// mistaken for data.
    [[nodiscard]] const SkyServiceException &error() const noexcept;

    [[nodiscard]] bool empty() const noexcept;
    [[nodiscard]] std::size_t size() const noexcept;

    /// @brief First matched entry; lookups are ordered as described in SkyboxLookupResult's handlers.
    [[nodiscard]] const SkyboxRegistration &front() const noexcept;

    [[nodiscard]] const SkyboxRegistration &at(std::size_t index) const noexcept;

    /// @brief Visit every matched entry in lookup order.
    template <typename FVisit> void forEach(FVisit &&visit) const
    {
        assert(static_cast<bool>(*this) && "SkyboxQueryResult::forEach() on a failed lookup");
        const auto &matches = entries();
        for (std::size_t i = 0; i < matches.size(); i++)
            visit(matches[i]);
    }

  private:
    /// @brief The reply's three states: never fulfilled, resolved failure, or the matched entry view.
    using Outcome = std::variant<std::monostate, SkyboxRegistrationView, SkyServiceException>;

    friend class star::skybox::service::SkyboxFileService;

    /// @brief The matched entry view; only call when operator bool is true.
    /// @details std::get's state check is the release-mode guard: a misuse compiles, but converting its throw into
    /// terminate keeps the failure immediate at runtime, so callers never need to observe a half-valid reply.
    [[nodiscard]] const SkyboxRegistrationView &entries() const noexcept;

    /// @brief Fill the result in place. The service runs synchronously inside the command dispatch, so the result
    /// never moves and the held view stays exactly where the caller's command object lives.
    void set(SkyboxLookupResult result);

    /// @brief Monostate until the service answers the command.
    Outcome m_result;
};
} // namespace star::skybox::command
