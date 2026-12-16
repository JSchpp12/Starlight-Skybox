#include "star_skybox/service/SkyboxFileService.hpp"

#include "star_skybox/io/SkyboxInfoReader.hpp"

#include <star_common/HandleTypeRegistry.hpp>
#include <starlight/command/FileIO/ReadFromFile.hpp>
#include <starlight/core/CommandBus.hpp>
#include <starlight/job/tasks/IOTask.hpp>
#include <starlight/service/InitParameters.hpp>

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
SkyboxFileService::SkyboxFileService() : m_store(SkyboxFileHandleType()), m_onGetRegistration(*this)
{
}

SkyboxFileService::SkyboxFileService(SkyboxFileService &&other)
    : m_libraryFuture(std::move(other.m_libraryFuture)), m_store(std::move(other.m_store)),
      m_scanError(std::move(other.m_scanError)), m_libraryBuilt(other.m_libraryBuilt), m_cmd(other.m_cmd),
      m_onGetRegistration(*this)
{
    other.m_cmd = nullptr;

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
    m_store = std::move(other.m_store);
    m_scanError = std::move(other.m_scanError);
    m_libraryBuilt = other.m_libraryBuilt;
    m_cmd = other.m_cmd;

    other.m_cmd = nullptr;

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
}

void SkyboxFileService::init()
{
    assert(m_cmd != nullptr && "SkyboxFileService requires a command bus");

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

    if (m_cmd == nullptr)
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

    if (!library.has_value())
        return;

    if (!*library)
    {
        m_scanError = library->error();
        return;
    }

    // The scan reader already sorted the entries on the IO worker; handles are their positions in that order.
    auto entries = std::move(library->value());
    m_store.reserve(entries.size());
    for (const auto &entry : entries)
        addEntry(entry);
}

void SkyboxFileService::addEntry(const io::SkyboxLibraryScanEntry &entry)
{
    io::SkyboxInfoReader reader;
    auto future = reader.getFuture();

    std::filesystem::path infoPath = entry.texturePath;
    infoPath.replace_extension();
    infoPath += ".skyboxinfo.json";

    auto payload = star::job::tasks::io::ReadPayload<io::SkyboxInfoReader>{.filePath = infoPath,
                                                                           .readFunction = std::move(reader)};
    auto task = star::job::tasks::io::CreateReadTask(std::move(payload));
    star::command::file_io::ReadFromFile command{std::move(task)};
    m_cmd->submit(command);

    m_store.add(PendingSkyboxLibrary{entry.texturePath, std::move(future)});
}

const command::SkyboxRegistration &SkyboxFileService::RegistrationAt(const void *owner, std::size_t index) noexcept
{
    return static_cast<const SkyboxFileService *>(owner)->m_store.resolvedAt(index);
}

command::SkyboxRegistrationView SkyboxFileService::registrationView(std::size_t begin, std::size_t count) const noexcept
{
    return command::SkyboxRegistrationView{this, &SkyboxFileService::RegistrationAt, begin, count};
}

std::optional<std::size_t> SkyboxFileService::findRegistrationIndexByPath(
    const std::filesystem::path &texturePath) const
{
    const auto texturePathAt = [this](std::size_t index) -> const std::filesystem::path & {
        return std::visit([](const auto &entry) -> const std::filesystem::path & { return entry.getTexturePath(); },
                          m_store.cellAt(index));
    };

    const std::size_t count = m_store.size();
    for (std::size_t i = 0; i < count; ++i)
    {
        if (texturePathAt(i) == texturePath)
            return i;
    }

    const std::string filename = texturePath.filename().string();
    for (std::size_t i = 0; i < count; ++i)
    {
        if (texturePathAt(i).filename().string() == filename)
            return i;
    }

    return std::nullopt;
}

command::SkyboxLookupResult SkyboxFileService::lookupAll()
{
    const std::size_t count = m_store.size();
    for (std::size_t i = 0; i < count; ++i)
        m_store.resolveAt(i);

    return registrationView(0, count);
}

command::SkyboxLookupResult SkyboxFileService::lookupByHandle(const star::Handle &handle)
{
    const auto index = m_store.indexOf(handle);
    if (!index.has_value())
        return std::unexpected(command::SkyServiceException{"Unknown skybox handle"});

    m_store.resolveAt(*index);

    return registrationView(*index, 1);
}

command::SkyboxLookupResult SkyboxFileService::lookupByDisplayName(const std::string &displayName)
{
    const auto matches = m_store.equalRange(displayName);
    if (matches.empty())
        return std::unexpected(command::SkyServiceException{"Unknown skybox display name: " + displayName});

    for (std::size_t i = 0; i < matches.count; ++i)
        m_store.resolveAt(matches.begin + i);

    return registrationView(matches.begin, matches.count);
}

command::SkyboxLookupResult SkyboxFileService::lookupByTexturePath(const std::filesystem::path &texturePath)
{
    const auto registrationIndex = findRegistrationIndexByPath(texturePath);
    if (!registrationIndex.has_value())
        return std::unexpected(command::SkyServiceException{"Unknown skybox texture path: " + texturePath.string()});

    m_store.resolveAt(*registrationIndex);

    return registrationView(*registrationIndex, 1);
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
