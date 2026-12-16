#pragma once

#include "star_skybox/command/GetSkyboxRegistration.hpp"
#include "star_skybox/io/SkyboxLibraryReader.hpp"
#include "star_skybox/service/PendingSkyboxLibrary.hpp"

#include <star_common/Handle.hpp>
#include <starlight/policy/command/ListenFor.hpp>
#include <starlight/service/LibraryStore.hpp>

#include <cstddef>
#include <filesystem>
#include <future>
#include <optional>
#include <string>

namespace star::core
{
class CommandBus;
class WorkerPool;
} // namespace star::core

namespace star::job
{
class TaskManager;
} // namespace star::job

namespace star::service
{
struct InitParameters;
} // namespace star::service

namespace star::skybox::service
{
template <typename T>
using ListenForGetSkyboxRegistration =
    star::policy::command::ListenFor<T, command::GetSkyboxRegistration, command::get_skybox_registration::GetTypeName,
                                     &T::onGetSkyboxRegistration>;

/// @brief Owns the skybox library scan and every entry's sidecar read.
class SkyboxFileService
{
  public:
    /// @brief Scans the default `skybox` library directory.
    SkyboxFileService();
    SkyboxFileService(const SkyboxFileService &) = delete;
    SkyboxFileService &operator=(const SkyboxFileService &) = delete;
    SkyboxFileService(SkyboxFileService &&other);
    SkyboxFileService &operator=(SkyboxFileService &&other);
    ~SkyboxFileService() = default;

    void setInitParameters(star::service::InitParameters &params);

    void negotiateWorkers(star::core::WorkerPool &, star::job::TaskManager &)
    {
    }

    void init();

    void shutdown();

    void onGetSkyboxRegistration(command::GetSkyboxRegistration &cmd);

  private:
    using SkyboxStore = star::service::LibraryStore<command::SkyboxRegistration, PendingSkyboxLibrary>;

    void ensureLibraryBuilt();

    /// @brief Accessor handed to SkyboxRegistrationView; reads a resolved registration by index.
    static const command::SkyboxRegistration &RegistrationAt(const void *owner, std::size_t index) noexcept;
    [[nodiscard]] command::SkyboxRegistrationView registrationView(std::size_t begin, std::size_t count) const noexcept;

    command::SkyboxLookupResult lookupAll();
    command::SkyboxLookupResult lookupByHandle(const star::Handle &handle);
    command::SkyboxLookupResult lookupByDisplayName(const std::string &displayName);
    command::SkyboxLookupResult lookupByTexturePath(const std::filesystem::path &texturePath);

    void addEntry(const io::SkyboxLibraryScanEntry &entry);
    std::optional<std::size_t> findRegistrationIndexByPath(const std::filesystem::path &texturePath) const;
    void initListeners(star::core::CommandBus &bus);
    void cleanupListeners(star::core::CommandBus &bus);

    std::future<io::SkyboxLibraryResult> m_libraryFuture;
    /// @brief Stable entry storage. Each entry starts pending and swaps to its registration on resolve; entries are
    /// only ever added during the initial scan, in sorted order.
    SkyboxStore m_store;
    std::optional<std::string> m_scanError;
    bool m_libraryBuilt{false};
    star::core::CommandBus *m_cmd{nullptr};
    ListenForGetSkyboxRegistration<SkyboxFileService> m_onGetRegistration;
};
} // namespace star::skybox::service
