#pragma once

#include "star_skybox/command/GetSkyboxRegistration.hpp"
#include "star_skybox/io/SkyboxLibraryReader.hpp"
#include "star_skybox/io/SkyboxReadResult.hpp"

#include <absl/container/flat_hash_map.h>
#include <star_common/Handle.hpp>
#include <starlight/policy/command/ListenFor.hpp>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <future>
#include <optional>
#include <string>
#include <vector>

namespace star::core
{
class CommandBus;
class WorkerPool;
} // namespace star::core

namespace star::core::device
{
class DeviceContext;
} // namespace star::core::device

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
    /// @brief Bookkeeping for one library entry whose registration lives in m_registrations.
    struct SkyboxEntry
    {
        std::size_t registrationIndex{0};
        std::optional<io::SkyboxReadResult> pendingRead;
    };

    void ensureLibraryBuilt();
    /// @brief Await one entry's sidecar read, recording the outcome on its registration.
    void resolve(std::size_t registrationIndex);
    void sortRegistrations();

    command::SkyboxLookupResult lookupAll();
    command::SkyboxLookupResult lookupByHandle(const star::Handle &handle);
    command::SkyboxLookupResult lookupByDisplayName(const std::string &displayName);
    command::SkyboxLookupResult lookupByTexturePath(const std::filesystem::path &texturePath);

    star::Handle addEntry(std::string displayName, std::filesystem::path texturePath);
    std::optional<std::size_t> findRegistrationIndexByPath(const std::filesystem::path &texturePath) const;
    void initListeners(star::core::CommandBus &bus);
    void cleanupListeners(star::core::CommandBus &bus);

    std::future<io::SkyboxLibraryResult> m_libraryFuture;
    absl::flat_hash_map<star::Handle, SkyboxEntry, star::HandleHash> m_entries;
    /// @brief Stable, pre-built registration storage. Lookups hand out spans into this vector, so it is only ever
    /// filled during the initial scan (and re-sorted) and never resized afterwards.
    std::vector<command::SkyboxRegistration> m_registrations;
    std::optional<std::string> m_scanError;
    bool m_libraryBuilt{false};
    star::core::CommandBus *m_cmd{nullptr};
    star::core::device::DeviceContext *m_context{nullptr};
    ListenForGetSkyboxRegistration<SkyboxFileService> m_onGetRegistration;
};
} // namespace star::skybox::service
