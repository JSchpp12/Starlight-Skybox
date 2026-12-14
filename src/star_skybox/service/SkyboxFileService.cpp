#include "star_skybox/service/SkyboxFileService.hpp"

#include <star_common/HandleTypeRegistry.hpp>
#include <starlight/command/FileIO/ReadFromFile.hpp>
#include <starlight/core/CommandBus.hpp>
#include <starlight/core/device/DeviceContext.hpp>
#include <starlight/core/logging/LoggingFactory.hpp>
#include <starlight/job/tasks/IOTask.hpp>
#include <starlight/service/InitParameters.hpp>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <type_traits>
#include <utility>

static std::uint16_t SkyboxFileHandleType()
{
    static const std::uint16_t type = star::common::HandleTypeRegistry::instance().registerType("stSkyboxFile");
    return type;
}

namespace star::skybox::service
{
SkyboxFileService::SkyboxFileService() : m_onGetRegistration(*this)
{
}

SkyboxFileService::SkyboxFileService(SkyboxFileService &&other)
    : m_libraryFuture(std::move(other.m_libraryFuture)), m_entries(std::move(other.m_entries)),
      m_registrations(std::move(other.m_registrations)), m_scanError(std::move(other.m_scanError)),
      m_libraryBuilt(other.m_libraryBuilt), m_cmd(other.m_cmd), m_context(other.m_context), m_onGetRegistration(*this)
{
    other.m_cmd = nullptr;
    other.m_context = nullptr;

    if (m_cmd != nullptr)
    {
        other.cleanupListeners(*m_cmd);
        initListeners(*m_cmd);
    }
}

SkyboxFileService &SkyboxFileService::operator=(SkyboxFileService &&other)
{
    if (this == &other)
        return *this;

    if (m_cmd != nullptr)
        cleanupListeners(*m_cmd);

    m_libraryFuture = std::move(other.m_libraryFuture);
    m_entries = std::move(other.m_entries);
    m_registrations = std::move(other.m_registrations);
    m_scanError = std::move(other.m_scanError);
    m_libraryBuilt = other.m_libraryBuilt;
    m_cmd = other.m_cmd;
    m_context = other.m_context;

    other.m_cmd = nullptr;
    other.m_context = nullptr;

    if (m_cmd != nullptr)
    {
        other.cleanupListeners(*m_cmd);
        initListeners(*m_cmd);
    }

    return *this;
}

void SkyboxFileService::setInitParameters(star::service::InitParameters &params)
{
    m_cmd = &params.commandBus;
    m_context = &params.context;
}

void SkyboxFileService::init()
{
    assert(m_cmd != nullptr && "SkyboxFileService requires a command bus");
    assert(m_context != nullptr && "SkyboxFileService requires a DeviceContext");

    initListeners(*m_cmd);

    // The library lives in the media tree's `skybox` directory; the IO payload resolves it (as-is -> media-relative
    // -> exe-relative).
    const std::filesystem::path skyboxParent{"skybox"};

    io::SkyboxLibraryReader reader;
    m_libraryFuture = reader.getFuture();

    auto payload = star::job::tasks::io::ReadPayload<io::SkyboxLibraryReader>{
        .filePath = skyboxParent, .readFunction = std::move(reader), .kind = star::io::PathKind::directory};
    auto task = star::job::tasks::io::CreateReadTask(std::move(payload));
    star::command::file_io::ReadFromFile command{std::move(task)};
    m_cmd->submit(command);
}

void SkyboxFileService::shutdown()
{
    if (m_cmd != nullptr)
        cleanupListeners(*m_cmd);
}

void SkyboxFileService::initListeners(star::core::CommandBus &bus)
{
    m_onGetRegistration.init(bus);
}

void SkyboxFileService::cleanupListeners(star::core::CommandBus &bus)
{
    m_onGetRegistration.cleanup(bus);
}

void SkyboxFileService::ensureLibraryBuilt()
{
    if (m_libraryBuilt)
        return;

    m_libraryBuilt = true;

    if (m_context == nullptr)
    {
        m_scanError = "SkyboxFileService is not initialized";
        return;
    }

    std::optional<io::SkyboxLibraryResult> library;
    try
    {
        library = m_libraryFuture.get();
    }
    catch (const std::exception &e)
    {
        m_scanError = e.what();
    }
    catch (...)
    {
        m_scanError = "unknown skybox library scan failure";
    }

    std::size_t expectedEntries = 0;
    if (library.has_value() && library->has_value())
        expectedEntries = library->value().size();

    m_entries.reserve(expectedEntries);
    // The registration vector backs every lookup span, so reserve its final size before filling it.
    m_registrations.reserve(expectedEntries);

    if (library.has_value())
    {
        if (*library)
        {
            for (const auto &texturePath : library->value())
                addEntry(texturePath);
            sortRegistrations();
        }
        else
        {
            m_scanError = library->error();
        }
    }
}

star::Handle SkyboxFileService::addEntry(std::filesystem::path texturePath)
{
    const std::string textureString = texturePath.string();
    const star::Handle handle{.type = SkyboxFileHandleType(), .id = static_cast<std::uint32_t>(m_entries.size())};

    auto read = io::SkyboxReadResult::request(*m_context, textureString);

    const std::size_t registrationIndex = m_registrations.size();
    command::SkyboxRegistration registration{std::move(texturePath)};
    registration.handle = handle;
    m_registrations.push_back(std::move(registration));
    m_entries.emplace(handle, SkyboxEntry{.registrationIndex = registrationIndex, .pendingRead = std::move(read)});

    return handle;
}

void SkyboxFileService::sortRegistrations()
{
    // Entries live in a hash map, so iteration order is slot order. Restore the scan's deterministic (display name,
    // then filename) order; callers that present or consume the list positionally rely on it.
    std::sort(m_registrations.begin(), m_registrations.end(),
              [](const command::SkyboxRegistration &lhs, const command::SkyboxRegistration &rhs) {
                  if (lhs.getDisplayName() != rhs.getDisplayName())
                      return lhs.getDisplayName() < rhs.getDisplayName();
                  return lhs.getTexturePath().filename().string() < rhs.getTexturePath().filename().string();
              });

    for (std::size_t i = 0; i < m_registrations.size(); ++i)
        m_entries.at(m_registrations[i].handle).registrationIndex = i;
}

void SkyboxFileService::resolve(std::size_t registrationIndex)
{
    auto &registration = m_registrations[registrationIndex];

    if (registration.info.has_value() || !registration.error.empty())
        return;

    auto entryIt = m_entries.find(registration.handle);
    if (entryIt == m_entries.end() || !entryIt->second.pendingRead.has_value())
    {
        registration.error = registration.getTexturePath().string() + ": sidecar read result is no longer available";
        return;
    }

    auto result = entryIt->second.pendingRead->get();
    entryIt->second.pendingRead.reset();
    if (!result)
    {
        registration.error = registration.getTexturePath().string() + ": " + result.error();
        return;
    }

    registration.info = std::move(*result);
}

std::optional<std::size_t> SkyboxFileService::findRegistrationIndexByPath(
    const std::filesystem::path &texturePath) const
{
    for (std::size_t i = 0; i < m_registrations.size(); ++i)
    {
        if (m_registrations[i].getTexturePath() == texturePath)
            return i;
    }

    const std::string filename = texturePath.filename().string();
    for (std::size_t i = 0; i < m_registrations.size(); ++i)
    {
        if (m_registrations[i].getTexturePath().filename().string() == filename)
            return i;
    }

    return std::nullopt;
}

command::SkyboxLookupResult SkyboxFileService::lookupAll()
{
    for (std::size_t i = 0; i < m_registrations.size(); ++i)
        resolve(i);

    return std::span<const command::SkyboxRegistration>{m_registrations};
}

command::SkyboxLookupResult SkyboxFileService::lookupByHandle(const star::Handle &handle)
{
    const auto it = m_entries.find(handle);
    if (it == m_entries.end())
        return std::unexpected(command::SkyServiceException{"Unknown skybox handle"});

    const std::size_t registrationIndex = it->second.registrationIndex;
    resolve(registrationIndex);

    return std::span<const command::SkyboxRegistration>{m_registrations}.subspan(registrationIndex, 1);
}

command::SkyboxLookupResult SkyboxFileService::lookupByDisplayName(const std::string &displayName)
{
    const auto firstName =
        std::lower_bound(m_registrations.begin(), m_registrations.end(), displayName,
                         [](const command::SkyboxRegistration &registration, const std::string &name) {
                             return registration.getDisplayName() < name;
                         });

    if (firstName == m_registrations.end() || firstName->getDisplayName() != displayName)
        return std::unexpected(command::SkyServiceException{"Unknown skybox display name: " + displayName});

    const auto lastName = std::find_if(firstName, m_registrations.end(), [&displayName](const auto &registration) {
        return registration.getDisplayName() != displayName;
    });

    const std::size_t begin = static_cast<std::size_t>(firstName - m_registrations.begin());
    const std::size_t count = static_cast<std::size_t>(lastName - firstName);
    for (std::size_t i = begin; i < begin + count; ++i)
        resolve(i);

    return std::span<const command::SkyboxRegistration>{m_registrations}.subspan(begin, count);
}

command::SkyboxLookupResult SkyboxFileService::lookupByTexturePath(const std::filesystem::path &texturePath)
{
    const auto registrationIndex = findRegistrationIndexByPath(texturePath);
    if (!registrationIndex.has_value())
        return std::unexpected(command::SkyServiceException{"Unknown skybox texture path: " + texturePath.string()});

    resolve(*registrationIndex);

    return std::span<const command::SkyboxRegistration>{m_registrations}.subspan(*registrationIndex, 1);
}

void SkyboxFileService::onGetSkyboxRegistration(command::GetSkyboxRegistration &cmd)
{
    // The reply is filled in place: SkyboxQueryResult is non-copyable and non-moveable, and the command object
    // outlives the synchronous dispatch below.
    auto &reply = cmd.m_queryResult;
    try
    {
        ensureLibraryBuilt();

        if (m_scanError.has_value())
        {
            reply.set(std::unexpected(command::SkyServiceException{*m_scanError}));
            return;
        }

        reply.set(std::visit(
            [this](const auto &key) -> command::SkyboxLookupResult {
                using Key = std::decay_t<decltype(key)>;
                if constexpr (std::is_same_v<Key, command::AllSkyboxes>)
                    return lookupAll();
                else if constexpr (std::is_same_v<Key, command::ByHandle>)
                    return lookupByHandle(key.handle);
                else if constexpr (std::is_same_v<Key, command::ByDisplayName>)
                    return lookupByDisplayName(key.name);
                else
                    return lookupByTexturePath(key.path);
            },
            cmd.key));
    }
    catch (const std::exception &e)
    {
        reply.set(std::unexpected(command::SkyServiceException{e.what()}));
    }
    catch (...)
    {
        reply.set(std::unexpected(command::SkyServiceException{"Unknown skybox error"}));
    }
}
} // namespace star::skybox::service
